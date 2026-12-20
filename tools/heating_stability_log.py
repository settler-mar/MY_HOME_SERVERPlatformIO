#!/usr/bin/env python3
"""Collect stability telemetry from the heating master and slave.

The firmware's ``/values`` endpoint is polled and written to a wide CSV:
one row per device and poll, with firmware value ``code`` fields as columns.
This keeps temperatures, zone states, relay commands, uptime, reset reason,
network/MQTT/Home Link diagnostics and internal sensors in one time series.

Examples:
    tools/heating_stability_log.py
    tools/heating_stability_log.py --interval 10 --out logs/heating.csv
    tools/heating_stability_log.py --once --timeout 2

The logger keeps writing a row when a device is unavailable.  In that case
``request_ok`` is 0 and ``error`` contains the reason, which is important for
detecting network outages rather than silently dropping them.
"""

from __future__ import annotations

import argparse
import csv
import datetime as dt
import json
import math
import shutil
import sys
import threading
import time
import urllib.error
import urllib.request
from pathlib import Path
from typing import Any

try:
    import serial
    from serial.tools import list_ports
except ImportError:  # UART capture is optional for installations without pyserial.
    serial = None
    list_ports = None


DEFAULT_DEVICES = {
    "master": "192.168.1.222",
    "slave": "192.168.1.243",
}

BASE_COLUMNS = [
    "timestamp_utc",
    "timestamp_local",
    "device",
    "host",
    "request_ok",
    "http_status",
    "response_ms",
    "error",
]


def scalar(value: Any) -> str:
    """Convert JSON scalars to CSV-safe text without losing booleans."""
    if value is None:
        return ""
    if isinstance(value, bool):
        return "1" if value else "0"
    if isinstance(value, float):
        if math.isnan(value) or math.isinf(value):
            return ""
        return format(value, ".6g")
    if isinstance(value, (str, int, float)):
        return str(value)
    return json.dumps(value, ensure_ascii=False, separators=(",", ":"))


def flatten(payload: Any) -> dict[str, str]:
    """Flatten the firmware value tree to ``code -> value`` pairs.

    Firmware modules use both flat entries (``code``/``val``) and nested zone
    entries (``code`` plus ``air``, ``floor``, ``state`` and raw sensors).
    The inherited code prefix makes both forms usable as CSV columns.
    """
    result: dict[str, str] = {}

    def visit(node: Any, parent_code: str = "") -> None:
        if isinstance(node, list):
            for item in node:
                visit(item, parent_code)
            return
        if not isinstance(node, dict):
            return

        code = str(node.get("code") or parent_code or "")
        if code and "val" in node:
            result[code] = scalar(node["val"])

        # Zone diagnostics expose these fields beside the zone value.
        for key in ("state", "block", "q_air", "q_floor", "air_aggregate",
                    "floor_aggregate", "fallback_s", "air", "floor"):
            if code in result and key in node:
                result[f"{code}.{key}"] = scalar(node[key])

        for key in ("air_raw", "floor_raw"):
            values = node.get(key)
            if isinstance(values, list) and code:
                for index, item in enumerate(values):
                    if not isinstance(item, dict):
                        continue
                    prefix = f"{code}.{key}{index}"
                    if "v" in item:
                        result[prefix] = scalar(item["v"])
                    if "q" in item:
                        result[f"{prefix}.q"] = scalar(item["q"])

        for key, value in node.items():
            if isinstance(value, (dict, list)):
                visit(value, code)

    visit(payload)
    return result


def fetch_values(host: str, timeout: float) -> tuple[dict[str, str], int, float, str]:
    url = f"http://{host}/values"
    request = urllib.request.Request(url, headers={"Accept": "application/json"})
    started = time.monotonic()
    try:
        with urllib.request.urlopen(request, timeout=timeout) as response:
            status = int(response.status)
            raw = response.read().decode("utf-8", errors="replace")
        payload = json.loads(raw) if raw.strip() else []
        return flatten(payload), status, (time.monotonic() - started) * 1000.0, ""
    except (urllib.error.URLError, TimeoutError, json.JSONDecodeError, OSError) as exc:
        return {}, 0, (time.monotonic() - started) * 1000.0, str(exc)


class UartCapture:
    """Best-effort background capture of firmware UART diagnostics."""

    def __init__(self, port_spec: str, baud: int, output: Path) -> None:
        self.port_spec = port_spec
        self.baud = baud
        self.output = output
        self.stop = threading.Event()
        self.thread: threading.Thread | None = None
        self.port = None

    @staticmethod
    def resolve_port(port_spec: str) -> str | None:
        if port_spec != "auto":
            return port_spec
        if list_ports is None:
            return None
        candidates = sorted(
            (entry.device for entry in list_ports.comports()
             if entry.device.startswith(("/dev/ttyUSB", "/dev/ttyACM", "COM"))),
        )
        return candidates[0] if candidates else None

    def start(self) -> bool:
        if serial is None:
            print("UART disabled: install pyserial to enable --uart", file=sys.stderr)
            return False
        port_name = self.resolve_port(self.port_spec)
        if not port_name:
            print("UART disabled: no serial port found", file=sys.stderr)
            return False
        try:
            self.port = serial.Serial(port_name, self.baud, timeout=0.2)
            self.output.parent.mkdir(parents=True, exist_ok=True)
            self.thread = threading.Thread(target=self._run, name="uart-capture", daemon=True)
            self.thread.start()
        except (OSError, serial.SerialException) as exc:
            print(f"UART disabled: cannot open {port_name}: {exc}", file=sys.stderr)
            return False
        print(f"UART capture: {port_name} @ {self.baud} -> {self.output}", file=sys.stderr)
        return True

    def _run(self) -> None:
        assert self.port is not None
        with self.output.open("a", encoding="utf-8") as stream:
            while not self.stop.is_set():
                try:
                    raw = self.port.readline()
                except (OSError, serial.SerialException):
                    break
                if not raw:
                    continue
                text = raw.decode("utf-8", errors="replace").rstrip("\r\n")
                stamp = dt.datetime.now(dt.timezone.utc).isoformat(timespec="milliseconds").replace("+00:00", "Z")
                stream.write(f"{stamp}\t{text}\n")
                stream.flush()

    def close(self) -> None:
        self.stop.set()
        if self.port is not None:
            self.port.close()
        if self.thread is not None:
            self.thread.join(timeout=1.0)


def read_rows(path: Path) -> tuple[list[str], list[list[str]]]:
    if not path.exists():
        return [], []
    with path.open("r", newline="", encoding="utf-8") as stream:
        rows = list(csv.reader(stream))
    return (rows[0], rows[1:]) if rows else ([], [])


def ensure_schema(path: Path, columns: list[str]) -> None:
    """Add new telemetry columns while preserving an existing CSV."""
    old_header, old_rows = read_rows(path)
    if old_header == columns:
        return
    if not old_header:
        path.parent.mkdir(parents=True, exist_ok=True)
        with path.open("w", newline="", encoding="utf-8") as stream:
            csv.writer(stream).writerow(columns)
        return

    positions = {name: index for index, name in enumerate(old_header)}
    temporary = path.with_suffix(path.suffix + ".tmp")
    with temporary.open("w", newline="", encoding="utf-8") as stream:
        writer = csv.writer(stream)
        writer.writerow(columns)
        for row in old_rows:
            writer.writerow([
                row[positions[name]] if name in positions and positions[name] < len(row) else ""
                for name in columns
            ])
    temporary.replace(path)


def append_rows(path: Path, rows: list[dict[str, str]]) -> None:
    columns = list(BASE_COLUMNS)
    old_header, _ = read_rows(path)
    if old_header:
        columns = old_header[:]
    for row in rows:
        for key in row:
            if key not in columns:
                columns.append(key)
    ensure_schema(path, columns)
    with path.open("a", newline="", encoding="utf-8") as stream:
        writer = csv.DictWriter(stream, fieldnames=columns, extrasaction="ignore")
        for row in rows:
            writer.writerow(row)


def value_for(row: dict[str, str], *names: str) -> str:
    """Find a value by exact code or by its suffix."""
    for name in names:
        if name in row:
            return row[name]
    for key, value in row.items():
        if any(key.endswith(name) for name in names):
            return value
    return "-"


def is_temperature_code(code: str) -> bool:
    lowered = code.lower()
    if lowered.endswith((".air_aggregate", ".floor_aggregate", ".q", ".state", ".block",
                         ".q_air", ".q_floor", ".fallback_s")):
        return False
    return any(token in lowered for token in (
        "temperature", ".air", ".floor", "max_floor_t", "boiler_temperature",
    ))


USE_COLOR = True
FRESH_WINDOW_S = 3.0  # highlight values that changed within this many seconds


class C:
    RESET = "\033[0m"
    DIM = "\033[2m"
    BOLD = "\033[1m"
    FG_GREEN = "\033[32m"
    FG_RED = "\033[31m"
    FG_YELLOW = "\033[33m"
    FG_CYAN = "\033[36m"
    FG_MAGENTA = "\033[35m"
    FG_WHITE = "\033[97m"
    BG_FRESH = "\033[48;5;22m"  # dark green highlight for new data
    BG_HEADER = "\033[48;5;236m"


def paint(text: str, *codes: str) -> str:
    if not USE_COLOR or not codes:
        return text
    return "".join(codes) + text + C.RESET


def visible_len(text: str) -> int:
    """Length of text ignoring ANSI escape sequences."""
    out = 0
    in_esc = False
    for ch in text:
        if in_esc:
            if ch == "m":
                in_esc = False
            continue
        if ch == "\033":
            in_esc = True
            continue
        out += 1
    return out


def pad(text: str, width: int, align: str = "<") -> str:
    gap = max(0, width - visible_len(text))
    if align == ">":
        return " " * gap + text
    if align == "^":
        left = gap // 2
        return " " * left + text + " " * (gap - left)
    return text + " " * gap


def compact(value: str, width: int = 18) -> str:
    value = str(value).replace("\n", " ")
    return value if len(value) <= width else value[:width - 1] + "…"


def short_sensor_code(code: str) -> str:
    for prefix, replacement in (
        ("my_485.", "485."),
        ("floor_heating.", "fh."),
        ("internal-sensors.", "chip."),
        ("sensors.", "chip."),
    ):
        if code.startswith(prefix):
            return replacement + code[len(prefix):]
    return code


def colorize_status(up: bool) -> str:
    return paint(" UP ", C.BOLD, C.FG_GREEN) if up else paint("DOWN", C.BOLD, C.FG_RED)


def colorize_mqtt(value: str) -> str:
    low = value.lower()
    if any(tok in low for tok in ("connect", "online", "ok", "up", "1")):
        return paint(compact(value, 8), C.FG_GREEN)
    if value in ("-", ""):
        return paint("-", C.DIM)
    return paint(compact(value, 8), C.FG_YELLOW)


def colorize_ms(value: str) -> str:
    try:
        ms = float(value)
    except (TypeError, ValueError):
        return value
    text = f"{ms:>6.1f}"
    if ms < 150:
        return paint(text, C.FG_GREEN)
    if ms < 400:
        return paint(text, C.FG_YELLOW)
    return paint(text, C.FG_RED)


def temperature_hue(value: str) -> str:
    try:
        t = float(value)
    except (TypeError, ValueError):
        return C.DIM
    if t <= 0.5:
        return C.FG_CYAN
    if t < 10:
        return C.FG_CYAN
    if t < 20:
        return C.FG_GREEN
    if t < 28:
        return C.FG_YELLOW
    if t < 45:
        return C.FG_MAGENTA
    return C.FG_RED


def group_sensor_code(code: str) -> str:
    short = short_sensor_code(code)
    head = short.split(".", 1)[0]
    if short.startswith("fh.z") and ".floor" in short:
        return "fh.zones"
    if short.startswith("fh."):
        return "fh.other"
    if short.startswith("485."):
        return "485"
    if short.startswith("chip."):
        return "chip"
    if "boiler" in short.lower():
        return "boiler"
    return head or "misc"


def render_screen(
    rows: dict[str, dict[str, str]],
    fresh: dict[tuple[str, str], float],
    output: Path,
    interval: float,
) -> None:
    """Render a bounded, in-place terminal monitor with change highlighting."""
    global USE_COLOR
    USE_COLOR = sys.stdout.isatty()
    columns = shutil.get_terminal_size((120, 36))
    width = max(80, columns.columns)
    height = max(16, columns.lines)
    now_mono = time.monotonic()

    def is_fresh(device: str, code: str) -> bool:
        ts = fresh.get((device, code))
        return ts is not None and (now_mono - ts) <= FRESH_WINDOW_S

    def cell(device: str, code: str, text: str, *colors: str) -> str:
        painted = paint(text, *colors) if colors else text
        if is_fresh(device, code):
            painted = paint(painted, C.BG_FRESH, C.BOLD, C.FG_WHITE)
        return painted

    if USE_COLOR:
        sys.stdout.write("\033[2J\033[H")

    stamp = dt.datetime.now().astimezone().strftime("%Y-%m-%d %H:%M:%S")
    title = paint("MY_HOME", C.BOLD, C.FG_CYAN) + paint("  •  ", C.DIM) + paint("HEATING STABILITY", C.BOLD)
    out_text = str(output)
    plain_sub = f"updated {stamp}  •  every {interval:g}s  •  {out_text}"
    if len(plain_sub) > width - 4:
        keep = max(10, width - 4 - len(plain_sub) + len(out_text))
        out_text = "…" + out_text[-(keep - 1):] if keep > 1 else "…"
    subtitle = (
        paint("updated ", C.DIM) + paint(stamp, C.FG_WHITE)
        + paint("  •  every ", C.DIM) + paint(f"{interval:g}s", C.FG_WHITE)
        + paint("  •  ", C.DIM) + paint(out_text, C.FG_CYAN)
    )
    bar = "═" * (width - 2)
    print(paint("╔" + bar + "╗", C.FG_CYAN))
    print(paint("║ ", C.FG_CYAN) + pad(title, width - 3) + paint("║", C.FG_CYAN))
    print(paint("║ ", C.FG_CYAN) + pad(subtitle, width - 3) + paint("║", C.FG_CYAN))
    print(paint("╚" + bar + "╝", C.FG_CYAN))
    print()

    status_headers = ["device", "net", "ip", "up", "reset", "mqtt", "link",
                      "heat", "q", "ms", "chip°C"]
    widths = [6, 4, 15, 8, 5, 8, 8, 4, 3, 6, 7]

    def hline(left: str, mid: str, right: str) -> str:
        return paint(left + mid.join("─" * (w + 2) for w in widths) + right, C.FG_CYAN)

    def row_line(cells: list[str]) -> str:
        sep = paint(" │ ", C.FG_CYAN)
        edge = paint("│ ", C.FG_CYAN)
        tail = paint(" │", C.FG_CYAN)
        return edge + sep.join(pad(c, w) for c, w in zip(cells, widths)) + tail

    print(hline("┌", "┬", "┐"))
    header_cells = [paint(h, C.BOLD, C.FG_WHITE) for h in status_headers]
    print(row_line(header_cells))
    print(hline("├", "┼", "┤"))

    for device in ("master", "slave"):
        row = rows.get(device, {})
        up = row.get("request_ok") == "1"
        ip_val = value_for(row, "system_status.ip", "eth_ip_current", "ip")
        up_val = value_for(row, "system_status.uptime", "uptime", "run_time")
        reset_val = value_for(row, "system_status.reset_reason", "reset_reason", "last_reset")
        mqtt_val = value_for(row, "system_status.mqtt", "mqtt.connected", "mqtt")
        link_val = value_for(row, "system_status.mqtt_link", "home_link", "my_home_link")
        heat_val = value_for(row, "floor_heating.boiler_enable", "boiler_ctrl.enable")
        q_val = value_for(row, "floor_heating.quality", "quality")
        ms_val = row.get("response_ms", "-")
        chip_val = value_for(row, "sensors.temperature", "internal-sensors.temperature", "chip_temperature")

        heat_colored = heat_val
        if heat_val == "1":
            heat_colored = paint(" ON ", C.BOLD, C.FG_RED)
        elif heat_val == "0":
            heat_colored = paint("off ", C.DIM)

        cells = [
            paint(device, C.BOLD),
            colorize_status(up),
            cell(device, "__ip", ip_val, C.FG_WHITE if up else C.DIM),
            cell(device, "__up", str(up_val)),
            str(reset_val),
            cell(device, "__mqtt", colorize_mqtt(str(mqtt_val))),
            cell(device, "__link", colorize_mqtt(str(link_val))),
            heat_colored,
            cell(device, "__q", str(q_val)),
            cell(device, "__ms", colorize_ms(ms_val)),
            cell(device, "__chip", paint(str(chip_val), temperature_hue(chip_val))),
        ]
        print(row_line(cells))
    print(hline("└", "┴", "┘"))

    print()
    print(paint(" TEMPERATURES ", C.BG_HEADER, C.BOLD, C.FG_WHITE)
          + paint("  свежие значения подсвечены", C.DIM))

    label_width = 10
    group_label_width = 10
    max_sensor_lines = max(4, height - 13)
    lines_printed = 0
    overflow = 0

    for device in ("master", "slave"):
        row = rows.get(device, {})
        groups: dict[str, list[tuple[str, str]]] = {}
        for code, value in sorted(row.items()):
            if not is_temperature_code(code):
                continue
            groups.setdefault(group_sensor_code(code), []).append((code, value))

        if not groups:
            continue

        header = paint(pad(device, label_width), C.BOLD, C.FG_CYAN)
        print(header + paint("┬", C.DIM))
        for group, items in sorted(groups.items()):
            tokens: list[str] = []
            for code, value in items:
                short = short_sensor_code(code)
                label = short.split(".", 1)[1] if "." in short else short
                hue = temperature_hue(value)
                token = paint(label, C.DIM) + paint("=", C.DIM) + paint(f"{value}°", hue)
                token = cell(device, code, token)
                tokens.append(token)

            prefix = pad("", label_width) + paint("│ ", C.DIM) + paint(pad(group, group_label_width), C.FG_MAGENTA)
            available = width - visible_len(prefix) - 2
            line_text = prefix
            line_used = 0
            first_on_line = True
            for token in tokens:
                tlen = visible_len(token)
                sep = 2
                need = tlen + (0 if first_on_line else sep)
                if not first_on_line and line_used + need > available:
                    print(line_text)
                    lines_printed += 1
                    if lines_printed >= max_sensor_lines:
                        overflow += 1
                        line_text = ""
                        break
                    line_text = pad("", label_width) + paint("│ ", C.DIM) + pad("", group_label_width)
                    line_used = 0
                    first_on_line = True
                    need = tlen
                if not first_on_line:
                    line_text += "  "
                    line_used += sep
                line_text += token
                line_used += tlen
                first_on_line = False
            if line_text:
                print(line_text)
                lines_printed += 1
            if lines_printed >= max_sensor_lines:
                break
        if lines_printed >= max_sensor_lines:
            break

    if overflow:
        print(pad("", label_width) + paint(f"│ … часть значений не влезла, см. CSV", C.DIM))
    if lines_printed == 0:
        print(pad("", label_width) + paint("│ нет доступных температурных значений", C.DIM))

    print()
    print(paint("Ctrl+C", C.BOLD) + paint(" — остановить сбор", C.DIM))
    sys.stdout.flush()


def make_row(device: str, host: str, timeout: float, now_utc: dt.datetime) -> dict[str, str]:
    values, status, elapsed_ms, error = fetch_values(host, timeout)
    now_local = now_utc.astimezone()
    row = {
        "timestamp_utc": now_utc.isoformat(timespec="seconds").replace("+00:00", "Z"),
        "timestamp_local": now_local.isoformat(timespec="seconds"),
        "device": device,
        "host": host,
        "request_ok": "1" if not error else "0",
        "http_status": str(status) if status else "",
        "response_ms": format(elapsed_ms, ".1f"),
        "error": error,
    }
    row.update(values)
    return row


def parse_args() -> argparse.Namespace:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--master", default=DEFAULT_DEVICES["master"], help="master IP/hostname")
    parser.add_argument("--slave", default=DEFAULT_DEVICES["slave"], help="slave IP/hostname")
    parser.add_argument("--interval", type=float, default=30.0, help="seconds between polls")
    parser.add_argument("--timeout", type=float, default=4.0, help="HTTP timeout per device")
    parser.add_argument("--out", type=Path,
                        default=Path(__file__).resolve().parent / "heating_stability.csv",
                        help="CSV output path")
    parser.add_argument("--uart", nargs="?", const="auto", default=None,
                        metavar="PORT",
                        help="capture firmware UART in background (PORT or auto-detect)")
    parser.add_argument("--uart-baud", type=int, default=115200,
                        help="UART baud rate when --uart is enabled")
    parser.add_argument("--uart-log", type=Path, default=None,
                        help="UART log path (default: CSV name with .uart.log suffix)")
    parser.add_argument("--once", action="store_true", help="collect one sample and exit")
    return parser.parse_args()


IGNORED_FOR_FRESH = {"timestamp_utc", "timestamp_local", "response_ms", "host", "device"}


def main() -> None:
    args = parse_args()
    devices = [("master", args.master), ("slave", args.slave)]
    latest: dict[str, dict[str, str]] = {}
    fresh: dict[tuple[str, str], float] = {}
    uart = None
    if args.uart is not None:
        uart_log = args.uart_log or args.out.with_suffix(args.out.suffix + ".uart.log")
        uart = UartCapture(args.uart, args.uart_baud, uart_log)
        if not uart.start():
            uart = None
    try:
        while True:
            now = dt.datetime.now(dt.timezone.utc)
            rows = [make_row(name, host, args.timeout, now) for name, host in devices]
            append_rows(args.out, rows)
            now_mono = time.monotonic()
            for row in rows:
                device = row["device"]
                previous = latest.get(device, {})
                for code, value in row.items():
                    if code in IGNORED_FOR_FRESH:
                        continue
                    if previous.get(code) != value:
                        fresh[(device, code)] = now_mono
                fresh[(device, "__ms")] = now_mono
                latest[device] = row
            render_screen(latest, fresh, args.out, args.interval)
            if args.once:
                return
            time.sleep(max(0.1, args.interval))
    except KeyboardInterrupt:
        print("\nStopped")
    finally:
        if uart is not None:
            uart.close()


if __name__ == "__main__":
    main()
