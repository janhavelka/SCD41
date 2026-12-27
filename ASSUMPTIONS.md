# Assumptions

These assumptions define device facts or application-policy boundaries that the
core driver cannot determine by itself.

## Device and protocol assumptions

- The production target is SCD41. SCD40 and SCD43 identities can be observed,
  but are not claimed as supported devices. The legacy `SCD42` enum remains for
  source compatibility; datasheet v1.7 defines no SCD42 variant encoding.
- The I2C address is fixed at `0x62`.
- The CRC-protected `get_sensor_variant` (`0x202F`) response bits `[15:12]`
  identify the family: `0x0` SCD40, `0x1` SCD41, and `0x5` SCD43. Serial-number
  words carry no variant contract. Unrecognized encodings remain observable as
  `SensorVariant::UNKNOWN`.
- Ambient pressure is supplied in Pa at the public API and encoded as `Pa / 100`
  for the device. The documented useful input range is 70000-120000 Pa.
- Temperature-offset encoding spans the complete uint16 formula domain,
  0-175 C. Datasheet v1.7 recommends 0-20 C but does not define that
  recommendation as a protocol-validity boundary.
- ASC target and forced-recalibration reference are uint16 ppm command words;
  datasheet v1.7 states no narrower valid subrange. Selecting a physically
  useful target/reference remains application policy.
- ASC initial and standard periods are uint16 hours in integer multiples of
  four; zero requests immediate correction for either period. The initial
  period applies once after first operation or factory reset; subsequent
  corrections use the standard period.
- A generic write NACK for a request marked `EXPECTED_WRITE_NACK` is sufficient
  evidence for the documented wake-up behavior. Timeout, bus error, short
  transfer, and generic failure are not accepted as expected wake behavior.
- EEPROM configuration storage is rated for at least 2000 write cycles.
  Persistence is always explicit and is never inferred from a runtime setting
  change.
- FRC and ASC field-calibration history is automatically stored in a separate
  EEPROM dimensioned for the specified sensor lifetime. Forced recalibration is
  therefore classified as nonvolatile maintenance even though it does not use
  the 2000-cycle user-settings EEPROM budget.
- Single-shot ASC assumes one measurement every five minutes. Faster
  ASC-enabled measurements shorten calibration-storage lifetime in proportion;
  changing cadence also changes the real time represented by its shot-counted
  periods. ASC cannot be used with power-cycled single shots, including sensor
  power-down/wake cycles. See `docs/reference/scd41-protocol.md`.
- Pressure and altitude writes select different compensation sources. Reading
  their saved values does not reveal which source is active; equal-word setters
  must establish the selection when the driver lacks evidence of it.

## Host integration assumptions

- The core requires C++17 and has no framework, RTOS, MCU, or bus-controller
  dependency. Arduino and native ESP-IDF adapters are examples; ESP32-S2/S3
  compiler coverage does not establish hardware validation on those or other
  targets.
- Expected wake-up NACKs require a transport that preserves a real NACK result.
  The examples select Arduino 3.1.3's legacy Wire backend and native ESP-IDF
  6.0.1 for their distinct NACK mappings. Arduino 3.3.11 / ESP-IDF 5.5.5 loses
  that evidence; source or build compatibility alone does not prove a usable
  transport. See the [backend contract](docs/porting/esp-idf.md#backend-compatibility).
- Sample admission, poll, cancellation and callback completion from the same
  monotonic clock. Use whole milliseconds rounded down, wrapping at 32 bits
  (for example, `uint32_t(us / 1000)`). Sample `completedMs` after the attempt
  even on failure. The driver adds one tick to each positive minimum wait
  because the timestamp omits less than 1 ms. This assumes accurate samples
  with 1 ms resolution. A stale completion value or a coarser clock can
  underestimate elapsed-time requirements by more than the guard covers.
- The application determines when the supply reaches the power-up threshold.
  Sample the initial attach time at or after that point. Each attach waits
  from its own admission, including recovery with the sensor already powered.
- Consecutive accepted owner time observations must be less than 2^31 ms apart
  (about 24.8 days). Continue polling while idle or retaining a result to age
  the owner timestamp and expire sensor safety gates. A callback can finish
  after the owner's sampled time; it advances transfer scheduling without
  replacing the last accepted owner timestamp.
- An individual operation deadline is less than half the 32-bit clock range
  from its start, so wrap-safe signed time comparisons remain unambiguous.
- The transfer adapter enforces `TransferRequest::timeoutMs` and makes at most
  one physical attempt per callback. Validation can reject a request before
  bus access. The adapter does not perform hidden retries.
- The application keeps the non-owning transfer context valid while the driver
  is bound. The adapter uses request buffers only during the synchronous call.
- Calls for one instance are serialized by the application. The API is not
  thread-safe or ISR-safe, and transport callbacks do not recursively enter the
  same instance.
- Cancellation prevents future host work only. It cannot undo a command or
  payload already accepted by the sensor.
- Application retry is a new operation with a new request identity. The
  application first interprets the previous effect state and performs
  reconciliation when required.
- Bus locking, arbitration with other devices, aggregate health, reset policy,
  sensor rail control, scheduling, and watchdog policy remain application-owned.
- `isInitialized()` means only that a valid non-owning configuration is bound.
  `isOnline()` is the passive transfer-health view and does not probe, verify
  attachment, or supersede protocol/operation health. Direct health accessors
  map only to `HealthSnapshot` transfer fields; protocol/CRC and logical-job
  channels remain separate. Successful `begin()` starts a fresh health session;
  rejected `begin()` and `end()` preserve the current session counters.

## State and product-policy assumptions

- `ATTACH` is the explicit hardware reconciliation operation after zero-I2C
  `begin()`. Applications do not publish device data until attach succeeds.
- Reset-like operations advance the sensor epoch. A retained sample from an
  older epoch is historical diagnostic data, not current sensor output.
- Sleep/wake does not by itself define a new product measurement epoch. The
  result and reconciliation fields remain the authoritative driver evidence.
- Warm-up, publication, and measurement-quality policy remain product-owned;
  the driver reports protocol-valid measurements without imposing a discard
  count.
- Temperature offset, altitude, pressure source, ASC policy, calibration
  cadence, reference concentration, persistence frequency, and sample-quality
  thresholds are product decisions.
- Forced recalibration, persistence, and factory reset require explicit
  authority. The driver treats a confirmed maintenance request as authorization.
- Physical rail interruption can invalidate any in-flight hardware effect.
  The application cancels active work, consumes the retained result, restores
  the bus and rail, and observes the command gate before a fresh `ATTACH`.
