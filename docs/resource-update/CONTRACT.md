# Resource catalogue contract — version 2 (device HTTP protocol version 1)

This contract is the boundary between MY_HOME and `platformio-device-tool`. The device tool must not select modules or templates. The selected PlatformIO environment and its resource builder make that decision.

## Build and artifact

The only rule file is `resources.json` in the project root. Rules apply to all environments, not individual boards. `any_of` means OR between defined macros; `all_of` means AND; `none_of` requires absence; `enabled` checks nonzero numeric macros. An `always` rule is unconditional. A `referenced` pattern is restricted to actual recognized dependencies from active source or the shared UI. Paths ending in `/` select a directory; `*` selects a pattern. Duplicate file selections collapse to one. The builder independently checks active source dependencies against the catalogue and rejects missing entries.

For automatic clients, run in the MY_HOME project root:

```sh
python3 tools/resource_catalog.py <env>
```

This invokes `pio run -e <env> -t resources` and writes exactly one JSON response to stdout after a successful build. It does not open a network connection to the device. The response contains `catalog_version` (integer `2`), `bundle_path` (absolute path of generated environment resources inside the project), `catalog` (the metadata object described below), and `default_configs` (availability status). The `files/` directory inside `bundle_path` mirrors absolute device paths, without the initial `/`. No per-environment manifest file is created. Do not assume a fixed build root when the caller overrides `PLATFORMIO_BUILD_DIR`.

The native target `pio run -e <env> -t resources` emits the same response on a single line beginning `RESOURCE_CATALOG_JSON=`. Require successful exit and exactly one response. Do not parse ordinary PlatformIO logs as metadata.

Use this fresh response and verify the referenced files before writing. If a project has no resource contract, retain the normal PlatformIO workflow. The former version 1 catalogue adapter expects a file and must migrate to this response; do not fall back to stale `manifest.json` files. Device HTTP protocol version 1 remains unchanged.

The following commands continue to use PlatformIO directly:

```sh
pio run -e <env>
pio run -e <env> -t upload
pio run -e <env> -t buildfs
pio run -e <env> -t uploadfs
```

**Warning:** `uploadfs` replaces the entire filesystem partition. It removes settings and other files already on the device. Use it only for a deliberate factory/recovery operation after backup. For a configured device use selective resource update. Neither `resources` nor `buildfs` writes a device. No command requires port 8765. Resource-only targets do not create or read recovery signing keys; normal firmware builds retain the existing key preparation.

## Catalogue response metadata

Example `catalog` field (illustrative digest values):

```json
{
  "schema_version": 1,
  "profile": "didgi_clock",
  "firmware_compatibility": {"version": "3.10.3-2"},
  "resource_version": "<64 lower-case hex digits>",
  "files": [
    {"path": "/main.js.gz", "size": 1234, "sha256": "<64 lower-case hex digits>", "category": "static"},
    {"path": "/pages_base/main.json", "size": 567, "sha256": "<64 lower-case hex digits>", "category": "template"}
  ]
}
```

- `schema_version`: integer `1`. Reject unknown versions.
- `profile`: exact `PIOENV`, not `config_name` or the board model. The firmware declares its compiled profile.
- `firmware_compatibility.version`: exact firmware `VERSION`, including any test suffix. An independent resource rebuild can change resources without changing firmware version. Do not weaken the compatibility check.
- `files`: sorted by absolute path. Each path is unique and canonical. `size` is stored byte count, not decompressed size. `sha256` is the SHA-256 digest of stored bytes. Categories are `static` (web assets and shipped static pages) and `template` (base templates used to generate forms).
- `resource_version`: SHA-256 of the `files` array serialized as JSON, sorted by path, keys sorted, `ensure_ascii=True`, separators `(',', ':')`, encoded as ASCII. This identifies resource contents and metadata, not the firmware.
- Gzip files use the actual `.gz` path and digest. Do not decompress on device. JSON templates remain readable JSON.
- No settings, custom screens, logs, backups, generated forms or secret files are in the update bundle. Existing module defaults are defined in firmware initialization. Do not fabricate default configuration files or copy data/config. No deletion instructions are supported. Unknown files on the device remain in place.

## Default configuration availability

The same response contains:

```json
"default_configs": {
  "available": false,
  "files": [],
  "reason": "firmware_initialization"
}
```

This is an availability status, not an empty factory configuration. The firmware initializes defaults at startup. Some defaults depend on the device MAC address, compile-time configuration or hardware detection. For some modules the existence of a configuration file changes activation behavior. Do not generate empty files to represent these defaults. Do not copy `data/config/`, apply settings, or add these files to the filesystem image. A future portable default file needs a canonical source, a module-specific behavior check and a separate create-if-missing contract.

## Device HTTP protocol

Use an already authorized client on a trusted local network. Existing firmware HTTP authentication applies. SHA-256 verifies integrity, not publisher identity. HTTP is not encrypted. Firmware without these endpoints does not support contract v1. Do not fall back automatically to `/edit` or full FS upload.

### Identity and capabilities

`GET /resource/info` returns JSON: `schema_version`, `profile`, `firmware_version`, `chip_id`, `templates_pending`, `templates_booted`. Match schema, profile, firmware version and the expected chip ID before writes. Abort if any do not match. `templates_pending` indicates a template update that still needs explicit verification. `templates_booted=true` indicates normal startup reached module and server initialization after a template update. It does not prove each form was generated successfully.

### Query and dry-run

`GET /resource/file` with URL-encoded query fields:

| Field | Value |
| --- | --- |
| schema_version | 1 |
| profile | manifest.profile |
| firmware_version | manifest.firmware_compatibility.version |
| path | file.path |
| category | file.category |
| size | file.size |
| sha256 | file.sha256 |

Response: `{ "changed": true, "free_bytes": 65536, "required_bytes": 16384, "can_fit": true, "templates_pending": false }`.

`changed=false` means the stored file matches the supplied size and SHA-256. The space estimate is for the actual single-file staging operation. Dry-run makes no writes. A dry-run across many files is not a reservation of space. Recheck before each file. Do not delete unknown files to make room.

### Apply

1. Validate the complete local bundle (schema, paths, sizes, digests and resource version).
2. Check device identity and dry-run for all files. Abort on mismatch or insufficient space.
3. Process changed templates, then supporting static files, then `main.js[.gz]`, then `index.html[.gz]`. Do not open management UI during an update.
4. For each file, repeat identity and dry-run checks. Send `POST /resource/file` with the same query fields and one multipart file field named `file`. The filename is not the destination; the validated query path is.
5. Verify the response (`applied=true` for a write; `changed=false` if already identical). An identical-file POST does not change data and checks the existing complete file; no-op payload bytes are discarded. Repeat GET for the same file. Require `changed=false`.
6. Repeat GET for every manifest file. Only after all match may the host report `resource_version` installed. Do not use a successful HTTP POST as the only proof.
7. If templates are pending, arrange a separate, explicitly authorized normal reboot. The firmware regenerates module forms at boot. Recheck the generated forms after restart. Require `templates_booted=true` while verification is pending. Only after successful form verification send authenticated `POST /resource/forms-verified` with the three query fields `schema_version=1`, `profile`, `firmware_version`. Require `{ "templates_pending": false, "templates_booted": false }`. The update protocol does not reboot the device or acknowledge forms automatically.

The device stages one file, checks sizes and hashes, and atomically replaces its destination. The old file remains intact until replacement. A power or connection interruption may leave a mix of old and new resources; atomicity is per file, not the whole bundle. Run the same update again to resume. It skips identical files. On ESP8266, interruption during the final multipart boundary can delay WebServer processing; test transport recovery on an isolated board before production adoption. Do not use files from a different bundle to resume.

Errors (non-2xx, stop the current operation): 400 invalid inputs/path, 401 unauthorized, 409 mismatch/conflict, 507 insufficient space, 422 content mismatch, 500 filesystem error, 503 low memory. No unknown-file deletion or device archive extraction is supported.

## Reference client

Use `tools/resource_update.py` from the MY_HOME root. It uses the Python standard library and fresh catalogue response. It does not select modules. It defaults to read-only.

```sh
# Verify a local bundle. No network.
python3 tools/resource_update.py <env>
# Query a device (no writes).
python3 tools/resource_update.py <env> --host <IPv4> --chip <chip_id>
# Write changed resources after operator approval.
python3 tools/resource_update.py <env> --host <IPv4> --chip <chip_id> --apply
# Acknowledge after separately authorized reboot and successful verification of generated forms.
python3 tools/resource_update.py <env> --host <IPv4> --chip <chip_id> --forms-verified
```

The separate `platformio-device-tool` project must use `tools/resource_catalog.py <env>` or parse the native target response. It must verify `catalog_version`, the exact selected `profile`, `bundle_path` containment and all bytes/hashes. It must not replicate MY_HOME module-selection rules. Its UI must distinguish selective update from full filesystem replacement, display dry-run and failures, and require explicit approval before writing. The manifest contains no device IP or credentials.
