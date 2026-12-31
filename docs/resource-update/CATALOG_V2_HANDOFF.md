# Resource catalogue v2 — handoff to platformio-device-tool

The common rules are now in MY_HOME `resources.json`. There is no per-environment manifest on disk. The firmware device HTTP API remains version 1.

Update the external project adapter (currently `dev_tool/resource_contract_v1.py`) as follows:

1. Recognize the catalogue v2 heading in `docs/resource-update/CONTRACT.md`.
2. Run `python3 tools/resource_catalog.py <env>` in the selected project root. Require exit 0 and one JSON object. Do not parse old manifest files.
3. Validate `catalog_version == 2`, `catalog.profile == env`, and `bundle_path` resolves inside the project. Use `bundle_path/files/` for payloads.
4. Validate schema version 1 of `catalog`, firmware version, sorted paths, sizes, SHA-256, resource digest, categories and protected paths using the existing verifier. Adapt it to accept the `catalog` object rather than reading `manifest.json`.
5. Keep the existing read-only admission and device comparison rules. No new write permission is granted by this change. The response reports `default_configs.available=false` and an empty list. Defaults are initialized by firmware; do not read `/config` from the project's data directory.
6. Retain the standard buildfs/uploadfs actions. The project hook automatically switches their source directory to the resource bundle.
7. Add tests: profile switching; missing or multiple JSON responses; build failure; invalid bundle path; changed payload; no manifest on disk; non-MY_HOME project behavior.

Existing running Device Tool versions that accept only the old contract must be updated separately. This project change does not restart or edit the external service.
