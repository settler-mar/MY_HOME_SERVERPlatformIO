# Firmware versioning

The firmware uses semantic versions in the form `MAJOR.MINOR.PATCH`.

- `MAJOR`: a large architectural change, a breaking protocol/configuration
  change, or a major batch of work.
- `MINOR`: a new feature or a new functional block that remains compatible
  with the existing device interface.
- `PATCH`: a bug fix, reliability fix, or small release correction.

The canonical version is stored in `VERSION`. The matching firmware macro in
`src/base/config.h` is kept synchronized by `tools/version.py`.

## Current roadmap

Keep firmware in the 3.9.x series. Use one version for each batch of changes.

- `python3 tools/version.py test` starts or increments the experimental suffix.
- `python3 tools/version.py release` removes the suffix after a successful hardware test.
- `python3 tools/version.py patch` increments the patch for a new release.

Keep the version when rebuilding unchanged sources and configuration. Verify
`VERSION` against `src/base/config.h` before building and `/info` after deployment.
