# AI guide

## Goal and context

- This is an Arduino/PlatformIO firmware project for ESP8266 and ESP32 home-automation devices.
- Keep changes small and compatible with the existing macro-driven architecture; memory, flash size, blocking time, and hardware differences matter.
- Before editing, inspect only the target file, its configuration in `src/configs/`, and one similar module. Do not scan or summarize the whole repository.

## Project map

- `src/main.cpp`: conditional includes, module registration, `setup()` and main loops.
- `src/base/`: shared runtime, networking, web server, MQTT, storage, and `BaseModule`.
- `src/module/`: device/features, usually a `BaseModule` subclass plus `<Name>_init()`.
- `src/configs/`: per-device compile-time macros selected by PlatformIO environments.
- `config.h`: shared defaults; device config overrides them through `CONFIG_FILE` and `#ifndef` guards.
- `data/`: LittleFS files served by firmware. `data/pages_base/` contains module form templates.
- `web_app/src/`: editable web UI sources; `web_app/dist/` and minified `data/main.js`/`data/style.css` are generated outputs.
- `lib/`: vendored third-party libraries. Do not edit them unless the task explicitly targets a library.

## Working rules

- Preserve unrelated and uncommitted changes. Never rewrite a whole file for a local change.
- Follow the surrounding file's style exactly; legacy formatting is inconsistent, so do not reformat adjacent code or run a repository-wide formatter.
- Reuse existing helpers and patterns (`to_debug`, `pub_value*`, `subscribe_value`, `load*`, `varToDict`, `sensor_test`) instead of adding parallel abstractions.
- Keep ESP8266/ESP32 code portable. Guard platform-specific includes and APIs with the existing `ESP8266`/`ESP32` preprocessor style.
- Avoid blocking delays, large stack objects, repeated heap allocation in loops, and unbounded `String` growth.
- Do not rename existing macros, JSON fields, local/MQTT addresses, URLs, or persisted config keys without an explicit migration request.
- Treat `config.h`, device configs, IPs, Wi-Fi values, and upload targets as sensitive configuration; do not expose or silently change them.
- Comments may be Russian or English; match nearby code. Add comments only for hardware constraints or non-obvious behavior.

## Adding or changing a module

- Mirror the closest module in `src/module/`; keep declarations and definitions in its header if that is the local pattern.
- Derive from `BaseModule`, implement only needed hooks, and register instances through a `<Name>_init()` function.
- Gate the include and initialization in `src/main.cpp` with the same feature macro defined by device configuration.
- If the module is configurable, keep its form schema in `data/pages_base/<module>.json` and preserve field names across HTTP, JSON, and saved config.
- Maintain address conventions from `README.md`: `l` local, `m` MQTT, `n` Narodmon, `e` module-to-module.

## Validation

- Prefer the local development web UI at `http://127.0.0.1:8765/` for builds and uploads. Select the exact PlatformIO environment and use **Build**; use direct `pio run -e <environment>` only when the web UI is unavailable. For the current default environment use `hkl_ea8`.
- When the user explicitly requests deployment, try OTA through the web UI first: open **Devices**, scan or probe the known device, verify that its reported config matches the selected environment, then run **OTA upload** for firmware and **OTA upload FS** for LittleFS. Treat these as separate operations and report the result of each. Do not fall back to serial upload or a different target without explicit direction.
- For web source changes run `npm run build` in `web_app/` and check only intended generated files.
- Do not upload firmware, erase flash, modify live devices, or run `build_data.sh` unless explicitly requested; that script replaces `data/`.
- If PlatformIO or hardware is unavailable, perform focused static checks and state exactly what was not verified.

## Response discipline

- Be concise: report the result, changed files, validation, and any real risk. Do not repeat obvious code or provide a repository tour.
- Ask only when hardware behavior, target environment, pin mapping, protocol compatibility, or destructive device actions cannot be inferred safely.
