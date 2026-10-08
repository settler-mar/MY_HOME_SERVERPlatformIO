# MY_HOME · local management server

Local Node service that sits beside the webpack build and manages flashed devices.

## Install

```bash
cd web_app/scripts/local_server
npm install
```

(`better-sqlite3` compiles native code — needs a working toolchain. On Debian/Ubuntu: `sudo apt install build-essential python3`.)

If `better-sqlite3` fails to build, the server still starts — only the long-term value history is disabled.

## Run

```bash
cd web_app/scripts/local_server
npm start
```

Opens http://localhost:3030 (set `PORT=` / `HOST=` to override). The UI has five tabs:

- **Devices** — add device IP, see FS status, start/stop value collector.
- **Push** — diff local `web_app/dist/` with the device → push only changed files. Config files from `deploy.config.json → configs[]` are shown greyed out and never pushed.
- **Reflash** — pull configs → OTA firmware → OTA FS (or push files) → restore configs. Firmware/FS URLs point to .bin served by this very server at `/dist/<name>.bin`.
- **Values** — live view of device WebSocket (`ws://<ip>:81`), click an address to see its chart + history list + export CSV. Composite values like `255_0,0_0` are split into separate series `addr#0.0`, `addr#0.1`, …
- **Log** — all operations (push/pull/backup/restore/reflash/collect\_\*). Export CSV.

## Config: `deploy.config.json`

- `dist_dir` — where the webpack build lives (relative to this folder).
- `pages_base_dir` — optional second source folder for `pages_base/*.json`.
- `configs[]` — list of files on the device that must **never** be overwritten by Push and must be backed up before Reflash. Keep this list up to date when adding new config files.
- `ui_globs[]` — what qualifies as a UI file to be diffed and pushed.
- `history.retention_days`, `history.max_points_per_series` — history cleanup caps. Runs hourly.

## Files

```
server.js            — Express + REST + static UI
deploy.js            — list / pull / push / diff / reflash
ws_collector.js      — ws:81 subscriber, composite parser, sqlite history
log.js               — jsonl action log + CSV export
devices.js           — devices.json CRUD
public/              — single-page UI
log.jsonl            — action log (ROTATES at 10MB → .jsonl.<ts>)
history.db           — sqlite history (per-point rows)
manifests/<ip>.json  — last successful push manifest (hash+size per file)
backups/<ip>/<ts>/   — pulled config files, one folder per reflash
```

## How the device-side matches up

Everything uses endpoints that already exist in the firmware (`FILE_EDIT` + `wifi_update` flags):

| Local server call           | Device endpoint              |
|----------------------------|------------------------------|
| diff / list                | `GET /list?dir=/`            |
| pull / backup              | `GET /<file path>`           |
| push                       | `POST /edit` (multipart)     |
| delete                     | `DELETE /edit?path=`         |
| fs info                    | `GET /status`                |
| firmware OTA               | `GET /auto_update?url=`      |
| FS OTA                     | `GET /auto_update_spiffs?url=` |
| values + history           | `ws://<ip>:81`               |

No firmware changes required.
