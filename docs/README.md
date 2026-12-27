# SCD41 Documentation

Start with the [driver README](../README.md) for setup and a C++ owner loop.
Use these guides for the details.

| File | Purpose |
| --- | --- |
| [Assumptions](../ASSUMPTIONS.md) | Device facts, host-clock requirements, and application-policy boundaries. |
| [SCD41 protocol reference](reference/scd41-protocol.md) | Datasheet-derived protocol, timing, conversion, and command notes used by the driver. |
| [Vendor datasheet](reference/vendor/SCD41_datasheet.pdf) | Local Sensirion SCD4x datasheet used as the reference source. |
| [ESP-IDF porting](porting/esp-idf.md) | ESP-IDF component, transport adapter, and build guidance. |
| [External I2C owner integration](integration/external-i2c-owner.md) | Applications where one external I2C task owns bounded driver progress. |
| [Hardware/HIL validation](validation/hardware-hil.md) | Hardware evidence rules and smoke-test matrix. |
| [Feature coverage](validation/feature-coverage.md) | Datasheet v1.7 command-to-core/CLI/test matrix and remaining evidence. |

## Generated API Reference

Public API Doxygen lives beside the declarations in `include/SCD41/`. Use a
complete [source checkout](https://github.com/janhavelka/SCD41). Installed
library packages omit `Doxyfile`, generation/check scripts, and generated HTML.
Run from the repository root with Python 3.11 and Doxygen on `PATH`. CI pins
Doxygen 1.17.0. Record `doxygen --version` with any local documentation result.

```bash
python scripts/generate_version.py check
python tools/check_repository_hygiene.py
doxygen --version
doxygen Doxyfile
```

Warnings, undocumented public symbols, and missing parameter documentation are
build failures. Generated HTML is written to `.doxygen/html/index.html` and
must not be committed. `library.json` is the version source for the generated
header, ESP-IDF component metadata, and the Doxygen project number.
Open `.doxygen/html/index.html` to inspect the rendered API and guides after a
successful build. If version metadata is stale after intentionally changing
`library.json`, run `python scripts/generate_version.py sync`, then repeat the
checks and inspect the generated diff. Never edit `include/SCD41/Version.h`
manually or disable documentation warnings to obtain a pass.

## Maintaining the guides

Keep public API contracts beside their declarations. Update the guide that
owns each procedure and record user-visible changes in [the changelog](../CHANGELOG.md).
Keep completed prompts, working notes and closed reviews out of the documentation.

Keep transient runner output in `hil-results/`. Retain dated reports only for
reviewed, live hardware evidence needed for a release. A dry run or a successful
build cannot establish a hardware result. See the [evidence requirements](validation/hardware-hil.md).
