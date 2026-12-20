#!/usr/bin/env python3
"""Autonomous high-resolution heating monitor for the MY_HOME master/slave pair.

Reads WebSocket value updates, periodically polls ``/info`` for health, and
records everything into JSONL files.  A compact live dashboard is drawn in the
terminal.  The controllers are never written to.  Stop with Ctrl+C or let
``--hours`` expire.
"""

from __future__ import annotations

import argparse
import datetime as dt
import json
import math
import os
import platform
import shutil
import signal
import sys
import threading
import time
import urllib.error
import urllib.request
import uuid
from collections import deque
from pathlib import Path
from typing import Any

try:
    import websocket
except ImportError:
    websocket = None


DEFAULT_DEVICES = {
    "master": "192.168.1.222",
    "slave": "192.168.1.243",
}

INTERESTING_PREFIXES = (
    "boiler_ctrl.",
    "BOILER_TRANSPORT.",
    "opentherm.",
    "floor_heating.",
    "my_home_link.",
    "status.",
    "sensors.",
    "rfh.",
)

OPEN_STATES = {"open", "maintenance_open"}
OPENING_STATES = {"opening", "maintenance_opening"}
MONITOR_VERSION = 3

ANSI_CLEAR = "\033[2J\033[H"
ANSI_HOME = "\033[H"
ANSI_EL = "\033[K"
ANSI_HIDE = "\033[?25l"
ANSI_SHOW = "\033[?25h"

RESET = "\033[0m"
BOLD = "\033[1m"
DIM = "\033[2m"
FG_RED = "\033[31m"
FG_GREEN = "\033[32m"
FG_YELLOW = "\033[33m"
FG_BLUE = "\033[34m"
FG_MAGENTA = "\033[35m"
FG_CYAN = "\033[36m"
FG_WHITE = "\033[37m"
FG_GRAY = "\033[90m"
BG_RED = "\033[41m"


def visible_len(text: str) -> int:
    """Length of a string ignoring ANSI SGR escapes."""
    out = 0
    i = 0
    while i < len(text):
        if text[i] == "\033":
            j = text.find("m", i)
            if j < 0:
                break
            i = j + 1
            continue
        out += 1
        i += 1
    return out


def fit(text: str, width: int) -> str:
    vl = visible_len(text)
    if vl >= width:
        return text  # trimming ANSI-aware is error-prone; leave as-is.
    return text + " " * (width - vl)


def timestamp() -> dict[str, Any]:
    now = dt.datetime.now().astimezone()
    return {
        "ts": time.time(),
        "time": now.isoformat(timespec="milliseconds"),
    }


def json_scalar(value: Any) -> str:
    if value is None:
        return ""
    if isinstance(value, bool):
        return "1" if value else "0"
    if isinstance(value, float):
        if math.isfinite(value) and value == int(value):
            return str(int(value))
        return repr(value)
    if isinstance(value, (str, int)):
        return str(value)
    return json.dumps(value, ensure_ascii=False, separators=(",", ":"))


def values_equal(old: str | None, new: str) -> bool:
    if old is None:
        return False
    if old == new:
        return True
    try:
        return math.isclose(float(old), float(new), rel_tol=1e-6, abs_tol=1e-6)
    except ValueError:
        return False


def flatten_values(payload: Any) -> dict[str, str]:
    """Flatten the mixed /values tree to the same codes used by WebSocket."""
    result: dict[str, str] = {}

    def visit(node: Any, inherited_code: str = "") -> None:
        if isinstance(node, list):
            for item in node:
                visit(item, inherited_code)
            return
        if not isinstance(node, dict):
            return
        code = str(node.get("code") or inherited_code or "")
        if code and "val" in node:
            result[code] = json_scalar(node["val"])
        if code and "valve_state" in node and not isinstance(node["valve_state"], (dict, list)):
            result[f"{code}.valve_state"] = json_scalar(node["valve_state"])
        for value in node.values():
            if isinstance(value, (dict, list)):
                visit(value, code)

    visit(payload)
    return result


def as_int(value: Any) -> int | None:
    try:
        return int(float(value))
    except (TypeError, ValueError):
        return None


def as_float(value: Any) -> float | None:
    try:
        return float(value)
    except (TypeError, ValueError):
        return None


def fmt_bytes(n: int) -> str:
    if n < 1024:
        return f"{n} B"
    if n < 1024 * 1024:
        return f"{n / 1024:.1f} KB"
    return f"{n / (1024 * 1024):.2f} MB"


def fmt_duration(seconds: float) -> str:
    seconds = int(seconds)
    h, rem = divmod(seconds, 3600)
    m, s = divmod(rem, 60)
    return f"{h:02d}:{m:02d}:{s:02d}"


class JsonlWriter:
    def __init__(self, path: Path) -> None:
        self.path = path
        self.lock = threading.Lock()
        self.stream = path.open("a", encoding="utf-8", buffering=1)
        self.count = 0
        self.bytes = 0
        self.closed = False

    def write(self, record: dict[str, Any]) -> None:
        row = timestamp()
        row.update(record)
        line = json.dumps(row, ensure_ascii=False, separators=(",", ":")) + "\n"
        with self.lock:
            if self.closed:
                return
            self.stream.write(line)
            self.stream.flush()
            self.count += 1
            self.bytes += len(line.encode("utf-8"))

    def close(self) -> None:
        with self.lock:
            if not self.closed:
                self.closed = True
                self.stream.close()


class DeviceState:
    def __init__(self, name: str, host: str) -> None:
        self.name = name
        self.host = host
        self.values: dict[str, str] = {}
        self.connected = False
        self.last_rx_mono: float | None = None
        self.ws_connects = 0
        self.ws_disconnects = 0
        self.health_errors = 0
        self.changes_total = 0
        self.changes_window: deque[float] = deque(maxlen=400)
        self.last_info: dict[str, Any] | None = None
        self.last_info_mono: float | None = None
        self.lock = threading.Lock()

    def snapshot(self) -> dict[str, str]:
        with self.lock:
            return dict(self.values)


class HeatingMonitor:
    def __init__(self, args: argparse.Namespace, output: Path) -> None:
        self.args = args
        self.output = output
        self.stop = threading.Event()
        self.devices = {
            "master": DeviceState("master", args.master),
            "slave": DeviceState("slave", args.slave),
        }
        self.events = JsonlWriter(output / "events.jsonl")
        self.samples = JsonlWriter(output / "samples.jsonl")
        self.health = JsonlWriter(output / "health.jsonl")
        self.threads: list[threading.Thread] = []
        self.started_mono = time.monotonic()
        self.started_wall = time.time()

        # Live counters surfaced by the dashboard and summary.json.
        self.orphan_since_mono: float | None = None
        self.orphan_events = 0
        self.orphan_total_s = 0.0
        self.last_stall_mono: dict[str, float] = {}
        self.heating_on = False
        self.heating_on_since_mono: float | None = None
        self.heating_cycles = 0
        self.on_min_s: float | None = None
        self.off_min_s: float | None = None
        self.last_heating_off_mono: float | None = None
        self.last_events: deque[str] = deque(maxlen=6)

    def event(self, kind: str, **fields: Any) -> None:
        self.events.write({"kind": kind, **fields})
        if kind in ("ws_disconnect", "ws_connect_error", "ws_stall",
                    "orphan_heat_start", "orphan_heat_end", "heating_cycle",
                    "health_error"):
            tag = fields.get("device") or ""
            self.last_events.append(
                f"{dt.datetime.now().strftime('%H:%M:%S')} {kind}"
                + (f" [{tag}]" if tag else "")
                + (f" {fields.get('reason', '')}" if fields.get('reason') else "")
            )

    def update_value(self, dev: DeviceState, key: str, value: str, source: str) -> None:
        if not key.startswith(INTERESTING_PREFIXES):
            return
        with dev.lock:
            old = dev.values.get(key)
            dev.values[key] = value
            dev.last_rx_mono = time.monotonic()
        if source == "ws" and not values_equal(old, value):
            dev.changes_total += 1
            dev.changes_window.append(time.monotonic())
            self.event(
                "value_change",
                device=dev.name,
                key=key,
                old=old,
                new=value,
            )
        if dev.name == "master" and key == "opentherm.ch_active":
            self.update_heating_cycle(as_int(value) == 1)

    def update_heating_cycle(self, heating_on: bool) -> None:
        now_mono = time.monotonic()
        if heating_on and not self.heating_on:
            self.heating_on = True
            off_s = now_mono - self.last_heating_off_mono if self.last_heating_off_mono else None
            if off_s is not None:
                if self.off_min_s is None or off_s < self.off_min_s:
                    self.off_min_s = off_s
            self.heating_on_since_mono = now_mono
            self.heating_cycles += 1
            self.event("heating_cycle", state="on", off_s=round(off_s, 1) if off_s else None)
        elif not heating_on and self.heating_on:
            on_s = now_mono - self.heating_on_since_mono if self.heating_on_since_mono else 0.0
            if self.on_min_s is None or on_s < self.on_min_s:
                self.on_min_s = on_s
            self.heating_on = False
            self.last_heating_off_mono = now_mono
            self.event("heating_cycle", state="off", on_s=round(on_s, 1))

    def ws_loop(self, dev: DeviceState) -> None:
        assert websocket is not None
        url = f"ws://{dev.host}:81"
        while not self.stop.is_set():
            ws = None
            try:
                ws = websocket.create_connection(url, timeout=self.args.timeout)
                ws.settimeout(15)
                dev.connected = True
                dev.last_rx_mono = time.monotonic()
                dev.ws_connects += 1
                self.event("ws_connect", device=dev.name, host=dev.host)
                ws.send("values")
                while not self.stop.is_set():
                    try:
                        message = ws.recv()
                    except websocket.WebSocketTimeoutException:
                        try:
                            ws.ping()
                        except Exception:
                            break
                        continue
                    if not message or "#" not in message:
                        continue
                    key, value = message.split("#", 1)
                    self.update_value(dev, key, value, "ws")
            except Exception as exc:
                if not self.stop.is_set():
                    if dev.connected:
                        dev.ws_disconnects += 1
                        self.event("ws_disconnect", device=dev.name, reason=str(exc))
                    else:
                        self.event("ws_connect_error", device=dev.name, reason=str(exc))
                dev.connected = False
                self.stop.wait(self.args.reconnect_delay)
            finally:
                if ws is not None:
                    try:
                        ws.close()
                    except Exception:
                        pass
                dev.connected = False

    def fetch_json(self, dev: DeviceState, path: str, max_bytes: int = 1_000_000) -> tuple[Any, int, float, str]:
        started = time.monotonic()
        request = urllib.request.Request(
            f"http://{dev.host}{path}", headers={"Accept": "application/json"}
        )
        try:
            with urllib.request.urlopen(request, timeout=self.args.timeout) as response:
                status = int(response.status)
                raw = response.read(max_bytes + 1)
                if len(raw) > max_bytes:
                    raise ValueError(f"{path} oversized (>{max_bytes} bytes)")
                text = raw.decode("utf-8", errors="replace")
            return json.loads(text), status, (time.monotonic() - started) * 1000.0, ""
        except (urllib.error.URLError, TimeoutError, ValueError, json.JSONDecodeError, OSError) as exc:
            return None, 0, (time.monotonic() - started) * 1000.0, str(exc)

    def poll_device(self, dev: DeviceState, include_values: bool) -> None:
        info, info_status, info_ms, info_error = self.fetch_json(dev, "/info")
        values_status = 0
        values_ms = 0.0
        values_error = ""
        if include_values:
            values, values_status, values_ms, values_error = self.fetch_json(dev, "/values")
            if values is not None:
                for key, value in flatten_values(values).items():
                    self.update_value(dev, key, value, "http_resync")
        if info is not None:
            dev.last_info = info
            dev.last_info_mono = time.monotonic()
        if info_error or values_error:
            dev.health_errors += 1
            self.event(
                "health_error",
                device=dev.name,
                info_error=info_error,
                values_error=values_error,
            )
        self.health.write({
            "device": dev.name,
            "host": dev.host,
            "info_status": info_status,
            "info_ms": round(info_ms, 1),
            "info_error": info_error,
            "values_status": values_status,
            "values_ms": round(values_ms, 1),
            "values_error": values_error,
            "info": info,
        })

    def health_loop(self) -> None:
        next_full_resync = 0.0
        while not self.stop.is_set():
            started = time.monotonic()
            include_values = started >= next_full_resync
            if include_values:
                next_full_resync = started + self.args.resync_interval
            for dev in self.devices.values():
                if self.stop.is_set():
                    return
                self.poll_device(dev, include_values)
            elapsed = time.monotonic() - started
            self.stop.wait(max(0.0, self.args.health_interval - elapsed))

    @staticmethod
    def zone_summary(values: dict[str, str]) -> dict[str, list[str]]:
        states: dict[str, str] = {}
        for key, value in values.items():
            if key.startswith("floor_heating.z") and key.endswith(".valve_state"):
                states[key.rsplit(".", 1)[0]] = value
        return {
            "ready": sorted(zone for zone, value in states.items() if value in OPEN_STATES),
            "opening": sorted(zone for zone, value in states.items() if value in OPENING_STATES),
            "closing": sorted(zone for zone, value in states.items() if value == "closing"),
        }

    def write_sample(self) -> None:
        device_rows: dict[str, Any] = {}
        ready_anywhere: list[str] = []
        for name, dev in self.devices.items():
            values = dev.snapshot()
            zones = self.zone_summary(values)
            ready_anywhere.extend(f"{name}:{zone}" for zone in zones["ready"])
            age = (time.monotonic() - dev.last_rx_mono) if dev.last_rx_mono else None
            device_rows[name] = {
                "connected": dev.connected,
                "last_rx_age_s": round(age, 3) if age is not None else None,
                "zones": zones,
            }

        master_values = self.devices["master"].snapshot()
        ch_active = as_int(master_values.get("opentherm.ch_active")) == 1
        dhw_active = as_int(master_values.get("opentherm.dhw_active")) == 1
        flame = as_int(master_values.get("opentherm.flame")) == 1
        # The flame flag is shared by CH and DHW.  Only active central heating
        # requires an open floor loop; DHW flame must not trigger an orphan.
        orphan = ch_active and not ready_anywhere
        now_mono = time.monotonic()
        if orphan and self.orphan_since_mono is None:
            self.orphan_since_mono = now_mono
            self.orphan_events += 1
            self.event("orphan_heat_start")
        elif not orphan and self.orphan_since_mono is not None:
            duration = now_mono - self.orphan_since_mono
            self.orphan_total_s += duration
            self.event("orphan_heat_end", duration_s=round(duration, 3), ready_zones=ready_anywhere)
            self.orphan_since_mono = None

        self.samples.write({
            "kind": "sample",
            "orphan_ch_fire": orphan,
            "ready_zones": ready_anywhere,
            # boiler_on is retained as a compatibility alias, now with the
            # intended meaning: active central heating, not generic flame.
            "boiler_on": self.heating_on,
            "heating_on": self.heating_on,
            "ch_active": ch_active,
            "dhw_active": dhw_active,
            "flame": flame,
            "devices": device_rows,
        })

    def file_stats(self) -> dict[str, tuple[int, int]]:
        return {
            "events.jsonl": (self.events.count, self.events.bytes),
            "samples.jsonl": (self.samples.count, self.samples.bytes),
            "health.jsonl": (self.health.count, self.health.bytes),
        }

    @staticmethod
    def info_lookup(info: dict[str, Any] | None, *keys: str) -> Any:
        if not isinstance(info, dict):
            return None
        for key in keys:
            if key in info:
                return info[key]
        for value in info.values():
            if isinstance(value, dict):
                found = HeatingMonitor.info_lookup(value, *keys)
                if found is not None:
                    return found
        return None

    def changes_per_min(self, dev: DeviceState) -> float:
        now = time.monotonic()
        while dev.changes_window and now - dev.changes_window[0] > 60.0:
            dev.changes_window.popleft()
        return float(len(dev.changes_window))

    def valve_state_colored(self, state: str) -> str:
        if state in OPEN_STATES:
            return f"{FG_GREEN}{state}{RESET}"
        if state in OPENING_STATES:
            return f"{FG_YELLOW}{state}{RESET}"
        if state == "closing":
            return f"{FG_YELLOW}{state}{RESET}"
        if state == "fault":
            return f"{FG_RED}{BOLD}{state}{RESET}"
        if state == "unknown":
            return f"{FG_GRAY}{state}{RESET}"
        return state

    def render_dashboard(self) -> str:
        cols = shutil.get_terminal_size((120, 40)).columns
        now_mono = time.monotonic()
        elapsed = now_mono - self.started_mono
        remaining = ""
        if self.args.hours > 0:
            left = self.args.hours * 3600.0 - elapsed
            if left > 0:
                remaining = f"  left {fmt_duration(left)}"
        lines: list[str] = []
        header = f" MY_HOME heating monitor · {fmt_duration(elapsed)}{remaining} "
        lines.append(f"{BOLD}{FG_CYAN}{header.center(cols, '─')}{RESET}")

        master = self.devices["master"]
        slave = self.devices["slave"]
        mv = master.snapshot()
        sv = slave.snapshot()

        def dev_line(dev: DeviceState, vals: dict[str, str]) -> str:
            age = (now_mono - dev.last_rx_mono) if dev.last_rx_mono else None
            if age is None:
                age_cell = f"{FG_GRAY}rx   n/a{RESET}"
            elif age > 60:
                age_cell = f"{FG_RED}{BOLD}rx {age:5.1f}s{RESET}"
            elif age > 10:
                age_cell = f"{FG_YELLOW}rx {age:5.1f}s{RESET}"
            else:
                age_cell = f"{FG_GREEN}rx {age:5.1f}s{RESET}"
            conn_cell = f"{FG_GREEN}UP  {RESET}" if dev.connected else f"{FG_RED}{BOLD}DOWN{RESET}"
            drops_cell = (
                f"{FG_YELLOW if dev.ws_disconnects else FG_GRAY}drops {dev.ws_disconnects:3d}{RESET}"
            )
            herr_cell = (
                f"{FG_RED if dev.health_errors else FG_GRAY}herr {dev.health_errors:3d}{RESET}"
            )
            cpm = self.changes_per_min(dev)
            info = dev.last_info
            heap = self.info_lookup(info, "heap", "free_heap", "freeHeap")
            heap_min = self.info_lookup(info, "heap_min", "min_free_heap", "minFreeHeap")
            uptime = self.info_lookup(info, "uptime", "uptime_s")
            rssi = self.info_lookup(info, "rssi", "RSSI")
            temp = self.info_lookup(info, "chip_temp", "temperature", "cpu_temp")
            heap_cell = ""
            if heap is not None:
                heap_i = as_int(heap)
                if heap_i is not None:
                    color = FG_GREEN if heap_i > 40000 else (FG_YELLOW if heap_i > 15000 else FG_RED)
                    heap_cell = f"  heap {color}{heap_i // 1024}K{RESET}"
                    if heap_min is not None:
                        hm = as_int(heap_min)
                        if hm is not None:
                            color_m = FG_GREEN if hm > 20000 else (FG_YELLOW if hm > 8000 else FG_RED)
                            heap_cell += f"/{color_m}{hm // 1024}K{RESET}"
            rssi_cell = ""
            if rssi is not None:
                r = as_int(rssi)
                if r is not None:
                    color = FG_GREEN if r > -65 else (FG_YELLOW if r > -78 else FG_RED)
                    rssi_cell = f"  rssi {color}{r}{RESET}"
            temp_cell = ""
            if temp is not None:
                t = as_float(temp)
                if t is not None:
                    color = FG_GREEN if t < 70 else (FG_YELLOW if t < 80 else FG_RED)
                    temp_cell = f"  cpu {color}{t:.0f}°C{RESET}"
            uptime_cell = ""
            if uptime is not None:
                u = as_int(uptime)
                if u is not None:
                    uptime_cell = f"  up {fmt_duration(u)}"
            return (
                f" {BOLD}{dev.name:<6}{RESET} {dev.host:<15} {conn_cell}  {age_cell}  "
                f"keys {len(vals):4d}  {drops_cell}  {herr_cell}  "
                f"chg {cpm:3.0f}/min{heap_cell}{rssi_cell}{temp_cell}{uptime_cell}"
            )

        lines.append(dev_line(master, mv))
        lines.append(dev_line(slave, sv))
        lines.append(f"{FG_GRAY}{'─' * cols}{RESET}")

        ch_enable = as_int(mv.get("opentherm.ch_enable"))
        ch_active = as_int(mv.get("opentherm.ch_active"))
        dhw_active = as_int(mv.get("opentherm.dhw_active"))
        flame = as_int(mv.get("opentherm.flame"))
        fault = as_int(mv.get("opentherm.fault"))
        connected_ot = as_int(mv.get("opentherm.connected"))
        supply_set = as_float(mv.get("opentherm.supply_set"))
        boiler_ctrl_on = as_int(mv.get("boiler_ctrl.enable"))
        boiler_mode = mv.get("boiler_ctrl.mode", "-")
        boiler_reason = mv.get("boiler_ctrl.reason", mv.get("boiler_ctrl.last_reason", "-"))
        target_temp = as_float(mv.get("boiler_ctrl.target_temperature"))
        supply_read = as_float(mv.get("opentherm.supply"))

        def badge(label: str, on: int | None, invert: bool = False) -> str:
            if on is None:
                return f"{FG_GRAY}{label}:?{RESET}"
            good = (on == 1) ^ invert
            color = FG_GREEN if good else FG_RED
            mark = "●" if on else "○"
            return f"{color}{label}:{mark}{RESET}"

        ctrl_cell = f"{FG_GREEN}ON{RESET}" if boiler_ctrl_on else f"{FG_GRAY}off{RESET}"
        reason_cell = boiler_reason
        if boiler_reason in ("min_off", "small_demand_wait"):
            reason_cell = f"{FG_YELLOW}{boiler_reason}{RESET}"
        elif boiler_reason == "min_on":
            reason_cell = f"{FG_CYAN}{boiler_reason}{RESET}"
        elif boiler_reason == "no_demand_or_stale":
            reason_cell = f"{FG_GRAY}{boiler_reason}{RESET}"
        elif boiler_reason == "demand":
            reason_cell = f"{FG_GREEN}{boiler_reason}{RESET}"

        lines.append(
            f" {BOLD}boiler{RESET}  {badge('ot', connected_ot)} {badge('ch_en', ch_enable)} "
            f"{badge('ch_act', ch_active)} {badge('dhw', dhw_active)} "
            f"{badge('flame', flame)} {badge('fault', fault, invert=True)}  "
            f"ctrl:{ctrl_cell}  mode:{FG_CYAN}{boiler_mode}{RESET}  reason:{reason_cell}"
        )

        def t_cell(v: float | None) -> str:
            if v is None:
                return f"{FG_GRAY}  -  {RESET}"
            return f"{v:5.1f}°C"
        lines.append(
            f" {BOLD}supply{RESET}  target {t_cell(target_temp)}  ot_set {t_cell(supply_set)}  "
            f"read {t_cell(supply_read)}"
        )

        if self.heating_on and self.heating_on_since_mono:
            on_t = f"{FG_GREEN}{(now_mono - self.heating_on_since_mono):.0f}s{RESET}"
            off_t = f"{FG_GRAY}-{RESET}"
        elif self.last_heating_off_mono:
            on_t = f"{FG_GRAY}-{RESET}"
            off_t = f"{FG_YELLOW}{(now_mono - self.last_heating_off_mono):.0f}s{RESET}"
        else:
            on_t = off_t = f"{FG_GRAY}-{RESET}"

        def minmax_cell(v: float | None, warn_below: float) -> str:
            if v is None:
                return f"{FG_GRAY}  -{RESET}"
            color = FG_RED if v < warn_below else FG_GREEN
            return f"{color}{v:.0f}s{RESET}"

        rate = (self.heating_cycles * 3600.0 / elapsed) if elapsed > 60 else 0.0
        rate_color = FG_RED if rate > 10 else (FG_YELLOW if rate > 6 else FG_GREEN)
        lines.append(
            f" {BOLD}CH cycles{RESET}  {self.heating_cycles:4d}  rate {rate_color}{rate:5.1f}/h{RESET}  "
            f"on {on_t:>12}  off {off_t:>12}  "
            f"min_on {minmax_cell(self.on_min_s, 60)}  min_off {minmax_cell(self.off_min_s, 120)}"
        )

        if self.orphan_since_mono is not None:
            active = f"  {BG_RED}{FG_WHITE}{BOLD} ACTIVE +{now_mono - self.orphan_since_mono:.0f}s {RESET}"
        else:
            active = ""
        orph_color = FG_RED if self.orphan_events else FG_GREEN
        lines.append(
            f" {BOLD}orphan{RESET}  events {orph_color}{self.orphan_events:3d}{RESET}  "
            f"total {fmt_duration(self.orphan_total_s)}{active}"
        )

        lines.append(f"{FG_GRAY}{'─' * cols}{RESET}")

        # Per-device aggregate summary
        for name, dev, vals in (("master", master, mv), ("slave", slave, sv)):
            demand = vals.get("floor_heating.demand_percent", "-")
            hl = vals.get("floor_heating.heat_load", "-")
            btemp = vals.get("floor_heating.boiler_temperature", "-")
            maint = vals.get("floor_heating.maintenance_status", "-")
            err = vals.get("floor_heating.error_code", "-")
            err_cell = err
            if err not in ("-", "ok"):
                err_cell = f"{FG_RED}{err}{RESET}"
            demand_i = as_int(demand) or 0
            demand_color = FG_GREEN if demand_i > 0 else FG_GRAY
            lines.append(
                f" {BOLD}{name:<6}{RESET} demand {demand_color}{demand_i:>3d}%{RESET}  "
                f"load {hl:>5}  btemp {btemp:>5}  "
                f"maint {FG_CYAN}{maint}{RESET}  err {err_cell}"
            )

        lines.append(f"{FG_GRAY}{'─' * cols}{RESET}")

        # Per-zone compact table
        zone_rows: list[tuple[str, int, dict[str, str]]] = []
        for name, vals in (("master", mv), ("slave", sv)):
            indices = set()
            for key in vals:
                if key.startswith("floor_heating.z"):
                    idx_str = key[len("floor_heating.z"):].split(".", 1)[0]
                    try:
                        indices.add(int(idx_str))
                    except ValueError:
                        continue
            for idx in sorted(indices):
                zone_rows.append((name, idx, vals))

        if zone_rows:
            lines.append(
                f" {BOLD}{DIM}zone     dev    valve_state        motion  air      floor    setp   target{RESET}"
            )
            for name, idx, vals in zone_rows:
                prefix = f"floor_heating.z{idx}."
                vs = vals.get(prefix + "valve_state", "-")
                motion = vals.get(prefix + "valve_motion_remaining_s", "-")
                air = vals.get(prefix + "air_temperature", "-")
                floor = vals.get(prefix + "floor_temperature", "-")
                setp = vals.get(prefix + "setpoint", "-")
                tgt = vals.get(prefix + "floor_target", "-")
                vs_cell = self.valve_state_colored(vs)
                air_f = as_float(air)
                floor_f = as_float(floor)
                setp_f = as_float(setp)
                air_cell = f"{air_f:5.1f}°C" if air_f is not None else f"{FG_GRAY}   -  {RESET}"
                floor_cell = f"{floor_f:5.1f}°C" if floor_f is not None else f"{FG_GRAY}   -  {RESET}"
                if setp_f is not None and air_f is not None:
                    if air_f < setp_f - 0.5:
                        air_cell = f"{FG_YELLOW}{air_f:5.1f}°C{RESET}"
                    elif air_f > setp_f + 0.5:
                        air_cell = f"{FG_CYAN}{air_f:5.1f}°C{RESET}"
                row = (
                    f"  {BOLD}z{idx:<2}{RESET}     {name:<6} {fit(vs_cell, 18)}  "
                    f"{motion:>5}s  {air_cell}  {floor_cell}  {setp:>5}  {tgt:>5}"
                )
                lines.append(row[:cols + 20])  # colors inflate length; keep generous

        lines.append(f"{FG_GRAY}{'─' * cols}{RESET}")

        files = self.file_stats()
        file_parts = []
        for name, (count, nbytes) in files.items():
            file_parts.append(
                f"{BOLD}{name}{RESET} {count:>6d}L / {FG_CYAN}{fmt_bytes(nbytes):>8}{RESET}"
            )
        lines.append(" " + "  ".join(file_parts))
        lines.append(f" {FG_GRAY}out {self.output}{RESET}")

        if self.last_events:
            lines.append(f"{FG_GRAY}{'─ last events '.ljust(cols, '─')}{RESET}")
            for row in list(self.last_events)[-6:]:
                color = FG_YELLOW
                if "orphan" in row:
                    color = FG_RED
                elif "ws_disconnect" in row or "connect_error" in row:
                    color = FG_RED
                elif "heating_cycle" in row:
                    color = FG_CYAN
                lines.append(f" {color}{row}{RESET}")

        return ANSI_HOME + "\n".join(line + ANSI_EL for line in lines) + ANSI_EL + "\n"

    def dashboard_loop(self) -> None:
        sys.stdout.write(ANSI_CLEAR + ANSI_HIDE)
        sys.stdout.flush()
        try:
            while not self.stop.is_set():
                try:
                    sys.stdout.write(self.render_dashboard())
                    sys.stdout.flush()
                except Exception:
                    pass
                self.stop.wait(1.0)
        finally:
            sys.stdout.write(ANSI_SHOW)
            sys.stdout.flush()

    def run(self) -> None:
        self.event(
            "monitor_start",
            pid=os.getpid(),
            version=MONITOR_VERSION,
            hours=self.args.hours,
            sample_interval_s=self.args.sample_interval,
            health_interval_s=self.args.health_interval,
            resync_interval_s=self.args.resync_interval,
        )
        for dev in self.devices.values():
            thread = threading.Thread(target=self.ws_loop, args=(dev,), daemon=True)
            thread.start()
            self.threads.append(thread)
        health_thread = threading.Thread(target=self.health_loop, daemon=True)
        health_thread.start()
        self.threads.append(health_thread)
        dashboard_thread: threading.Thread | None = None
        if not self.args.no_dashboard and sys.stdout.isatty():
            dashboard_thread = threading.Thread(target=self.dashboard_loop, daemon=True)
            dashboard_thread.start()
            self.threads.append(dashboard_thread)

        deadline_mono = self.started_mono + self.args.hours * 3600.0 if self.args.hours > 0 else None
        next_sample = time.monotonic()
        try:
            while not self.stop.is_set():
                now_mono = time.monotonic()
                if deadline_mono is not None and now_mono >= deadline_mono:
                    break
                if now_mono >= next_sample:
                    self.write_sample()
                    next_sample = now_mono + self.args.sample_interval
                for dev in self.devices.values():
                    if not dev.connected or dev.last_rx_mono is None:
                        continue
                    age = now_mono - dev.last_rx_mono
                    last = self.last_stall_mono.get(dev.name, 0.0)
                    if age >= 60 and (now_mono - last) >= 60:
                        self.event("ws_stall", device=dev.name, last_rx_age_s=round(age, 1))
                        self.last_stall_mono[dev.name] = now_mono
                self.stop.wait(0.2)
        finally:
            self.stop.set()
            for t in self.threads:
                t.join(timeout=5.0)
            elapsed = time.time() - self.started_wall
            self.event("monitor_stop", elapsed_s=round(elapsed, 3))
            summary = {
                "version": MONITOR_VERSION,
                "started": dt.datetime.fromtimestamp(self.started_wall).astimezone().isoformat(),
                "stopped": dt.datetime.now().astimezone().isoformat(),
                "elapsed_s": round(elapsed, 3),
                "counters": {
                    "orphan_events": self.orphan_events,
                    "orphan_total_s": round(self.orphan_total_s, 3),
                    "heating_cycles": self.heating_cycles,
                    "heating_on_min_s": round(self.on_min_s, 1) if self.on_min_s is not None else None,
                    "heating_off_min_s": round(self.off_min_s, 1) if self.off_min_s is not None else None,
                    "ws_connects": {n: d.ws_connects for n, d in self.devices.items()},
                    "ws_disconnects": {n: d.ws_disconnects for n, d in self.devices.items()},
                    "health_errors": {n: d.health_errors for n, d in self.devices.items()},
                },
                "records": {
                    name: {"lines": count, "bytes": nbytes}
                    for name, (count, nbytes) in self.file_stats().items()
                },
            }
            (self.output / "summary.json").write_text(
                json.dumps(summary, ensure_ascii=False, indent=2) + "\n", encoding="utf-8"
            )
            self.events.close()
            self.samples.close()
            self.health.close()


def parse_args() -> argparse.Namespace:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--master", default=DEFAULT_DEVICES["master"], help="master IP/hostname")
    parser.add_argument("--slave", default=DEFAULT_DEVICES["slave"], help="slave IP/hostname")
    parser.add_argument("--hours", type=float, default=0.0,
                        help="run time in hours; default 0 means until Ctrl+C")
    parser.add_argument("--sample-interval", type=float, default=2.0, help="seconds between samples")
    parser.add_argument("--health-interval", type=float, default=60.0, help="seconds between /info polls")
    parser.add_argument("--resync-interval", type=float, default=900.0,
                        help="seconds between /values resyncs (0 = never)")
    parser.add_argument("--timeout", type=float, default=5.0, help="network timeout in seconds")
    parser.add_argument("--reconnect-delay", type=float, default=3.0, help="WebSocket reconnect delay")
    parser.add_argument("--out", type=Path, default=None, help="output directory")
    parser.add_argument("--no-dashboard", action="store_true", help="disable the live terminal dashboard")
    args = parser.parse_args()
    if args.hours < 0 or args.sample_interval <= 0 or args.health_interval <= 0 or args.timeout <= 0:
        parser.error("hours must be >= 0; intervals and timeout must be > 0")
    if args.resync_interval < 0:
        parser.error("resync-interval must be >= 0")
    if args.resync_interval == 0:
        args.resync_interval = float("inf")
    return args


def main() -> int:
    args = parse_args()
    if websocket is None:
        print("Missing dependency: install it with 'python3 -m pip install websocket-client'", file=sys.stderr)
        return 2

    stamp = dt.datetime.now().astimezone().strftime("%Y%m%d-%H%M%S")
    base = args.out or Path(__file__).resolve().parents[1] / "logs" / f"heating-night-{stamp}"
    output = base
    if output.exists():
        output = base.with_name(f"{base.name}-{uuid.uuid4().hex[:6]}")
    output.mkdir(parents=True, exist_ok=True)
    metadata = {
        "monitor_version": MONITOR_VERSION,
        "created": dt.datetime.now().astimezone().isoformat(),
        "python": platform.python_version(),
        "master": args.master,
        "slave": args.slave,
        "hours": args.hours,
        "sample_interval_s": args.sample_interval,
        "health_interval_s": args.health_interval,
        "resync_interval_s": args.resync_interval if args.resync_interval != float("inf") else 0,
    }
    (output / "metadata.json").write_text(
        json.dumps(metadata, ensure_ascii=False, indent=2) + "\n", encoding="utf-8"
    )

    monitor = HeatingMonitor(args, output)

    def stop_monitor(_signum: int, _frame: Any) -> None:
        monitor.stop.set()

    signal.signal(signal.SIGTERM, stop_monitor)
    signal.signal(signal.SIGINT, stop_monitor)
    if args.no_dashboard or not sys.stdout.isatty():
        print(f"Heating monitor is running. Logs: {output}")
        print("Stop with Ctrl+C; the controllers are read-only.")
    monitor.run()
    if args.no_dashboard or not sys.stdout.isatty():
        print(f"Finished. Send the whole directory: {output}")
    else:
        sys.stdout.write("\n")
        print(f"Finished. Logs: {output}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
