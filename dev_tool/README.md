# MY_HOME developer tools

This directory contains source-analysis helpers and the PlatformIO
firmware-size check. The local firmware build and upload dashboard was moved
to a separate project and is no longer part of this repository.

## Resource bundle integration

Run `python3 tools/resource_catalog.py <env>` from the project root. Read the JSON catalogue response and environment-local files using the [resource update contract](../docs/resource-update/CONTRACT.md). Use the reference client's dry-run before selective updates. Do not reproduce module-selection rules in the external dashboard. `uploadfs` is a full, destructive filesystem replacement.

## Static documentation

```bash
python3 dev_tool/gen_docs.py
```

Writes into `docs/`:

- `index.html` — self-contained searchable viewer and config editor.
- `schema.json` — parsed macros without local Wi-Fi credentials or device network addresses, useful in CI or for other tooling.
- `README.md` — Russian grouped tables of the exported macros for GitHub rendering.

Regenerate after you add or rename configs. The files are intended to be
committed so the repo stays browsable.

## How parsing works

The parser (`parser.py`) picks up every `#define` and attaches:

- the value (if any)
- an inline `// comment` on the same line, or
- consecutive `//` / `/* */` comments immediately above the define
- whether the define sits inside a `#ifndef NAME` guard
- whether the line itself is commented out (`// #define ...`), so you can toggle
  features without losing them

It does not evaluate `#if`s — it is a reference view, not a preprocessor.
