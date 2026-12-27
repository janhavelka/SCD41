# Native Test Layout

`test_basic.cpp` is a public-contract native Unity suite for the
framework-neutral SCD41 core. It uses an injected fixed-memory sensor transport
model; production code contains no fake transport.

## Running tests

Run from the full source checkout root. Use Python 3.11 and a C++17 GCC/Clang
compiler on `PATH`; `CXX` can name a compiler executable. Adapter regressions
compile host harnesses, so they also need that compiler. On Windows, use the
repository wrapper and the existing VS Code-managed PlatformIO installation:

```powershell
.\scripts\pio.cmd test -e native
python tools/test_audit_guards.py
python tools/test_scd41_hil_runner.py
python tools/scd41_hil_runner.py --parser-self-test
python tools/scd41_hil_runner.py --dry-run --port COM8 --output-dir hil-results
```

These tests do not need `pyserial` or hardware. `test_audit_guards.py` covers
package boundaries, CLI guards, and actual example adapters compiled against
host framework stubs. `test_scd41_hil_runner.py` exercises serial parsing and
evidence validation with controlled input; it is not a physical HIL run.

Linux CI also runs the same Unity suite with undefined-behavior sanitizer:

```bash
python -m platformio test -e native
python -m platformio test -e native_ubsan
```

The Windows wrapper can select `native_ubsan`, but the installed compiler must
provide its UBSan runtime. A missing runtime is an unavailable check, not a
passing sanitizer result. The complete static, package, Arduino, and Doxygen
commands are in [README.md](../README.md#examples-and-validation); native
ESP-IDF commands are in the [porting guide](../docs/porting/esp-idf.md#build-checks).
Run those relevant checks after the focused regressions pass. Record actual
command output and do not infer hardware behavior from a firmware build.

## Public-contract coverage

Coverage includes:

- zero-I2C bind/admission/cancel/result/end contracts
- callback budgets, exact operation identity, deadlines, cancellation, and
  32-bit clock wrap across the distinct state-machine topologies
- deadline-aware next-poll hints during sensor waits, including clock wrap,
  without shortening retained command-safety windows
- exact callback and wait bounds for each operation, including immediate
  diagnostic write completion with guarded next admission
- successful execution and per-transfer fault injection for every public
  `OperationKind`
- attach convergence, mode admission, expected NACKs, and retained safety gates
- dedicated sensor-variant command/CRC decoding, exact attach/identity phase
- exact returned-setting domains, cache exclusion, partial masks, and full
  uint16 offset/ASC-target/FRC request boundaries
- zero-I2C typed stop rejection while idle without weakening attach recovery
- deterministic fixed-memory stress, mixed-stress, and selfcheck sequencing
  counts, the vendor serial example, and strict SCD40/SCD43/unknown rejection
- CRC-atomic samples, per-field configuration checks, cache epochs, dirty/verified settings,
  EEPROM uncertainty, and passive health channels
- contradictory transport results, completion-clock failures, and command
  spacing after failed attempts
- response-phase diagnostics, read-only cancellation, repeated sampled owner
  time, idle/result-retention wrap, and cancellation safety-gate preservation
- numeric sensor execution waits and full settle retention after late or
  ambiguous writes, with one deadline reconciliation policy
- non-strict SCD40/SCD43 admission, diagnostic word counts and CRC-atomic
  payloads, zero offline threshold, and RHT-only CO2 validity
- reset/reinit dirty-state timing, cancellation/deadline boundaries before,
  at, and after settle (including clock wrap), and persistence uncertainty
  after failed identity verification
- fixed-width/copy/size checks for owner-boundary value types
- independent literal command/payload/CRC vectors from the datasheet
- both ASC periods accepting zero, the 4-hour minimum step and 65532-hour
  maximum, rejecting unsupported encodings without I2C, verifying readback,
  skipping unchanged writes, and persisting only with explicit confirmation
- equal-value compensation-source selection and its lifecycle invalidation
- malformed transfer enums/counts retaining reconciliation and settle windows
- unknown operation admission preserving the accepted owner clock
- non-strict SCD40 composite reads rejecting unsupported ASC period commands

Prefer public API assertions. Do not expose private driver state to make a test
easy; observable snapshots and terminal results are part of the contract.

## Timing regressions

The attach fixture tracks a 64-bit microsecond timeline and gives the driver
only the low 32 bits of whole milliseconds at admission, poll and callback
completion. Each positive sensor wait includes one extra scheduler tick to
cover the fraction lost at its origin. At 999 µs admission with 999 µs per
callback, the six transfers must start at ticks 31, 62, 563, 565, 567 and
569. The tests reject a callback anywhere in the preceding tick and check
the elapsed microseconds at dispatch. They also cover aligned timestamps,
later-tick completions, maximum power-up delay and a due tick of zero.

Cancellation after stop must retain the gate across rebind. Reset and reinit
tests check dirty state before, at and after guarded completion, including
expiry without another execution step. Long-uptime tests check that
`start()` and `cancel()` retire expired gates before a later clock comparison
could mistake them for future waits.

Separate deadline tests ensure the guard never extends an owner deadline
or a transfer timeout. These are host scheduling checks. Actual bus timing
requires hardware measurements.
