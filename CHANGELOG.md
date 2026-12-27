# Changelog

This project follows [Keep a Changelog](https://keepachangelog.com/en/1.1.0/)
and [Semantic Versioning](https://semver.org/spec/v2.0.0.html).

## [Unreleased]

The manifest stages `2.0.0`. No GitHub release has been published.
[Physical validation](docs/validation/hardware-hil.md) remains a release gate.

### Changed

- **Breaking API change.** Replace separate write and write/read callbacks
  with `Config::transfer`. Replace blocking commands with typed
  `OperationRequest` values, `start()`, `poll()` and `takeResult()`.
  `begin()` binds without I2C. Start `ATTACH` to reconcile the sensor and
  verify its identity. See the [owner example](README.md#start-and-service-an-operation).
- **Breaking timing change.** Each positive sensor wait includes one extra
  clock tick to cover sub-millisecond truncation. Default attach waits total
  569 ms. The attach limit is 1539 ms for the largest power-up delay.
  Recalculate deadlines from `limits(kind).maxWaitMs`, callback time and
  scheduling margin. Deadlines still expire at equality.
- One transfer callback reports the byte count, effect disposition and
  completion time for one bounded attempt. Ordinary NACKs map to
  `Err::I2C_NACK`. Wake and attach-stop reconciliation explicitly accept
  expected NACKs. Transfer health is passive.
- Strict identification now checks the CRC-protected `get_sensor_variant`
  response (`0x202F`). Serial words carry no variant information.
- Settings are read before mutation and verified after a write. Persistence
  requires confirmation and verified dirty fields. Ambient pressure remains
  a volatile override. Forced recalibration and factory reset also require
  explicit confirmation.
- The C++17 core accepts application-provided adapters on any platform.
  Arduino examples pin pioarduino `53.03.13` and native ESP-IDF examples use
  `6.0.1` to preserve the NACK evidence needed for attachment.

### Added

- A fixed-memory operation engine with request IDs, generations, callback
  limits, cancellation and one retained terminal result. Results distinguish
  no data, partial reads, ambiguous effects and required reconciliation.
- Typed periodic, low-power and single-shot measurements, compensation,
  automatic self-calibration (ASC), power management, maintenance and
  CRC-checked diagnostic word operations. See the [command matrix](docs/validation/feature-coverage.md).
- Identity, sample, configuration, runtime and health snapshots. Public enum
  names and compatibility accessors include `isInitialized()`, `isOnline()`
  and the `Err::CRC_ERROR` alias.
- Matching Arduino and ESP-IDF CLIs with `probe`, `recover`, `stress`,
  `stress_mix` and `selfcheck`. Both require `confirm` for raw reads and writes.
- Native fault injection, sanitizer tests, adapter and console regressions,
  package consumer builds, and warning-as-error API documentation.
- A hardware runner with a dry run, opt-in configuration sweep, bounded
  soak plans, correlated serial evidence and explicit reporting of skipped gates.

### Fixed

- Preserved minimum command spacing and execution waits across clock wrap,
  cancellation, late callbacks and deadlines. `nextDueMs` can signal expiry
  before the independent command gate opens. Expired gates stay retired.
- Preserved attachment when cancelling managed reads. Generation wrap skips
  zero, and unknown operation kinds leave the accepted owner clock unchanged.
- Rejected malformed transfer evidence and invalid setting responses. Partial
  configuration reads retain the completed field mask. Uncertain EEPROM
  writes block further persistence until reconciliation. Acknowledged reset
  and reinit discard runtime changes only after the sensor wait.
- Corrected variant restrictions, idle stop admission and compensation source
  selection when a pressure or altitude value already matches.
- Fixed-point conversions round using the exact `65535` denominator. Pressure
  encoding truncates to hPa. Temperature offset, ASC target, ASC periods and
  forced recalibration now accept their full encodable device domains.
- Preserved transport error details and distinguished controller faults from
  NACKs. Bounded console input and scanner timeouts on both example targets.
  The runner rejects late, incomplete, stale or mismatched serial responses.
- Made ESP-IDF component naming independent of the checkout directory.
  Synchronized generated metadata with `library.json`.
- Corrected I2C response framing, result handling, recovery steps, manual
  smoke-test waits and single-shot calibration wear guidance.

### Removed

- The separate measurement scheduler, driver-owned retry and recovery hooks,
  raw byte APIs, and application-specific dependencies.
- Redundant driver state and result handling, duplicate CLI parsing, an
  unreachable Wire error branch and the unused serial matching fallback.

[Unreleased]: https://github.com/janhavelka/SCD41/tree/main
