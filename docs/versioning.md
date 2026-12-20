# Firmware versioning

The firmware uses semantic versions in the form `MAJOR.MINOR.PATCH`.

- `MAJOR`: a large architectural change, a breaking protocol/configuration
  change, or a major batch of work.
- `MINOR`: a new feature or a new functional block that remains compatible
  with the existing device interface.
- `PATCH`: a bug fix, reliability fix, or small release correction.

The canonical version is stored in `VERSION`. The matching firmware macro in
`src/base/config.h` is kept synchronized by `tools/version.py`.

Examples:

```text
python3 tools/version.py patch  # 3.6.0 -> 3.6.1
python3 tools/version.py minor  # 3.6.1 -> 3.7.0
python3 tools/version.py major  # 3.7.0 -> 4.0.0
```

Every release build should bump the appropriate component once before
flashing. This keeps `/info`, serial diagnostics, and the dashboard firmware
metadata aligned.
