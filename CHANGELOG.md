# Changelog

All notable changes are documented here. The format follows
[Keep a Changelog](https://keepachangelog.com/en/1.1.0/) and the project uses
[Semantic Versioning](https://semver.org/spec/v2.0.0.html).

## [Unreleased]

No GitHub release has been published. All work below is Unreleased, including
earlier development milestones. The manifest version is a staging identifier,
not a published version or a commitment to the first release number. Physical
HIL remains an open release gate.

**Migrating from earlier development snapshots**

This unreleased API breaks compatibility with earlier development snapshots.
Existing consumers must replace legacy callback
fields and direct command calls with `Config::transfer`, typed
`OperationRequest`, `start()`, `poll()`, `cancel()`, and `takeResult()`.
Legacy precise NACK enum values remain for append-only status compatibility,
but the active unified transport maps ordinary NACKs to `Err::I2C_NACK`.

### Added

**Owner-driven operation API**

- One typed, externally scheduled operation model with request ID, generation,
  immutable deadline, progress, cancellation, and exactly-once terminal result.
- Explicit steady-state, runtime, maintenance, and diagnostic operation classes.
- `OperationLimits` metadata for maximum callbacks, retries, sensor wait,
  nonvolatile writes, and destructive operations.
- Callback-budgeted `poll(nowMs, maxCallbacks)` with zero-I2C wait phases.
- `TransferRequest` / `TransferResult` single-attempt transport contract,
  including transfer intent, generic result code, effect disposition, exact byte
  count, and callback completion timestamp.
- Observable successful, no-data, failed, cancelled, timed-out, partial, and
  indeterminate outcomes with effect and reconciliation state.
- Fixed-width sample, identity, configuration, runtime, and health snapshots.
- Typed requests for periodic and single-shot measurement, all supported
  compensation and ASC settings, power management, self-test, reinit, forced
  recalibration, persistence, factory reset, and bounded diagnostic words.

**Sensor identity, health and diagnostics**

- Append-only `READ_SENSOR_VARIANT` operation and `Identity::variantWord` for
  the dedicated CRC-protected `get_sensor_variant` (`0x202F`) response.
- Allocation-free `errorName` / `driverStateName` helpers with `toString`
  aliases and exhaustive enum/unknown-value coverage.
- Backward-compatible, zero-I2C `isInitialized()` / `isOnline()` lifecycle
  views and direct transfer-health accessors for the latest timestamps/error,
  consecutive failures, and current-health-session success/failure counters.
- Allocation-free descriptive name helpers and `toString()` overloads for the
  sensor variant, operating mode/evidence, operation kind/state/outcome/effect,
  and operation phase enums, plus the append-only `Err::CRC_ERROR` compatibility
  spelling.
- Matching Arduino and native ESP-IDF `probe`, `attach` / `recover`, bounded
  cooperative `stress`, mode-safe `stress_mix`, and aggregate `selfcheck`
  commands. Workflows use only existing typed operations, fixed memory, one
  operation at a time, and colored pass/warn/fail summaries.
- Arduino and native ESP-IDF CLI parity for variant reads and bounded raw
  command, word-write, and CRC-checked word-read diagnostics, with complete
  timing, state, health, and configuration-result evidence.
- Native Arduino and ESP-IDF owner-safe CLI examples with matching command
  contracts and explicit maintenance confirmations.
- Datasheet v1.7 feature matrix covering every command through core, both CLIs,
  tests, documentation, and remaining physical evidence.

**Testing and hardware validation tools**

- Host execution tests of the actual Arduino and native ESP-IDF adapters with
  framework stubs, covering exact success, NACK, timeout, generic faults,
  completion timestamps, one-attempt behavior, and invalid requests. These are
  adapter contract tests, not controller or hardware validation.
- Explicit ASC period transaction coverage for zero and the largest valid
  multiple of four hours.
- Native regressions for malformed transport evidence, compensation selection,
  admission preservation and independent datasheet command/CRC vectors, plus
  executable console flood/partial-input and HIL protocol regressions.
- Opt-in volatile configuration sweep with value restoration, bounded periodic,
  low-power and single-shot HIL soak, firmware/build metadata, and explicit
  not-run evidence for skipped and manual hardware gates.
- Added public-contract regressions for the audit's clock, cancellation,
  timeout, phase, variant, timing, diagnostic payload, health, and sample flag
  cases.
- Exhaustive enum-name/unknown-value and public health-accessor regressions,
  with a CI-enforced repository naming and hygiene contract.
- Fault-injection, timing-boundary, cancellation, stale-result, cache-integrity,
  portability, and package-consumer validation.
- Undefined-behavior sanitizer CI coverage and packed-library consumer checks.

**Audit revalidation (2026-09-08)**

- Regression coverage for reset/reinit cancellation and deadline boundaries,
  including wrapping clocks, terminal snapshots, and zero-write persistence
  after reconciliation.
- Durable package/CLI guard regressions and live HIL matching tests for colored,
  chunked output, with CI execution and checker-table parity assertions.

**Initial development**

- Initial SCD41 package metadata and repository policy files.
- First SCD41 driver core, examples, native tests, and datasheet reference.

### Changed

**Breaking timing change in the staged 2.0.0 manifest**

- Budget one extra millisecond per positive wait in `limits(kind).maxWaitMs`.
  A default attach now schedules 569 ms of waits and the maximum is 1539 ms.
  Recompute fixed deadlines with the published limits, callback time and
  owner scheduling margin. Deadlines still expire at equality.
- The HIL runner checks the new minimum elapsed times for each successful
  callback path, including unchanged settings and clean persistence.

**Lifecycle and configuration**

- `begin(const Config&)` is now a zero-I2C bind. Hardware discovery and
  reconciliation use an explicit `ATTACH` operation.
- All sensor traffic now occurs only from caller-authorized `poll()` calls.
- Long command waits no longer block inside public APIs. They are bounded
  operation phases driven by the caller's clock.
- I2C is injected through one unified callback instead of separate write and
  write/read callbacks.
- Health is passive diagnostic information. The application retains retry,
  reset, rail, and bus-recovery authority.
- Cache verification and sensor epochs now prevent failed or reset-like work
  from being published as verified current hardware state.
- Wake-up uses an explicit expected-NACK transfer intent, so adapters need not
  invent address/data NACK precision.
- `READ_IDENTITY`, `ATTACH`, wake, and reset reconciliation now verify both the
  serial number and the dedicated sensor-variant response atomically.
- Temperature-offset requests now expose the command's complete encoded
  0..175 C domain while both CLIs warn when a value exceeds the datasheet's
  recommended 0..20 C range. ASC target and FRC reference accept their complete
  documented uint16 word domains instead of reusing the CO2 output range.

**Console commands, operation naming and diagnostics**

- Raw diagnostic reads now require the same explicit confirmation as raw
  writes, because an unknown command can have side effects even when a response
  is expected.
- CLI contracts now derive commands from executable handlers, enforce workflow
  dispatch and confirmation, compare Arduino/native-IDF semantics, and check the
  shared fixed-memory workflow against native-IDF framework boundaries.
- External-owner documentation now states console/scan scheduling,
  serialization, non-reentry, result-copy, and owner-task recovery boundaries.
- Arduino and native ESP-IDF CLIs now render public core enum helpers directly,
  including descriptive final-phase names, instead of maintaining parallel
  mappings.
- Renamed the private terminal operation publisher from `_finish()` to
  `_finishOperation()` to match the existing operation lifecycle vocabulary.
- Strengthened the naming/hygiene contract for public lifecycle and health
  accessors and for the owner-driven internal operation/transfer vocabulary.
- Re-audited and retained the source-compatible `CRC_ERROR` alias and the
  domain-specific transfer-adapter names rather than adding parallel APIs.
- Renamed the private operation failure finalizer to reflect transport and
  protocol failures and removed an unused private timestamp parameter.

**Framework independence and datasheet coverage**

- Packed-library checks use generic ESP32-S2/S3 consumers. Application clocks,
  bus ownership, deadlines, recovery and scheduling remain application policy.
- PlatformIO metadata permits any framework/platform, and ESP-IDF component
  metadata does not restrict the MCU. The C++17 core needs only an injected
  bounded transport and monotonic clock. Reference example coverage remains
  ESP32-S2/S3.
- The Arduino examples use pioarduino `53.03.13` (Arduino-ESP32 `3.1.3`, ESP-IDF
  `5.3.2`), whose legacy Wire backend preserves wake-NACK evidence. The native
  ESP-IDF example remains pinned to `6.0.1`. These example choices do not
  constrain framework versions used with an application's own core adapter.
- Clarified both ASC periods' zero behavior, one-time initial versus repeating
  standard period, single-shot cadence/storage-life assumptions, power-cycled
  ASC restrictions, temperature-offset calibration, and reflow/pre-FRC handling
  from datasheet v1.7. All 30 command forms remain covered by the typed API.
- Rechecked the local vendor PDF against the official v1.7 April 2025 download.
  The files were byte-identical, with all 30 command forms already exposed. Clarified PCB supply,
  VDDH, floating DNC pads, I2C levels and calibration requirements.
- Documented the ESP-IDF 5.5.5 / Arduino 3.3.11 Wire limitation that loses
  wake-NACK evidence. Neither compile success nor a generic bus error can be
  treated as a working attachment.
- Synchronized the bundled vendor reference and protocol documentation to the
  Sensirion SCD4x datasheet v1.7 (April 2025), including MSL1 handling, current
  FRC preparation, and the removal of the old first-single-shot discard rule.

**Packaging and continuous integration**

- `library.json` is the version source for both generated `Version.h` and
  `idf_component.yml`.
- Release packages include stable integration documentation and exclude dated
  audit/HIL reports.
- Updated standalone package-consumer compiler coverage. This does not claim
  application integration or physical validation.
- Native host tests build with `-Wall -Wextra -Werror=return-type`. The
  environment previously dropped every warning flag.
- The core timing guard states its zero-tolerance policy directly instead of
  comparing against a permanently empty allowlist.
- The guards CI job regenerates version metadata before `git diff --exit-code`,
  so that step can actually detect drift.
- Exact-pinned native host validation to PlatformIO `native@1.2.1`.
- Pinned CI runners and third-party actions to audited Ubuntu/action revisions
  while retaining the native ESP-IDF v6.0.1 build contract.

**Validation tools and procedures**

- README and test guides include the adapter regressions, package-consumer
  checks, runner setup and source-checkout requirements. Hardware procedures
  distinguish automated checks from manual fault and accuracy tests.
- Public API comments state configuration limits, callback timeout clipping,
  and request/result units.
- Repository instructions require simple engineering language and committing,
  syncing, and checking CI after each verified prompt or logical block.
- Expanded the warning-clean Doxygen input to the documentation index and
  durable naming/hygiene decisions, and exact-pinned the CI Doxygen toolchain.
- Synchronized README, contribution, security, ESP-IDF component, HIL, and
  validation guidance with the staged manifest and Windows PlatformIO wrapper.
- Naming, health-channel, sole-owner, contribution, security, and package
  descriptions now state their exact contracts without implying physical
  hardware validation.
- Public headers now document all exported enums, request/result fields,
  snapshots, helpers, units, parameters, and return contracts.
- Doxygen now fails on undocumented public API or parameter warnings, writes
  generated HTML under `.doxygen/`, and takes its project version from the
  manifest synchronization check.
- CI now builds the warning-clean generated API reference in the guard job.
- Unified author, copyright and contact metadata for THYMOS Solution s.r.o., Jan Havelka, info@thymos.cz.

**HIL readiness follow-up**

- Follow-up implementation CI passed all seven jobs, including
  68/68 native and sanitizer tests, 16 HIL helper tests, seven guard regressions, Arduino/native ESP-IDF
  builds for S2/S3, and the exact-target package consumer. Evidence is recorded
  in `docs/reports/CODE_AUDIT_RESOLUTION.md`.
- Verdict remains `HIL not run`. No connected SCD41 transcript has been
  captured. Host/parser tests and CI builds do not promote a physical verdict.

**Audit revalidation (2026-09-08)**

- Independently rechecked every published audit finding against current source.
  Updated `docs/reports/CODE_AUDIT_RESOLUTION.md` with current dispositions and
  validation. Corrected the documentation index's claim that no report exists.

**Audit history**

- Recorded every audit finding, corrections to the report, retained
  compatibility decisions, and actual validation in
  `docs/reports/CODE_AUDIT_RESOLUTION.md`.
- Reduced the closed audit report to commit-specific CI evidence. Current
  hardware validation remains unperformed.

**Earlier development settings**

- The original operation API examples for Arduino ESP32-S2/S3 pinned pioarduino
  `platform-espressif32` `55.03.311` (Arduino-ESP32 `3.3.11`, ESP-IDF `5.5.5`)
  while retaining the `54.03.20` target-package compatibility
  build. The ESP32-S3 example explicitly selected its 4 MB flash / QSPI
  PSRAM memory type instead of relying on platform defaults. CI pinned the
  platform's minimum supported PlatformIO Core version, `6.1.19`.
- The earlier README and integration documentation recorded the release-candidate
  status, complete `Config` contract, result-value mapping, and remaining evidence gate.

### Fixed

- Preserve the full sensor wait when admission or callback completion occurs
  just before a millisecond boundary. The phase and the retained safety gate
  share one guarded timestamp, including after cancellation or timeout.
  Acknowledged reset and reinit clear dirty fields only after this settle.
- Retire expired transfer gates on admission and cancellation as well as
  polling. This prevents a long gap between polls from reviving an old wait
  when consecutive owner timestamps are still less than 2^31 ms apart.

**Sensor identity and protocol updates**

- Altitude and ambient-pressure setters now establish the requested compensation
  source even when its stored word already matches. A verified duplicate still
  skips the write. Reselecting unchanged altitude does not create EEPROM work.
- Invalid transfer enums, impossible byte counts and contradictory effect evidence
  fail conservatively, retain command settle windows and require reconciliation
  when a write may have reached the sensor. Such results cannot count as an
  expected wake NACK.
- Unknown operation kinds are rejected before mutating admission state.
- Non-strict SCD40 attachment cannot admit a composite configuration read that
  includes unsupported single-shot-family ASC period commands.
- The variant admission gate now matches datasheet v1.7, which restricts only
  section 3.11 (single shot, power-down/wake-up, ASC initial/standard period)
  and to SCD41 *and* SCD43. Low-power periodic measurement (3.9) and the ASC
  target (3.8) are SCD4x-wide and are no longer rejected on an SCD40.
- A diagnostic request with command word `0x0000` now returns `INVALID_PARAM`
  rather than `UNSUPPORTED`, matching the diagnostic read path.
- CRC-valid but semantically invalid altitude, pressure, ASC-enable, and ASC
  period responses no longer enter verified caches. The driver reports a
  protocol/operation failure, preserves the last usable value, clears the
  affected verified bit, and retains correct partial-read evidence.
- Typed stop-periodic requests while already idle now fail with zero I2C.
  Attach retains its intentional expected-NACK stop phase for unknown-mode
  reconciliation.
- Strict variant checking no longer misinterprets arbitrary serial-number bits
  as product identity. Vendor serial example `0xF8969F073BBE` is accepted, and
  SCD40, SCD43, unknown, or CRC-invalid variant responses remain observable and
  fail safely under strict policy.

**Fixed-point conversion**

- Fixed-point temperature and humidity conversion now use the datasheet's exact
  `65535` denominator and round to the nearest published milli-unit, including
  exact full-scale endpoints.
- Ambient-pressure encoding now follows the datasheet's exact integer
  `pressurePa / 100` conversion instead of rounding to the nearest hPa.

**Timing, cancellation and reset handling**

- Active-operation `nextDueMs` now reports the earlier of the next sensor phase
  and the operation deadline, including across clock wrap. An owner that sleeps
  until this hint can observe timeout promptly without shortening the separate
  command-safety/settle gate.
- Owner clock observations now advance during idle/result-pending polling and
  expire old safety gates. Callback completion timestamps no longer replace
  the owner watermark. Backward cancellation times clamp to that watermark.
- Cancelled managed reads preserve attachment and periodic mode. Cancellation
  retains the transfer-owned safety gate without shortening it.
- Unified deadline failure handling and retained full sensor settle windows
  for acknowledged or ambiguous commands even when a callback crosses the
  deadline or fails before the normal wait phase.
- Corrected measurement/maintenance wait diagnostics using existing response
  phases and aligned wake identity phase names with attach.
- Clear discarded runtime dirty settings after acknowledged reinit/reset
  settles, even if identity verification fails. Preserve EEPROM uncertainty
  until successful reconciliation.
- The operation generation counter now wraps to 1. It previously wrapped to 0
  and made every later `start()` fail permanently with `STALE_RESULT`.

**Audit revalidation (2026-09-08)**

- A cancelled or expired acknowledged reinit/factory reset now discards obsolete
  runtime dirty settings when its sensor wait has already elapsed, even if the
  terminal path bypasses the normal wait phase. Earlier termination and EEPROM
  uncertainty remain conservative.

**Arduino and native ESP-IDF adapters**

- The Arduino adapter reports clock-configuration failure, rejects invalid or
  overflowing timeout values before narrowing, bounds short-read cleanup, and
  preserves uncertainty when a local buffered write is incomplete.
- The native ESP-IDF example rejects SDK versions below 6.0 instead of building
  against a master backend that loses the NACK evidence needed for attach.
- Restricted ESP-IDF NACK mapping to the pinned synchronous driver's
  `ESP_ERR_INVALID_RESPONSE`. Queue/controller failures retain `BUS_ERROR`
  instead of being accepted as expected wake NACKs.
- The Wire example adapter no longer claims `NO_EFFECT` for a write NACK that
  Arduino-ESP32 cannot attribute to the address phase, and no longer reports a
  read timeout or bus fault as a NACK.
- The example I2C scanner sets its own transfer timeout instead of inheriting
  whatever bound the driver's last transfer requested, which could report a
  present sensor as absent.

**CLI and hardware validation**

- The HIL runner rejects a complete serial response received after its absolute
  or idle deadline, retains the late bytes as evidence, and restores the serial
  timeout after an error.
- Runner checks now require identity and operation epochs to agree, valid
  32-bit epochs and sample timestamps, and a valid 16-bit variant word.
- Markdown HIL reports show the selected configuration-write and soak options
  and every unperformed manual hardware gate, matching the JSON summary.
- Console input is bounded per owner iteration. Native ESP-IDF explicitly uses
  nonblocking input and yields for at least one RTOS tick, avoiding zero-tick
  loops at the default 100 Hz tick rate.
- HIL verdicts now require complete, correlated admission/result records,
  verified identity, fresh sample provenance, valid values and clean numeric
  health counters. Truncated, stale or replayed output cannot qualify a pass.
- Increased the HIL runner's default serial silence timeout from 8 s to 15 s
  so the safe `selfcheck` can complete its 10 s sensor self-test. Regression
  tests preserve bounded idle failures and shorter absolute step deadlines.
- Final HIL status matching waits for the complete health and error lines,
  including expected-NACK counters. Healthy `cancelled=0` telemetry no longer
  causes a false `CANCELLED` failure. Actual cancellations remain failures.
- Both Arduino and native ESP-IDF CLI terminal results now print the retained
  status detail, including the original `esp_err_t` on IDF transport failure.
  The existing ESP-IDF NACK mapping remains unchanged.
- The HIL runner now strips ANSI escapes and matches case-insensitively on the
  live serial path, as its own parser self-test already did. Colourized CLI
  output meant every `outcome=` expectation failed on real hardware. Regex
  alternations in expectations are also escaped in the Markdown summary.
- HIL summaries now capture repository, invocation, operating-system, Python,
  and PlatformIO provenance required by the evidence guide. Transient runner
  output has one ignored owner directory instead of leaving dry-run residue.
- Arduino and ESP-IDF bus scans now respect an unexpired driver safety window,
  CLI integer parsing rejects overflow consistently, and the parity gate checks
  operation handlers and accepted boolean tokens rather than help text alone.

**Audit verification and corrections**

- Package checks now reject prefixed empty forbidden directories and require
  the fixed-name ESP-IDF component wrapper.
- `check_package_contents.py` now detects forbidden top-level package paths.
  The previous check matched neither a bare nor a dot-prefixed top-level path.
- The ESP-IDF example registers the library through a fixed-name
  `components/SCD41` wrapper instead of `EXTRA_COMPONENT_DIRS`, which took the
  component name from the checkout directory and broke in any clone or release
  archive not named exactly `SCD41`.
- The ESP-IDF contract guard now matches include directives and file paths
  against raw text. The "Arduino source reuse" rule ran against
  comment/string-stripped code and could never fire.
- The repository-hygiene guard now checks both package metadata descriptions,
  local Markdown links, Doxygen inputs, generated/one-time artifacts, HIL
  residue, UTF-8 mojibake, and the exact pinned CI tooling contract.
- Corrected all CI checkout pins to the authoritative, resolvable v7.0.1 commit
  and guard the exact pinned occurrence count.
- GitHub-hosted CI actions use their Node 24-compatible stable majors.
- Doxygen output now uses a self-creatable ignored directory, has one unambiguous
  main page, and does not require optional Graphviz tooling.

**Documentation**

- `AGENTS.md` no longer mandates the shift-approximation fixed-point formulas
  that were replaced by the exact `/65535` form, and its repository map matches
  the tree.
- The protocol reference no longer marks low-power periodic measurement as
  SCD41-only, lists `start_low_power_periodic_measurement` in the command
  summary, and attributes the 1 ms command spacing to this driver rather than
  to a datasheet `tIDLE` number.
- The HIL safe smoke sequence matches the runner's `SAFE_STEPS`, which the
  documented sequence had drifted from.
- `Err::I2C_ERROR` is documented by what produces it. The five values the
  driver never returns are marked reserved.

**Superseded adapter and build settings**

- An earlier ESP-IDF example mapped `ESP_FAIL` and `ESP_ERR_INVALID_STATE`
  to `TransferCode::NACK` to handle the `wake_up` NACK during `ATTACH`.
  It assumed `i2c_master_transmit` would report NACK with those errors.
  The `ESP_ERR_NOT_FOUND` code applied to `i2c_master_probe`.
  A later audit restricted NACK handling to `ESP_ERR_INVALID_RESPONSE`
  so controller errors continue to report `BUS_ERROR`.
- The earlier Arduino CI configuration built the library and examples with GNU++17
  on the pinned pioarduino `55.03.311` platform.

### Removed

**Legacy operations**

- Blocking/direct device command APIs and the separate legacy measurement
  scheduler.
- Driver-owned retry, recovery, bus reset, rail control, time callbacks, and
  cooperative-yield hooks.
- Precise address/data/read NACK requirements from the active transport API.
- Legacy raw byte APIs that could bypass CRC or managed state.

**Platform dependencies and unused code**

- Removed application-specific integration guidance, dependencies, board
  profiles, and historical product references. The public API and core remain
  framework-neutral; Arduino and native ESP-IDF are independent examples.
- `test/stubs/Arduino.h` and `test/stubs/Wire.h`, which no test included and
  which declared `extern` globals with no definition, plus the dead
  `-Itest/stubs` include path.
- The private `_applyVerifiedSetting()` alias, a dead self-assignment branch in
  `_finishOperationFailure()`, and the dated naming-hygiene report that the
  repository-hygiene guard required and version-pinned.
- Proven-unused example-only bus/driver compatibility wrappers, parser, board,
  color, and logging helpers that duplicated active owners or had no caller.
- Removed duplicate wait/gate and persistence-failure bookkeeping.

**Audit revalidation (2026-09-08)**

- The reintroduced, superseded `docs/CODE_AUDIT.md` working input, whose stale
  root-relative datasheet link failed repository hygiene. Its original text
  remains in git history.

**Earlier plans and reports**

- Completed implementation prompt sequences, the closed suitability audit, and
  a pre-HIL report containing only `NOT RUN` entries. Git history retains them.

[Unreleased]: https://github.com/janhavelka/SCD41/tree/main
