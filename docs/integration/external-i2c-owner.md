# External I2C Owner Integration

This guide covers a shared I2C bus whose application owns the controller and
serializes driver access. The owner can be a main loop or a task. The SCD41
library is a protocol state machine below that owner. It does not own a bus,
task, mutex, queue, retry policy, recovery policy, or sensor power rail. The
owner chooses deadlines; the driver enforces the immutable deadline of each
admitted operation.

## Ownership boundary

The application owns:

- controller creation, pins, frequency, pullups, and controller teardown
- bus serialization and work-queue capacity
- per-attempt timeout policy
- monotonic clock and task scheduling
- retries as new operations
- aggregate device health, bus reset, and rail recovery
- product measurement, warm-up, calibration, and persistence policy

The driver owns:

- SCD41 command shapes, CRC, timing gates, periodic-mode restrictions, and
  conversions
- one active typed operation and one retained terminal result
- SCD41-local mode, identity, configuration, sample, and diagnostic health
- conservative cache invalidation and hardware-effect reporting

No core method takes a platform lock. Call the instance only from its owner
context or serialize it externally. Public APIs are not ISR-safe.

Transport callbacks are synchronous leaves: they must not call `begin`,
`start`, `poll`, `cancel`, `takeResult`, `end`, or any cache accessor on the
same instance. The owner may copy a completed `OperationResult` into its own
bounded snapshot/queue after `takeResult`; consumer tasks must not call the
driver directly.

## Transfer adapter

Configure exactly one callback:

```cpp
SCD41::TransferResult transfer(const SCD41::TransferRequest& request,
                               void* user);
```

Each invocation allows at most one physical attempt. The adapter must not retry.

1. Validate its context and request before starting the controller.
2. Use the fixed 7-bit address in `request.address`.
3. Enforce `request.timeoutMs` as a finite bound.
4. Perform the requested write, read, or combined transfer exactly once.
5. Return exact-transfer success only when all requested bytes completed.
6. Return the best supported effect disposition and byte count.
7. Sample `completedMs` after the attempt on the owner's monotonic clock.
   Round down to whole milliseconds and wrap to 32 bits, including on failure.

`request.timeoutMs` is capped by both `Config::transferTimeoutMs` and the
remaining operation deadline. Honor the per-request value even when it is
shorter than the configured ceiling.

Mapping guidance:

| Adapter observation | `TransferCode` | `TransferDisposition` |
| --- | --- | --- |
| Validation failed before bus access | `FAILED` | `NOT_STARTED` |
| Exact complete transfer | `OK` | `COMPLETE` |
| Proven address NACK before payload acceptance | `NACK` | `NO_EFFECT` |
| Generic NACK after an effectful write began | `NACK` | `INDETERMINATE` |
| Timeout or bus fault after controller start | `TIMEOUT` / `BUS_ERROR` | normally `INDETERMINATE` |
| Short transfer | `SHORT_TRANSFER` | normally `INDETERMINATE` |

Do not claim `NO_EFFECT` unless the platform proves it. Do not convert timeout
or bus failure into NACK. The request intent `EXPECTED_WRITE_NACK` is used for
SCD41 wake and attach stop-reconciliation phases; a generic NACK is acceptable
only in those marked contexts, while other failures remain failures.

## Lifecycle

### 1. Bind

`begin(config)` validates and copies the non-owning configuration. It performs
zero I2C and does not create a task or configure a controller.

`transferTimeoutMs` must be `1..1000` and `powerUpDelayMs` must be `30..1000`.
Values are milliseconds. Keep the transfer timeout within the owner's per-slot
latency budget. The driver enforces at least 1 ms between transfer attempts.

### 2. Attach and reconcile

Start `OperationKind::ATTACH` once the supply reaches the power-up threshold.
Every attach waits from admission, including recovery on an already powered
bus. It reconciles an unknown retained sensor mode, reads the
serial number and dedicated sensor-variant word, CRC-checks both responses, and
requires the SCD41 variant when strict variant checking is enabled. Serial words
are never interpreted as variant evidence. Do not publish samples or verified
settings before attach succeeds.

An MCU restart does not imply a sensor restart. Treat mode as unknown until the
attach result establishes usable driver state. If the application interrupts
the rail or bus during attach, cancel active work and consume the retained
result. Restore the hardware and observe any remaining command gate before
starting a new attach request.

### 3. Start work

```cpp
SCD41::OperationOptions options;
options.requestId = ownerRequestId; // nonzero and unique while results may exist
options.nowMs = nowMs;
const SCD41::OperationLimits limits = SCD41::SCD41::limits(kind);
options.deadlineMs = nowMs + limits.maxWaitMs +
    static_cast<uint32_t>(limits.maxCallbacks) * transferTimeoutMs +
    ownerSchedulingMarginMs;

SCD41::OperationId id;
SCD41::Status status = sensor.start(
    SCD41::OperationRequest::make(kind), options, id);
```

`start()` performs admission and validation without I2C. Only `IN_PROGRESS`
means the request was admitted. Retain the assigned `OperationId`, including
both the caller request ID and driver generation, for cancellation and result
collection.

The deadline is immutable. It uses the same wrapping clock as poll and callback
completion timestamps. Keep every operation horizon below half the 32-bit range.
The driver accepts any such finite deadline; the application owns queueing and
scheduling slack. A practical minimum budget is the published sensor wait plus
`maxCallbacks * transferTimeoutMs`, followed by an explicit owner margin.
Recompute any fixed budgets from the current limits. If the deadline falls
on the tick of the final step, expiry wins and that step cannot run.

Use the same 1 ms resolution at admission, poll, cancellation and callback
completion. For example, a completion at 560.999 ms has timestamp 560. Tick
561 could arrive just 1 microsecond later. To guarantee a minimum wait of
`W > 0` ms the driver schedules `originMs + W + 1` modulo 2^32, so a 1 ms
wait in this example ends at tick 562. The phase and transfer gate share
that time. Do not round timestamps up or add another tick to published limits.
Immediate transitions, event timestamps and the absolute deadline are unchanged.

For a 64-bit monotonic clock, validate that the remaining deadline is positive
and at most `INT32_MAX` milliseconds before projecting now, deadline, poll,
cancellation, and callback completion to `uint32_t`. Keep one clock domain;
do not mix uptime with an independent framework clock or wall time. Reconstruct
a future `nextDueMs` from its wrapping delta to the same 32-bit now, rather than
directly widening the timestamp.

### 4. Advance from the owner context

```cpp
const SCD41::PollResult progress = sensor.poll(nowMs, 1);
```

The numeric budget is a hard cap on callback invocations in that call. With a
budget of one, the owner regains control after at most one configured transfer
timeout plus bounded CPU work. A wait gate calls no transport and returns the
next due time. For active work, `nextDueMs` in both the poll result and runtime
snapshot is the earlier of the next sensor phase and the operation deadline.
The owner should schedule at that time; later polling delays observation of
completion or timeout. Frequent early polling is safe but unnecessary. This
scheduling hint does not shorten `nextSafeCommandMs`: a timed-out or cancelled
command can still require its full sensor settle window before new admission.

The driver does not sleep between the command-write and response-read phases.
Those are separate poll calls when the budget is one.

### 5. Consume the result

When `progress.state == SCD41::OperationState::RESULT_PENDING`, use the ID
saved at admission.

```cpp
SCD41::OperationResult result;
const SCD41::Status taken = sensor.takeResult(id, result);
```

`taken.ok()` means the result was delivered. Inspect `result.status`,
`result.outcome`, `result.effect`, and `result.reconciliationRequired` before
using its payload. A mismatched ID is stale and cannot drain another request's
result. Consume the retained result exactly once before starting more work.

### 6. Cancel or unbind

`cancel(id, nowMs)` performs no I2C. It prevents later phases and stores a
terminal cancelled result. If bytes were already accepted, the effect field and
reconciliation flag remain conservative; cancellation is not hardware rollback.
Cancelling a managed read, or a setting operation before its effectful write,
preserves attachment and periodic mode. A backward cancellation timestamp is
clamped to the last accepted owner timestamp so a clock error cannot prevent
cancellation. `start()` and active `poll()` still reject backward owner time.
After every attempted transfer, and after cancellation or timeout during a
long sensor action, `RuntimeSnapshot::nextSafeCommandMs` is the earliest safe
admission time while `nextSafeCommandValid` is true. The validity flag matters
when the absolute timestamp wraps to zero. `start()` returns zero-I2C `BUSY`
until that time; no new operation silently absorbs an inherited wait.
An acknowledged or ambiguous effectful transfer retains its full command
settle time even if it fails or crosses the operation deadline. Cancellation
preserves that gate without replacing it with the next logical phase time.

Keep consecutive owner observations less than 2^31 ms apart (about 24.8 days).
Successful admission, cancellation and polls with valid timestamps all clear
expired safety gates. Continue polling while idle or retaining a result.
Callback completion times drive transfer scheduling without replacing the
owner timestamp. Repeated calls may reuse a sampled owner time while the
sensor safety gate continues to prevent early I2C.

`end()` also performs no I2C. Active work becomes a retained cancellation
result. The application remains responsible for any desired stop command, bus
shutdown, or rail change before or after unbinding. Because `end()` has no time
argument, that result uses the last owner timestamp accepted by the driver.
Consume any retained result before calling `begin()` again. Rebinding the same
instance preserves the command gate.

## Operation classes and admission

| Class | Operation kinds | Scheduling use |
| --- | --- | --- |
| `STEADY_STATE` | identity, data-ready and individual configuration reads; `FETCH_SAMPLE` | normal owner-task slots |
| `RUNTIME` | `ATTACH`, periodic start/stop, single shots, configuration snapshot/writes, power-down/wake, reinit | startup or bounded multi-step runtime jobs |
| `MAINTENANCE` | self-test, forced recalibration, persist settings, factory reset | explicit maintenance/factory window |
| `DIAGNOSTIC` | CRC-checked diagnostic word read, command write, word write | controlled engineering access |

`SCD41::SCD41::limits(kind)` publishes the bounds for each kind.

- `maxCallbacks`: maximum callback invocations for the operation, including
  callbacks that report `NOT_STARTED`
- `maxRetries`: internal retries; currently zero
- `maxWaitMs`: worst-case wait budget after admission, including one guard
  tick per positive interval. It excludes transfer duration, owner latency
  and any gate inherited from earlier work. A final response can leave a
  gate for the next operation without delaying its own result.
- `writesNonvolatile` and `destructive` flags

Self-test requires 10001 ms of scheduled wait for a 10 s sensor execution
time. Each poll still respects the owner's callback budget.
The application may service other devices during zero-I2C waits; the driver
does not schedule that work. Retain requests and their results long enough for
the chosen operation deadline, including queue and scheduling delays.

Current per-operation limits are:

| Operation group | Class | Max callbacks | Max wait ms | Completion evidence |
| --- | --- | ---: | ---: | --- |
| `ATTACH` | runtime | 6 | 1539 | power-up, wake, stop and CRC-checked serial and variant responses |
| full identity read | steady | 4 | 6 | CRC-checked serial plus dedicated variant response |
| variant, data-ready, individual setting reads | steady | 2 | 2 | CRC-checked typed response |
| periodic start, low-power start, power-down | runtime | 1 | 2 | acknowledged command and resulting mode evidence |
| stop periodic | runtime | 1 | 501 | acknowledged command plus zero-I2C settle |
| fetch periodic sample | steady | 4 | 6 | ready result and, when ready, complete CRC-checked sample |
| full single shot | runtime | 5 | 5007 | conversion plus complete sample read |
| RHT-only single shot | runtime | 5 | 57 | complete RHT read with CO2 invalid |
| individual setting write | runtime | 5 | 8 | write plus verification, or 2 ms for an unchanged two-callback path |
| full configuration read | runtime, idle only | 14 | 26 | up to seven verified fields with a partial mask on failure |
| wake-up, reinit | runtime | 5 | 37 | settle plus serial/variant reconciliation read |
| self-test | maintenance | 2 | 10001 | returned self-test word |
| forced recalibration | maintenance | 2 | 401 | nonvolatile calibration history plus returned result word |
| persist settings | maintenance | 1 | 801 | no wait or write when clean, otherwise acknowledged write and settle |
| factory reset | maintenance | 5 | 1207 | reset settle plus serial/variant reconciliation read |
| diagnostic word read | diagnostic | 2 | 2 | 1-3 CRC-checked words followed by required attach |
| diagnostic command/word write | diagnostic | 1 | 2 | result at acknowledgement, budget reserves spacing before attach |

With the default power-up delay an attach schedules `31 + 31 + 501 + 3 * 2`
or 569 ms of waits. The maximum uses 1001 ms for the first interval.

Every row has `maxRetries == 0`. These values are also available at runtime;
code should use `limits()` rather than duplicating them in a scheduler.

The diagnostic API rejects managed command words. An unknown command can
change the sensor even when a read follows. If the command is acknowledged
or its effect is uncertain, the driver invalidates managed state. Consume
the result and run `ATTACH` when `reconciliationRequired` is set.

Typed `STOP_PERIODIC` is admitted only when the driver's reconciled mode is
periodic or low-power periodic. Asking to stop while already idle is a zero-I2C
`BUSY` precondition result. The internal stop phase of `ATTACH` is deliberately
different: retained hardware mode is unknown, so attach uses the documented
expected-NACK reconciliation sequence before identity verification.

A standalone sensor-variant read does not reread the serial number. Matching
family evidence refreshes the cached variant word; changed or strictly
unsupported family evidence invalidates the composite identity and requires
`ATTACH`. Do not pair a newly observed variant with an older cached serial as a
verified identity.

## Outcome and effect rules

The owner must use both `OperationOutcome` and `EffectState`:

| Outcome | Meaning | Owner action |
| --- | --- | --- |
| `SUCCEEDED` | Completion criteria met | consume typed value; publish only valid fields |
| `NO_DATA` | Valid check found no sample | schedule later; not a transport retry |
| `FAILED` | Known failure without partial completion claim | apply product policy |
| `CANCELLED` | Host stopped future phases | inspect effect and reconciliation |
| `TIMED_OUT` | Immutable operation deadline expired | do not continue the old request |
| `PARTIAL` | A configuration read completed only some fields | use `completedFieldMask` to identify fields read by this operation |
| `INDETERMINATE` | Hardware effect cannot be proven | do not blindly retry; reconcile or reattach |

Effect states distinguish `NONE` (no effectful write semantics),
`NOT_ATTEMPTED`, `ATTEMPTED`, `ACKNOWLEDGED`, `VERIFIED`, and `UNKNOWN`.
An acknowledged write alone cannot verify the resulting device state.
Where readback is possible, verified cache state is published only after it
succeeds.

Use `result.kind` to select the corresponding member of `result.value`.

| Kind group | Result value |
| --- | --- |
| sample fetch/single shot | `dataReady` and, on success, `sample` |
| attach, identity, sensor variant, wake | `identity`; variant-only also uses raw `value` |
| reinit, factory reset | `identity` and `configuration` with settings unverified until read back |
| setting read | scalar member below plus `configuration` |
| setting write, configuration read, persistence | `configuration` |
| data-ready | `dataReady` and `boolValue` |
| temperature offset | `signedValue` in milli-degrees Celsius |
| forced recalibration | raw `value` and, on success, correction in `signedValue` (ppm) |
| altitude, pressure, ASC numbers, self-test | `value` |
| ASC enabled | `boolValue` |
| diagnostic read, self-test and forced recalibration | CRC-checked `rawWords` and `wordCount` |

## Cache and publication

Cache snapshots perform zero I2C. They are evidence, not commands.

- `configurationSnapshot().verifiedMask` identifies read/verified fields.
- `dirtyMask` identifies EEPROM-persistable fields changed or possibly changed
  through this driver instance that are not known to have been persisted. A
  field can be both verified and dirty. Ambient pressure is a runtime override
  and never appears in `dirtyMask`. Persistence is rejected while a dirty field
  is unverified; reconcile it through typed readback or reapply first.
- While `persistenceIndeterminate` is set, an admitted `PERSIST_SETTINGS`
  ends as `INDETERMINATE` without attempting a write. Reattaching alone
  leaves this flag set. A successful `REINIT` reloads the stored settings.
- `runtimeSnapshot().reconciliationRequired` signals that normal publication or
  effectful commands should wait for reconciliation.
- samples carry `sensorEpoch`, sequence, mode, timestamp, and validity flags.

Use the terminal operation result as the primary publication event. The cached
sample is useful for diagnostics and late readers, but the application should
still check epoch and flags.

A zero-write `PERSIST_SETTINGS` success means only that this driver instance has
no known unpersisted setting change. It does not read or prove EEPROM contents,
especially after a fresh bind.

An acknowledged `REINIT` or `FACTORY_RESET` clears discarded runtime dirty
fields once its sensor execution wait finishes, before identity verification.
A cancellation or deadline at or after that wait also discards obsolete dirty
fields, even when it bypasses the normal wait phase. Termination before the
wait finishes retains dirty evidence. A failed verification does not restore
those discarded changes. Within the binding, `persistenceIndeterminate`
remains set until reset/reinit verification succeeds. A fresh `begin()`
clears the cache without establishing what is stored on the sensor.

## Retry and recovery policy

The library never retries a physical attempt. This is intentional:

- a timeout or NACK may have occurred after the sensor accepted an effectful
  command
- a bus-wide reset affects other devices and belongs to the owner
- product retry cadence and health thresholds differ by system

If an operation is known to have no effect, the application may submit a new
request after its own delay. If the effect is unknown, first use a safe typed
readback, `ATTACH`, or an application-controlled rail recovery. Give every new
request a new identity. Never resume polling an old timed-out or cancelled ID.

## Scheduling CLI and diagnostic work

The repository CLIs are bring-up examples whose loop/task owns their example
bus. Their direct `scan` implementation is valid only inside that boundary. In
a product with one I2C-owner task:

1. Parse operator commands outside or inside the owner as product architecture
   requires, but submit only fixed command/request data to the owner queue.
2. Let the owner translate the request to a typed `OperationRequest`, assign
   its ID/deadline, and call `start`.
3. Advance it only from the owner context, normally with `poll(nowMs, 1)`, and
   schedule from `nextDueMs` / `nextSafeCommandMs` while serving other devices.
4. Consume the terminal result in the owner and publish a copy to the requester.
5. Implement a bus scan as another bounded owner request. Never call a raw scan
   or the SCD41 transport from a console/network task in parallel with the
   owner.

The example `stress`, `stress_mix`, and `selfcheck` commands demonstrate this
cooperative shape: they schedule one existing typed operation, wait for its
exact terminal result, then admit the next step. They do not create a task,
hold a bus lock across a sensor wait, or run a blocking operation loop. Raw
diagnostic commands require explicit confirmation and must be followed by an
owner-scheduled `ATTACH`/`recover`; that operation reconciles sensor protocol
state, not the controller, bus, or power rail.

`HealthSnapshot` separates transfer, protocol/CRC, and operation counters. Its
`OFFLINE` state is a diagnostic threshold, not a hidden transport gate and not a
replacement for system health policy. `Config::offlineThreshold == 0` disables
the `OFFLINE` transition; attempted failures still report `DEGRADED`.

The zero-I2C compatibility views are intentionally narrow. `isInitialized()`
means `isBound()`. `isOnline()` is true only for passive transfer states
`READY` and `DEGRADED`; it is not attachment or protocol evidence. `lastOkMs()`,
`lastErrorMs()`, `lastError()`, `consecutiveFailures()`, `totalFailures()`, and
`totalSuccess()` are direct views of the transfer fields in `HealthSnapshot`.
Use the complete snapshot for CRC/protocol and logical-operation telemetry.
A successful `begin()` resets all channels for a new health session. A rejected
`begin()` preserves them; `end()` changes the state to `UNINIT` while retaining
the session history until the next successful bind.

## Integration checklist

- [ ] One execution context owns the instance and bus serialization.
- [ ] Adapter timeout is compatible with the owner's per-slot latency budget.
- [ ] Adapter returns one attempt, exact byte counts, disposition, and clock.
- [ ] Every start uses a nonzero correlation ID and explicit deadline.
- [ ] Owner schedules from `nextDueMs` and normally polls with budget one.
- [ ] Every terminal result is taken once before starting more work.
- [ ] Cancellation and rail interruption lead to result inspection and
      reconciliation, not blind retry.
- [ ] Maintenance commands require explicit product/operator authority.
- [ ] Cache epoch, validity, dirty, and verified fields are checked before
      publication.
- [ ] Bus reset, task watchdog, queue capacity, and aggregate health remain in
      the application.
