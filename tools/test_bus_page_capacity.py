"""Проверить объём документов ArduinoJson 6 для страниц MY_485 на ESP32."""
import json
from pathlib import Path
import re

ROOT = Path(__file__).resolve().parents[1]


def memory(page):
    strings = set()

    def slots(value):
        if isinstance(value, dict):
            strings.update(value)
            return len(value) + sum(map(slots, value.values()))
        if isinstance(value, list):
            return len(value) + sum(map(slots, value))
        if isinstance(value, str):
            strings.add(value)
        return 0

    # Один слот ESP32 занимает 16 Б. ArduinoJson хранит одинаковые строки один раз.
    count = slots(page)
    return count * 16 + sum(len(s.encode()) + 1 for s in strings)


def check():
    source = (ROOT / 'src/module/my_485.h').read_text()
    loads = re.findall(r'tryLoad\("MY_485 [^"]*page", (baseJson|"/pages_base/[^"]+"), \w+, (\d+)\)', source)
    paths = {p.name for p in (ROOT / 'data/pages_base').glob('my_485*.json')}
    for path, limit in loads:
        name = 'my_485.json' if path == 'baseJson' else Path(path.strip('"')).name
        paths.remove(name)
        page = json.loads((ROOT / 'data/pages_base' / name).read_text())
        used = memory(page)
        print(name, used, '/', limit)
        if used > int(limit):
            raise ValueError(name)
    if paths:
        raise ValueError(sorted(paths))


if __name__ == '__main__':
    check()
