# Contributing

Thanks for contributing to this repository.

## Quick Start

1. Fork the repository.
2. Create a focused branch: `git checkout -b feature/my-change`.
3. Check device behavior against the [protocol reference](docs/reference/scd41-protocol.md).
4. Run the relevant [repository checks](README.md#examples-and-validation).
   Start with the [native tests](test/README.md) for driver changes.
   On Windows, use `.\scripts\pio.cmd test -e native` with the existing
   VS Code-managed PlatformIO installation. Ubuntu CI also runs
   `native_ubsan`, which requires a compiler with the UBSan runtime.
5. Update `CHANGELOG.md` and package docs when behavior or metadata changes.
6. Commit with a clear message and open a Pull Request.

## Guidelines

### Source Of Truth

- Verify device behavior against the [bundled datasheet](docs/reference/vendor/SCD41_datasheet.pdf).
  Cite the relevant section or table when updating the protocol reference.
- Record uncertain behavior and application policy in [ASSUMPTIONS.md](ASSUMPTIONS.md).

### Code Style

- Follow the repository naming and layout conventions from `AGENTS.md`.
- Use `constexpr` instead of macros for constants.
- No heap allocation in steady-state library code.
- Keep all sensor work in the one `start()` / callback-budgeted `poll()` /
  `takeResult()` model. `tick()` is only a one-callback compatibility executor.
- Keep admission, cancellation, and result consumption zero-I2C. Preserve
  absolute deadlines, `nextSafeCommandMs`, and one terminal result per ID.
- Keep transport attempts single-shot. Retry, bus reset, power cycling, and
  locking belong to the application owner.
- Keep EEPROM-writing commands explicit and rare.

### Documentation

- Document every exported type, enum, field, function parameter, return value,
  unit, and ownership/lifetime rule beside its declaration.
- Keep `README.md` as the user entry point. Put stable details in the existing
  reference, integration, porting, or validation owner instead of duplicating
  another guide.
- Record uncertain device/application boundaries in `ASSUMPTIONS.md` and
  release-visible behavior in `CHANGELOG.md`.
- Run `doxygen Doxyfile`; warnings fail the build. Generated output belongs in
  `.doxygen` and must not be committed.

### Pull Requests

- Keep PRs narrow and intentional.
- Do not edit unrelated libraries in the workspace.
- Do not hide device-specific assumptions; record them in `ASSUMPTIONS.md` or the README.
- Update documentation when the public API, examples, or command semantics change.
- Ensure CI passes before requesting review.

### Commits

Use [Conventional Commits](https://www.conventionalcommits.org/) where practical:

- `feat:` new feature
- `fix:` bug fix
- `docs:` documentation only
- `refactor:` internal improvement
- `test:` test changes
- `chore:` tooling or maintenance

## What We Accept

- Bug fixes
- Documentation improvements
- Better validation and tooling
- Carefully scoped feature work that matches the SCD41 datasheet and the family architecture

## What We Probably Won't Accept

- Breaking API changes without discussion
- Hidden persistence or background EEPROM writes
- Platform-specific code in the library core
- New dependencies that add steady-state heap use

## Questions

Open an issue or discussion with the exact command, bus setup, and device state involved.
