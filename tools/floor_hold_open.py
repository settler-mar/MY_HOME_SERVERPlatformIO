#!/usr/bin/env python3
"""Keep floor-heating zones manually open for a long calibration run.

Firmware caps a single `cmd=open` to 1 hour (FH_MANUAL_MAX_S in
src/module/floor_heating.h). This script re-arms the override every N minutes
on every requested zone, so the valves stay open for hours or days without a
firmware change. Ctrl+C — restores every held zone to auto.

Usage:
    tools/floor_hold_open.py 192.168.1.42                 # all zones from /values
    tools/floor_hold_open.py 192.168.1.42 --zones 0,2,3   # only these zones
    tools/floor_hold_open.py 192.168.1.42 --dur 3600 --refresh 2700
    tools/floor_hold_open.py 192.168.1.42 --release-only  # just restore to auto

Pair with `tools/temp_log.py` running in another terminal.
"""

from __future__ import annotations

import argparse
import datetime as dt
import json
import re
import signal
import sys
import time
import urllib.error
import urllib.parse
import urllib.request


def post(base: str, path: str, params: dict, timeout: float = 5.0) -> dict | str:
    url = base.rstrip("/") + path
    body = urllib.parse.urlencode(params).encode()
    req = urllib.request.Request(url, data=body, method="POST",
                                 headers={"Content-Type": "application/x-www-form-urlencoded",
                                          "Accept": "application/json"})
    with urllib.request.urlopen(req, timeout=timeout) as resp:
        raw = resp.read().decode("utf-8", errors="replace").strip()
    try:
        return json.loads(raw)
    except json.JSONDecodeError:
        return raw


def get_json(base: str, path: str, timeout: float = 5.0):
    req = urllib.request.Request(base.rstrip("/") + path,
                                 headers={"Accept": "application/json"})
    with urllib.request.urlopen(req, timeout=timeout) as resp:
        raw = resp.read().decode("utf-8", errors="replace").strip()
    return json.loads(raw)


def discover_zones(base: str) -> list[int]:
    """Walk /values, return zone indices present under floor_heating."""
    data = get_json(base, "/values")
    seen = set()

    def visit(node):
        if isinstance(node, list):
            for x in node:
                visit(x)
        elif isinstance(node, dict):
            code = str(node.get("code", ""))
            m = re.match(r"floor_heating\.z(\d+)$", code)
            if m:
                seen.add(int(m.group(1)))
            for v in node.values():
                if isinstance(v, (list, dict)):
                    visit(v)

    visit(data)
    return sorted(seen)


def hold_all(base: str, zones: list[int], dur: int) -> None:
    for z in zones:
        res = post(base, "/floor_heating", {"cmd": "open", "zone": z, "dur": dur})
        msg = res.get("msg") if isinstance(res, dict) else str(res)
        err = res.get("err") if isinstance(res, dict) else None
        ts = dt.datetime.now().strftime("%H:%M:%S")
        print(f"[{ts}] zone {z}: {'ERR ' + err if err else msg}", flush=True)


def release_all(base: str, zones: list[int]) -> None:
    for z in zones:
        try:
            res = post(base, "/floor_heating", {"cmd": "auto", "zone": z})
            msg = res.get("msg") if isinstance(res, dict) else str(res)
            print(f"  release zone {z}: {msg}", flush=True)
        except Exception as e:
            print(f"  release zone {z}: ERROR {e}", file=sys.stderr)


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__,
                                 formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("host", help="Device host or full URL")
    ap.add_argument("--zones", default=None,
                    help="Comma-separated zone indices (default: all discovered via /values)")
    ap.add_argument("--dur", type=int, default=3600,
                    help="Per-call duration seconds (max 3600 by firmware cap, default: 3600)")
    ap.add_argument("--refresh", type=int, default=2700,
                    help="Seconds between re-arms (default: 2700 = 45 min)")
    ap.add_argument("--release-only", action="store_true",
                    help="Send cmd=auto to all zones and exit (undo a stuck hold)")
    args = ap.parse_args()

    base = args.host if args.host.startswith("http") else f"http://{args.host}"

    if args.zones:
        zones = [int(z) for z in args.zones.split(",") if z.strip()]
    else:
        try:
            zones = discover_zones(base)
        except Exception as e:
            print(f"discover failed: {e}", file=sys.stderr)
            return 1
        if not zones:
            print("no floor_heating zones found in /values", file=sys.stderr)
            return 1
    print(f"zones: {zones}", flush=True)

    if args.release_only:
        release_all(base, zones)
        return 0

    stop = {"flag": False}
    def _handler(signum, frame):
        stop["flag"] = True
    signal.signal(signal.SIGINT, _handler)
    signal.signal(signal.SIGTERM, _handler)

    print(f"holding valves open; re-arm every {args.refresh}s with dur={args.dur}s. Ctrl+C to release.", flush=True)
    try:
        while not stop["flag"]:
            hold_all(base, zones, args.dur)
            # sleep in short slices to react to Ctrl+C
            end = time.monotonic() + args.refresh
            while not stop["flag"] and time.monotonic() < end:
                time.sleep(0.5)
    finally:
        print("releasing zones to auto...", flush=True)
        release_all(base, zones)

    return 0


if __name__ == "__main__":
    sys.exit(main())
