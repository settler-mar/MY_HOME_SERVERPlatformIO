#!/usr/bin/env python3
"""Live temperature logger + calibration helper for MY_HOME firmware.

Polls `/values` on a device, keeps a redrawing table on screen with min/max/
mean/count per sensor, and logs everything to CSV. Pyrometer readings go to a
sibling CSV so a calibration fit can join them later by timestamp.

Interactive input (bottom of the screen):

    <index> <temperature>        — log pyrometer value for sensor #index
    r                            — reset min/max/mean counters
    q                            — quit

Both `22.5` and `22,5` are accepted. The index is the `#` shown in the table.

Usage:
    tools/temp_log.py 192.168.1.42
    tools/temp_log.py http://my-home.local --interval 10 --out heating.csv
"""

from __future__ import annotations

import argparse
import csv
import curses
import datetime as dt
import json
import math
import sys
import threading
import time
import urllib.error
import urllib.request
from dataclasses import dataclass, field
from pathlib import Path


# -------- firmware poll ------------------------------------------------------

def fetch_values(base: str, timeout: float) -> list[dict]:
    req = urllib.request.Request(base.rstrip("/") + "/values",
                                 headers={"Accept": "application/json"})
    with urllib.request.urlopen(req, timeout=timeout) as resp:
        raw = resp.read().decode("utf-8", errors="replace").strip()
    return json.loads(raw) if raw else []


def to_float(v) -> float | None:
    if v is None:
        return None
    try:
        f = float(v)
    except (TypeError, ValueError):
        return None
    return None if math.isnan(f) else f


def looks_like_celsius(entry: dict) -> bool:
    unit = str(entry.get("units") or entry.get("unit") or "").lower()
    if unit in {"*c", "c", "°c", "degc", "deg_c"} or ("c" in unit and "°" in unit):
        return True
    title = str(entry.get("title") or "").lower()
    code = str(entry.get("code") or "").lower()
    for kw in ("temp", "темпер", "floor", "air", "ntc", "ds18", "boiler"):
        if kw in title or kw in code:
            return True
    return False


def extract_temps(payload, only_485: bool = True) -> dict[str, dict]:
    """Return {code: {"val": float, "title": str}} for every temperature entry.

    When only_485=True (default), keep only RS-485 channel temperatures:
    codes matching 'my_485.devN.temperatureM'. Set --all to disable the filter.
    """
    out: dict[str, dict] = {}
    is_485 = lambda c: c.startswith("my_485.") and ".temperature" in c

    def put(code: str, val: float, title: str) -> None:
        if only_485 and not is_485(code):
            return
        out[code] = {"val": val, "title": title or ""}

    def visit(node, parent_code, parent_title):
        if isinstance(node, list):
            for item in node:
                visit(item, parent_code, parent_title)
            return
        if not isinstance(node, dict):
            return

        code = node.get("code") or parent_code
        title = node.get("title") or parent_title
        val = to_float(node.get("val"))
        if val is not None and code and looks_like_celsius(node):
            put(str(code), val, str(title or ""))

        if "data" in node:
            visit(node["data"], code, title)

        for key in ("air", "floor"):
            fv = to_float(node.get(key))
            if fv is not None and code:
                put(f"{code}.{key}", fv, f"{title} {key}" if title else key)
        for key in ("air_raw", "floor_raw"):
            arr = node.get(key)
            if isinstance(arr, list):
                base = key.split("_")[0]
                for i, item in enumerate(arr):
                    if isinstance(item, dict):
                        fv = to_float(item.get("v"))
                        if fv is not None and code:
                            put(f"{code}.{base}{i}", fv, f"{title} {base}{i}" if title else f"{base}{i}")

        for v2 in node.values():
            if isinstance(v2, (list, dict)):
                visit(v2, code, title)

    visit(payload, None, None)
    return out


# -------- state --------------------------------------------------------------

@dataclass
class SensorStat:
    code: str
    title: str = ""
    last: float | None = None
    n: int = 0
    sum_: float = 0.0
    min_: float = math.inf
    max_: float = -math.inf
    last_pyro: float | None = None
    last_pyro_ts: str | None = None

    def push(self, v: float) -> None:
        self.last = v
        self.n += 1
        self.sum_ += v
        if v < self.min_:
            self.min_ = v
        if v > self.max_:
            self.max_ = v

    def mean(self) -> float | None:
        return self.sum_ / self.n if self.n else None

    def reset(self) -> None:
        self.n = 0
        self.sum_ = 0.0
        self.min_ = math.inf
        self.max_ = -math.inf


@dataclass
class SharedState:
    stats: dict[str, SensorStat] = field(default_factory=dict)
    order: list[str] = field(default_factory=list)   # stable index order
    status: str = "starting..."
    last_poll_ts: str = "-"
    last_error: str = ""
    lock: threading.Lock = field(default_factory=threading.Lock)
    stop: threading.Event = field(default_factory=threading.Event)

    def apply_sample(self, sample: dict[str, dict]) -> list[str]:
        new = []
        with self.lock:
            for code in sorted(sample):
                if code not in self.stats:
                    self.stats[code] = SensorStat(code=code, title=sample[code].get("title", ""))
                    self.order.append(code)
                    new.append(code)
                else:
                    t = sample[code].get("title")
                    if t:
                        self.stats[code].title = t
            for code, entry in sample.items():
                self.stats[code].push(entry["val"])
        return new

    def snapshot(self) -> tuple[list[SensorStat], str, str, str]:
        with self.lock:
            rows = [self.stats[c] for c in self.order]
            return rows, self.status, self.last_poll_ts, self.last_error

    def reset_stats(self) -> None:
        with self.lock:
            for s in self.stats.values():
                s.reset()


# -------- CSV ---------------------------------------------------------------

def read_header(path: Path) -> list[str]:
    if not path.exists():
        return []
    with path.open("r", newline="") as f:
        header = next(csv.reader(f), None)
    if not header or header[0] != "timestamp":
        return []
    return header[1:]


def rewrite_with_header(path: Path, columns: list[str]) -> None:
    tmp = path.with_suffix(path.suffix + ".tmp")
    rows: list[list[str]] = []
    if path.exists():
        with path.open("r", newline="") as f:
            rows = list(csv.reader(f))
    old_header = rows[0] if rows else ["timestamp"]
    new_header = ["timestamp"] + columns
    mapping = {name: i for i, name in enumerate(old_header)}
    with tmp.open("w", newline="") as f:
        w = csv.writer(f)
        w.writerow(new_header)
        for row in rows[1:]:
            w.writerow([row[mapping[name]] if name in mapping and mapping[name] < len(row) else ""
                        for name in new_header])
    tmp.replace(path)


def append_row(path: Path, columns: list[str], ts: str, data: dict[str, dict]) -> None:
    with path.open("a", newline="") as f:
        csv.writer(f).writerow(
            [ts] + [f"{data[c]['val']:.3f}" if c in data else "" for c in columns])


def ensure_pyro_header(path: Path) -> None:
    if not path.exists():
        with path.open("w", newline="") as f:
            csv.writer(f).writerow(["timestamp", "sensor_code", "pyrometer_c", "sensor_value_c", "delta_c"])


# -------- poller thread -----------------------------------------------------

def poller(state: SharedState, base: str, interval: float, timeout: float,
           csv_path: Path, columns_box: list[list[str]], only_485: bool) -> None:
    next_tick = time.monotonic()
    while not state.stop.is_set():
        try:
            payload = fetch_values(base, timeout)
            sample = extract_temps(payload, only_485=only_485)
            ts = dt.datetime.now().isoformat(timespec="seconds")
            with state.lock:
                state.last_poll_ts = ts
                state.status = f"ok ({len(sample)} sensors)"
                state.last_error = ""
            if sample:
                new_codes = state.apply_sample(sample)
                columns = columns_box[0]
                added = [c for c in sorted(sample) if c not in columns]
                if added:
                    columns = sorted(set(columns) | set(added))
                    columns_box[0] = columns
                    rewrite_with_header(csv_path, columns)
                append_row(csv_path, columns_box[0], ts, sample)
        except (urllib.error.URLError, TimeoutError, json.JSONDecodeError, OSError) as e:
            with state.lock:
                state.status = "error"
                state.last_error = str(e)[:120]

        next_tick += interval
        wait = next_tick - time.monotonic()
        if wait < 0:
            next_tick = time.monotonic()
            wait = 0
        state.stop.wait(wait)


# -------- parsing input -----------------------------------------------------

def parse_float_loose(s: str) -> float | None:
    s = s.strip().replace(",", ".")
    try:
        return float(s)
    except ValueError:
        return None


def parse_command(line: str) -> tuple[str, object] | None:
    """Return ('note', (idx, temp)) | ('reset', None) | ('quit', None) | ('error', msg)."""
    line = line.strip()
    if not line:
        return None
    low = line.lower()
    if low in ("q", "quit", "exit"):
        return ("quit", None)
    if low in ("r", "reset"):
        return ("reset", None)
    parts = line.split()
    if len(parts) != 2:
        return ("error", "ожидается: <индекс> <температура>, либо r / q")
    try:
        idx = int(parts[0])
    except ValueError:
        return ("error", f"индекс не число: {parts[0]!r}")
    temp = parse_float_loose(parts[1])
    if temp is None:
        return ("error", f"температура не число: {parts[1]!r}")
    return ("note", (idx, temp))


# -------- curses UI ---------------------------------------------------------

def fmt_t(x: float | None) -> str:
    if x is None or not math.isfinite(x):
        return "   -  "
    return f"{x:7.2f}"


def draw(stdscr, state: SharedState, input_buf: str, msg: str, msg_err: bool,
         base: str, interval: float, csv_path: Path, pyro_path: Path) -> None:
    stdscr.erase()
    h, w = stdscr.getmaxyx()
    rows, status, poll_ts, poll_err = state.snapshot()

    title = f" MY_HOME temp log  {base}  every {interval:.1f}s  csv={csv_path.name} "
    stdscr.addnstr(0, 0, title.ljust(w)[:w], w, curses.A_REVERSE)
    info = f"last: {poll_ts}  status: {status}"
    if poll_err:
        info += f"  err: {poll_err}"
    stdscr.addnstr(1, 0, info[:w], w)

    header = (f"{'#':>3}  {'name':<24}  {'sensor':<28}  "
              f"{'cur':>7}  {'min':>7}  {'max':>7}  {'mean':>7}  "
              f"{'N':>5}  {'pyro':>7}  {'Δ s-p':>7}")
    stdscr.addnstr(3, 0, header[:w], w, curses.A_BOLD)

    first_row = 4
    max_rows = max(0, h - first_row - 4)   # keep room for help + input
    for i, s in enumerate(rows[:max_rows]):
        mean = s.mean()
        delta = (s.last - s.last_pyro) if (s.last is not None and s.last_pyro is not None) else None
        line = (f"{i:>3}  {s.title:<24.24}  {s.code:<28.28}  "
                f"{fmt_t(s.last)}  {fmt_t(s.min_ if s.n else None)}  "
                f"{fmt_t(s.max_ if s.n else None)}  {fmt_t(mean)}  "
                f"{s.n:>5}  {fmt_t(s.last_pyro)}  {fmt_t(delta)}")
        stdscr.addnstr(first_row + i, 0, line[:w], w)

    if len(rows) > max_rows:
        stdscr.addnstr(first_row + max_rows, 0,
                       f" ... ещё {len(rows) - max_rows} датчик(ов) не влезло; расширь терминал ".center(w)[:w],
                       w, curses.A_DIM)

    help_row = h - 3
    stdscr.addnstr(help_row, 0,
                   f"ввод: <#> <t°C>  (напр. 0 22,5)   r=сброс мин/макс  q=выход   pyro -> {pyro_path.name}"[:w],
                   w, curses.A_DIM)
    if msg:
        attr = curses.A_BOLD | (curses.A_REVERSE if msg_err else 0)
        stdscr.addnstr(help_row + 1, 0, msg[:w], w, attr)

    prompt = "> " + input_buf
    stdscr.addnstr(h - 1, 0, prompt[:w], w)
    stdscr.move(h - 1, min(len(prompt), w - 1))
    stdscr.refresh()


def ui_main(stdscr, state: SharedState, base: str, interval: float,
            csv_path: Path, pyro_path: Path) -> None:
    curses.curs_set(1)
    stdscr.nodelay(True)
    stdscr.keypad(True)

    input_buf = ""
    msg = ""
    msg_err = False
    msg_until = 0.0
    last_draw = 0.0

    while not state.stop.is_set():
        now = time.monotonic()
        if msg and now > msg_until:
            msg = ""
        if now - last_draw > 0.2:
            draw(stdscr, state, input_buf, msg, msg_err, base, interval, csv_path, pyro_path)
            last_draw = now

        try:
            ch = stdscr.getch()
        except KeyboardInterrupt:
            state.stop.set()
            break
        if ch == -1:
            time.sleep(0.05)
            continue

        if ch in (curses.KEY_RESIZE,):
            last_draw = 0
            continue
        if ch in (10, 13, curses.KEY_ENTER):
            cmd = parse_command(input_buf)
            input_buf = ""
            if cmd is None:
                continue
            kind, payload = cmd
            if kind == "quit":
                state.stop.set()
                break
            if kind == "error":
                msg = f"✗ {payload}"
                msg_err = True
                msg_until = time.monotonic() + 3.0
                continue
            if kind == "reset":
                state.reset_stats()
                msg = "сброшена статистика min/max/mean/N"
                msg_err = False
                msg_until = time.monotonic() + 2.0
                continue
            if kind == "note":
                idx, temp = payload
                rows, _, _, _ = state.snapshot()
                if idx < 0 or idx >= len(rows):
                    msg = f"✗ индекс {idx} вне диапазона 0..{len(rows)-1}"
                    msg_err = True
                    msg_until = time.monotonic() + 3.0
                    continue
                sensor_code = rows[idx].code
                sensor_val = rows[idx].last
                ts = dt.datetime.now().isoformat(timespec="seconds")
                with state.lock:
                    s = state.stats[sensor_code]
                    s.last_pyro = temp
                    s.last_pyro_ts = ts
                delta = (sensor_val - temp) if sensor_val is not None else None
                with pyro_path.open("a", newline="") as f:
                    csv.writer(f).writerow([
                        ts, sensor_code, f"{temp:.2f}",
                        f"{sensor_val:.3f}" if sensor_val is not None else "",
                        f"{delta:+.3f}" if delta is not None else "",
                    ])
                msg = (f"✓ {sensor_code}: pyro={temp:.2f}  sensor={fmt_t(sensor_val).strip()}  "
                       f"Δ={('%+.2f' % delta) if delta is not None else '-'}")
                msg_err = False
                msg_until = time.monotonic() + 4.0
            continue

        if ch in (curses.KEY_BACKSPACE, 127, 8):
            input_buf = input_buf[:-1]
            continue
        if ch == 27:  # ESC — clear input line
            input_buf = ""
            continue
        if 32 <= ch < 127:
            input_buf += chr(ch)


# -------- entry point --------------------------------------------------------

def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__,
                                 formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("host", help="Device host or full URL (e.g. 192.168.1.42 or http://...)")
    ap.add_argument("--interval", type=float, default=30.0,
                    help="Seconds between polls (default: 30 → ~2880 строк/сутки, "
                         "комфортно для многосуточных прогонов)")
    ap.add_argument("--timeout", type=float, default=4.0, help="HTTP timeout seconds (default: 4)")
    ap.add_argument("--out", default="temp_log.csv", help="Output CSV path")
    ap.add_argument("--pyro-out", default=None, help="Pyrometer CSV (default: <out>.pyro.csv)")
    ap.add_argument("--once", action="store_true", help="Fetch once, print sensors, exit")
    ap.add_argument("--all", action="store_true",
                    help="Логировать все температурные датчики (по умолчанию только my_485.*.temperatureN)")
    args = ap.parse_args()
    only_485 = not args.all

    base = args.host if args.host.startswith("http") else f"http://{args.host}"
    csv_path = Path(args.out)
    pyro_path = Path(args.pyro_out) if args.pyro_out else csv_path.with_suffix(csv_path.suffix + ".pyro.csv")

    if args.once:
        temps = extract_temps(fetch_values(base, args.timeout), only_485=only_485)
        if not temps:
            print("No temperature-like entries found.", file=sys.stderr)
            return 1
        for i, k in enumerate(sorted(temps)):
            e = temps[k]
            print(f"{i:>3}  {e.get('title',''):24.24}  {k:40s} {e['val']:8.2f} °C")
        return 0

    resume_rows = 0
    if csv_path.exists():
        columns = read_header(csv_path)
        with csv_path.open("r", newline="") as f:
            resume_rows = max(0, sum(1 for _ in f) - 1)
        if not columns and resume_rows > 0:
            print(f"WARN: {csv_path} существует, но без корректного заголовка — "
                  f"новые строки могут не совпасть по колонкам.", file=sys.stderr)
    else:
        columns = []
        rewrite_with_header(csv_path, columns)
    ensure_pyro_header(pyro_path)

    state = SharedState()
    if resume_rows:
        state.status = f"resumed, {resume_rows} prev rows, {len(columns)} known sensors"
    columns_box = [columns]
    t = threading.Thread(target=poller,
                         args=(state, base, args.interval, args.timeout, csv_path, columns_box, only_485),
                         daemon=True)
    t.start()

    try:
        curses.wrapper(ui_main, state, base, args.interval, csv_path, pyro_path)
    finally:
        state.stop.set()
        t.join(timeout=2.0)
    return 0


if __name__ == "__main__":
    sys.exit(main())
