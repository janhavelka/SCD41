# SCD41 driver

A C++17 driver for the Sensirion SCD41 CO2, temperature and relative humidity
sensor. The application owns the I2C bus, clock and scheduling. The driver
uses fixed memory, checks the CRC of each returned word and performs no
background work or automatic retries.

**Version 2.0.0 is unreleased.** Physical sensor validation is still open.
See the [migration notes](CHANGELOG.md#unreleased) and
[hardware validation guide](docs/validation/hardware-hil.md).

## Connect the sensor

- Use the fixed 7-bit I2C address `0x62`. Check the [supply and wiring
  requirements](docs/reference/scd41-protocol.md#device-facts) before power-up.
- Compile `src/SCD41.cpp` as C++17 with `include/` on the header search path,
  or use the PlatformIO library or [ESP-IDF component](docs/porting/esp-idf.md).
  The core has no framework or MCU dependencies.
- Configure the bus in the application and provide one synchronous transfer
  callback. Keep its context alive until `end()` or a successful rebind.
  Serialize all calls for each instance. Never call it from an ISR or re-enter
  it from the callback.

## Start and service an operation

Call `begin()` once to bind the transport. After the supply is stable, start
`ATTACH` to wake the sensor, stop any previous measurement and verify the
serial number and dedicated variant word. The default policy requires an
SCD41. A successful attach leaves the sensor idle.

The following functions show the first request. Pass the application's
transfer function and context, a nonzero request ID and the current time.
Keep both parts of the assigned `OperationId`, the request ID and generation.

```cpp
#include <SCD41/SCD41.h>

SCD41::Status bindAndAttach(SCD41::SCD41& sensor, SCD41::I2cTransferFn transfer,
                            void* context, uint32_t nowMs, uint32_t requestId,
                            SCD41::OperationId& id) {
  SCD41::Config config;
  config.transfer = transfer;
  config.transferUser = context;
  const auto bound = sensor.begin(config);
  if (!bound.ok()) {
    return bound;
  }

  const auto request = SCD41::OperationRequest::make(SCD41::OperationKind::ATTACH);
  const auto limits = sensor.limits(request.kind);
  constexpr uint32_t OWNER_MARGIN_MS = 1000;  // Choose for your scheduler.
  const uint32_t deadlineMs = nowMs + limits.maxWaitMs +
      limits.maxCallbacks * config.transferTimeoutMs + OWNER_MARGIN_MS;
  return sensor.start(request, {requestId, nowMs, deadlineMs}, id);
}

// Call from the bus owner while this request is outstanding.
SCD41::Status serviceRequest(SCD41::SCD41& sensor, const SCD41::OperationId& id,
                             uint32_t nowMs, uint32_t& nextDueMs,
                             SCD41::OperationResult& result) {
  const auto progress = sensor.poll(nowMs, 1);
  if (progress.state == SCD41::OperationState::ACTIVE) {
    nextDueMs = progress.nextDueMs;
    return progress.status;
  }
  const auto taken = sensor.takeResult(id, result);
  return taken.ok() ? result.status : taken;
}
```

1. `start()` returns `IN_PROGRESS` on admission. Any other status rejects
   the request without I2C. Call `serviceRequest` only for an admitted ID.
2. While the status is `IN_PROGRESS`, schedule the next call for `nextDueMs`.
   Each call allows at most one transport attempt. Sensor waits use none.
   A backward clock can return `INVALID_PARAM` with work still active.
3. At `RESULT_PENDING`, `takeResult()` copies and consumes the matching record
   once. Check its `outcome`, `status`, `effect` and `reconciliationRequired`.
   The example returns the operation status after a successful copy.
4. Before starting another operation, honor `runtimeSnapshot().nextSafeCommandMs`
   when `nextSafeCommandValid` is true. `start()` returns `BUSY` during a
   retained wait or while another operation or result occupies the slot.

`poll(nowMs, maxCallbacks)` is the only I2C executor. `tick(nowMs)` delegates
to a one-callback poll. `cancel(id, nowMs)` and `end()` stop future host work
and retain a cancelled result for active work. Neither can undo a command
already accepted by the sensor. Consume the result before rebinding.

## Take measurements

Submit each operation with `OperationRequest::make(kind)` and a fresh request
ID and deadline. Use the same polling sequence as for attach.

| Measurement | Operations | Nominal interval or execution time |
| --- | --- | --- |
| Periodic | `START_PERIODIC`, then `FETCH_SAMPLE` for each reading | 5 s |
| Low-power periodic | `START_LOW_POWER_PERIODIC`, then `FETCH_SAMPLE` | 30 s |
| Single shot | `SINGLE_SHOT` starts and fetches one measurement | 5 s |
| Temperature and humidity only | `SINGLE_SHOT_RHT_ONLY` starts and fetches one measurement | 50 ms |

`FETCH_SAMPLE` checks readiness first. On `NO_DATA`, schedule a later request.
On `SUCCEEDED`, use `result.value.sample`. Check the validity flags before
reading `co2Ppm`, `temperatureMilliC` and `humidityMilliPercent`. RHT-only
samples leave `SAMPLE_CO2_VALID` clear.

During periodic measurement, normal requests are limited to fetching samples,
reading readiness, getting or setting ambient pressure and `STOP_PERIODIC`.
Stop includes the 500 ms sensor wait. Use `ATTACH` to reconcile an unknown
mode after recovery.

## Clock and transport

Use one monotonic clock rounded down to whole milliseconds modulo 2^32 for
admission, polling, cancellation and callback completion. Use wrap-safe
comparisons. Zero is a valid due time. Observe owner time less than 2^31 ms
apart, including while idle or holding a result. An absolute deadline must
be in the future by less than 2^31 ms. Expiry wins at equality.

Each positive sensor wait includes one extra clock tick to cover the fraction
lost when sampling the clock. The driver's 1 ms spacing takes two ticks.
The default 30 ms power-up wait takes 31 ticks. Use `limits(kind).maxWaitMs`
for the wait budget, then allow for callbacks and scheduling as shown above.

The callback must honor `request.timeoutMs`, which is capped by the remaining
deadline. Report the actual completion time even on failure, the byte count,
`TransferCode` and `TransferDisposition` for one attempt. Report a NACK as
a NACK. The driver handles expected wake and attach-stop NACKs separately
from timeouts and bus errors.

| `Config` field | Default | Constraint |
| --- | --- | --- |
| `transfer` | null | Required synchronous callback |
| `transferUser` | null | Non-owning application context |
| `transferTimeoutMs` | 50 ms | 1–1000 ms per attempt |
| `powerUpDelayMs` | 30 ms | 30–1000 ms from each attach admission |
| `offlineThreshold` | 5 | Consecutive failed attempts before `OFFLINE`. Zero disables that transition. |
| `strictVariantCheck` | true | Disable only for diagnostics on other SCD4x variants. |

## Configuration and recovery

- Setters read the device first and verify changes by readback. Equal altitude
  or pressure values can still require a write to select the compensation
  source. Ambient pressure is a runtime override.
- `verifiedMask` records verified fields. `dirtyMask` tracks persistable changes
  that may still need saving. A field can be both verified and dirty.
  `PERSIST_SETTINGS` needs explicit confirmation and verified dirty fields.
  With no pending changes or persistence uncertainty it succeeds without I2C.
- After an ambiguous write, inspect the result before retrying. Reattach when
  required. If persistence is uncertain, successful `REINIT` can reload stored
  settings and clear the uncertainty. It discards unsaved changes.
- Use forced recalibration only with a prepared, stable reference. Persistence,
  forced recalibration and factory reset require explicit confirmation.
  Unmanaged diagnostic commands can alter state even when requesting a read.
  Reattach after successful diagnostics.
- `isBound()` reports a configured driver. `isOnline()` reports passive
  transport health. Check `isAttached()` for verified attachment.
  `healthSnapshot()` separates transfer, protocol and operation errors.

See the [owner guide](docs/integration/external-i2c-owner.md) for scheduling,
result fields, cancellation and recovery. The [protocol reference](docs/reference/scd41-protocol.md)
covers command words, calibration, persistence and device limits.
The [documentation index](docs/README.md) links to the remaining guides.

## Examples and validation

The Arduino CLI in `examples/01_basic_bringup_cli` and the native ESP-IDF CLI
in `examples/idf/basic` target ESP32-S2 and ESP32-S3. Use `help` to list
commands, `attach` to reconcile the sensor and `probe` to check identity.
Both CLIs support `selfcheck`, `stress` and `stress_mix`. Raw commands,
including reads, and nonvolatile maintenance require `confirm`.

The Arduino examples pin pioarduino `53.03.13` (Arduino-ESP32 `3.1.3`,
ESP-IDF `5.3.2`). The native ESP-IDF examples use `6.0.1`. Check
[backend compatibility](docs/porting/esp-idf.md#backend-compatibility)
before changing frameworks. Some backends lose the NACK needed during attach.

Run these checks from a full [source checkout](https://github.com/janhavelka/SCD41).
The library package omits the test and build tools. CI uses Python 3.11,
PlatformIO 6.1.19 and Doxygen 1.17.0. Host checks need a C++17 GCC or Clang
compiler on `PATH`. On Windows, use the existing VS Code-managed PlatformIO
installation through `scripts\pio.cmd`. The dry run requires no serial device.

```powershell
python scripts/generate_version.py check
python tools/check_core_timing_guard.py
python tools/check_repository_hygiene.py
python tools/check_cli_contract.py
python tools/check_idf_example_contract.py
python tools/test_audit_guards.py
python tools/test_scd41_hil_runner.py
python tools/scd41_hil_runner.py --parser-self-test
python tools/scd41_hil_runner.py --dry-run --port COM8 --output-dir hil-results
.\scripts\pio.cmd test -e native
.\scripts\pio.cmd run -e esp32s3dev
.\scripts\pio.cmd run -e esp32s2dev
New-Item -ItemType Directory -Force dist | Out-Null
.\scripts\pio.cmd pkg pack . -o dist/SCD41-package.tar.gz
python tools/check_package_contents.py dist/SCD41-package.tar.gz
python tools/check_clean_consumer_compile.py . dist/SCD41-package.tar.gz
python tools/check_target_package_consumer.py dist/SCD41-package.tar.gz
doxygen Doxyfile
git diff --check
```

Ubuntu CI also runs `native_ubsan`. See the [ESP-IDF build commands](docs/porting/esp-idf.md#build-checks)
and [API documentation checks](docs/README.md#generated-api-reference).
Host tests, firmware builds and a dry run cannot establish physical bus
behavior. The [feature matrix](docs/validation/feature-coverage.md) lists
the remaining hardware checks and the [HIL guide](docs/validation/hardware-hil.md)
describes how to record them.

## License

[MIT](LICENSE).
