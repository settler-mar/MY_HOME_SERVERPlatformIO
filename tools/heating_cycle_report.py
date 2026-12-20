"""Summarize observed central-heating burner cycles from a JSONL monitor log."""
import argparse
from collections import defaultdict
from datetime import datetime
import json
from pathlib import Path
from statistics import median
from zoneinfo import ZoneInfo


def summarize(rows, max_gap=30, short_seconds=180):
    hours = defaultdict(lambda: dict(starts=0, complete=0, short=0, durations=[], coverage=0))
    previous = started = None
    for row in rows:
        when = datetime.fromisoformat(row["time"]).timestamp()
        local = datetime.fromtimestamp(when, ZoneInfo("Europe/Kyiv"))
        hour = local.replace(minute=0, second=0, microsecond=0).timestamp()
        hour_stats = hours[hour]
        b = row["boiler"]
        if (b.get("connected") != "Есть связь" or b.get("dhw_state") != "Неактивно" or
                b.get("heating_state") not in ("Активно", "Неактивно") or
                b.get("flame_state") not in ("Есть пламя", "Нет пламени") or
                "master restarted" in row.get("alerts", [])):
            previous = started = None
            continue
        burning = b["flame_state"] == "Есть пламя"
        if burning and b["heating_state"] != "Активно":
            previous = started = None
            continue
        if previous and 0 < when - previous[0] <= max_gap:
            before, was_burning = previous
            first = max(before, hour)
            hour_stats["coverage"] += when - first
            if before < hour:
                hours[hour - 3600]["coverage"] += hour - before
            if burning and not was_burning:
                started = when, hour
                hour_stats["starts"] += 1
            elif was_burning and not burning and started:
                beginning, start_hour = started
                stats = hours[start_hour]
                duration = when - beginning
                stats["complete"] += 1
                stats["short"] += duration < short_seconds
                stats["durations"].append(duration)
                started = None
        else:
            started = None
        previous = when, burning
    return hours


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("log", type=Path)
    parser.add_argument("--short", type=int, default=180, help="short cycle threshold in seconds")
    parser.add_argument("--max-gap", type=int, default=30, help="maximum gap in seconds")
    args = parser.parse_args()
    with args.log.open() as log:
        hours = summarize((json.loads(line) for line in log if line.strip()), args.max_gap, args.short)
    first = next(iter(hours), None)
    if first is None:
        return
    tz = ZoneInfo("Europe/Kyiv")
    for hour in range(int(first), int(max(hours)) + 1, 3600):
        s = hours[hour]
        mid = f"{median(s['durations']):.0f} с" if s["durations"] else "—"
        print(f"{datetime.fromtimestamp(hour, tz):%d.%m %H:%M %z} | "
              f"данные {s['coverage']/60:.1f}/60 мин | пуски {s['starts']} | "
              f"завершено {s['complete']} | короче {args.short} с: {s['short']} | медиана {mid}")


if __name__ == "__main__":
    main()
