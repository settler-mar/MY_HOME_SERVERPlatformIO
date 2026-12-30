"""Офлайн-перенос адресов в новый ZIP. Укажите профиль исходной платы через --board."""
import argparse
from copy import copy
import json
import os
from pathlib import Path
import stat
import subprocess
import sys
from tempfile import TemporaryDirectory
from zipfile import BadZipFile, ZipFile
import zlib

ROOT = Path(__file__).resolve().parents[1]
PROFILES = {'25': 'industrial_panel_eth01', '49': 'kc868_a2_curtain_master'}
HOST = r'''
#include <ArduinoJson.h>
#include <iostream>
#include <string>
using String = std::string;
#include PROFILE
#include "address_storage.h"

int main(int argc, char **argv) {
  String source(std::istreambuf_iterator<char>(std::cin), {});
  String expected, saved, actual, again;
  DynamicJsonDocument doc(65536);
  if (argc == 2 && !strcmp(argv[1], "ha")) {
    if (!SignalStore::readRaw(doc, source) || !SignalStore::decodeHAMqtt(doc) ||
        !HA_PublicationAddress::toTextConfig(doc) || serializeJson(doc, expected) != measureJson(doc)) return 1;
    doc.clear();
    if (!SignalStore::readHA(doc, source) || !SignalStore::prepare(doc, saved, true)) return 1;
    doc.clear();
    if (!SignalStore::readHA(doc, saved) || !SignalStore::prepare(doc, again, true) || saved != again ||
        !HA_PublicationAddress::toTextConfig(doc) || serializeJson(doc, actual) != measureJson(doc)) return 1;
    std::cout << expected << '\0' << actual << '\0' << saved;
    return !std::cout.good();
  }
#ifdef PANEL_SIGNAL_MIGRATION
  SignalStore::panelAliases = false;
  String original;
  if (!SignalStore::decode(source, original) || !SignalStore::read(doc, original)) return 1;
  JsonVariantConst root = doc.as<JsonVariantConst>();
  if (argc == 2 && !strcmp(argv[1], "owner")) {
    std::cout << (SignalStore::panelLayout(root) ? (root.is<JsonArrayConst>() ?
        root.size() : root["configs"].size()) : 0);
    return 0;
  }
  SignalStore::panelAliases = true;
  if (!SignalStore::decode(source, expected)) return 1;
  if (original != expected) {
    if (argc != 2 || (strcmp(argv[1], "3") && strcmp(argv[1], "2"))) return 1;
    if (!strcmp(argv[1], "2") && expected.find("lrewriter-0-3:id=2") != String::npos) return 1;
    if ((root.containsKey("configs") || (root.is<JsonArrayConst>() && root[0].containsKey("type"))) &&
        !SignalStore::panelLayout(root)) return 1;
  }
#else
  if (argc == 2 && !strcmp(argv[1], "owner")) {
    std::cout << 0;
    return 0;
  }
  if (!SignalStore::decode(source, expected)) return 1;
#endif
  if (!SignalStore::encode(source, saved) ||
      !SignalStore::decode(saved, actual) ||
      !SignalStore::encode(saved, again) || saved != again ||
      !SignalStore::encode(actual, again) || saved != again ||
      !SignalStore::read(doc, saved) || doc.overflowed()) return 1;
  std::cout << expected << '\0' << actual << '\0' << saved;
  return !std::cout.good();
}
'''


def compile_codec(board, tmp):
    exe = Path(tmp) / 'signal_store'
    subprocess.run(['g++', '-std=c++11', '-I', ROOT / 'src/base', '-I', ROOT / 'src/configs',
                    '-I', ROOT / '.pio/libdeps/industrial_panel_eth01/ArduinoJson/src',
                    f'-DPROFILE="{PROFILES[board]}.h"', '-x', 'c++', '-', '-o', exe],
                   input=HOST, text=True, env=dict(os.environ, TMPDIR=tmp),
                   check=True, capture_output=True)
    return exe


def reject_constant(_):
    raise ValueError


def unique_keys(items):
    obj = dict(items)
    if len(obj) != len(items):
        raise ValueError
    # Во вложенном JSON запись escape-последовательностей может измениться.
    param = obj.get('param')
    if isinstance(param, str) and param.lstrip().startswith('{'):
        obj['param'] = (parse(param.encode('utf-8')),)
    return obj


def parse(raw):
    obj = json.loads(raw.decode('utf-8'), object_pairs_hook=unique_keys, parse_constant=reject_constant)
    if not isinstance(obj, (dict, list)):
        raise ValueError
    return obj


def run_codec(exe, raw, mode):
    if len(raw) > 65536:
        raise ValueError
    parse(raw)
    return subprocess.run([exe, mode], input=raw, capture_output=True, check=True,
                          cwd=exe.parent, timeout=15).stdout


def panel_owner(exe, archive):
    # Архив .bak не подтверждает владельца действующего сигнала.
    try:
        info = archive.getinfo('config/rewriter-0.json')
    except KeyError:
        return 0
    if info.file_size > 65536:
        raise ValueError
    return int(run_codec(exe, archive.read(info), 'owner'))


def convert(exe, raw, owner=0, ha=False):
    expected, actual, saved = run_codec(exe, raw, 'ha' if ha else str(owner)).split(b'\0')
    if len(saved) > 65536 or parse(expected) != parse(actual):
        raise ValueError
    parse(saved)
    return saved


def convert_file(exe, name, raw, owner):
    if not name.endswith('.jsonl'):
        return convert(exe, raw, owner, name in ('config/ha_discovery.json', 'config/ha_discovery.json.bak'))
    if name == 'config/wifi.jsonl':
        return raw
    if not name.startswith('config/one-wire-'):
        raise ValueError('Unknown JSONL layout')
    rows = []
    for line in raw.splitlines(keepends=True):
        data = line.rstrip(b'\r\n')
        record = parse(data)
        rom = record.get('addr') if isinstance(record, dict) else None
        if not isinstance(rom, list) or len(rom) != 8 or not all(type(b) is int and 0 <= b <= 255 for b in rom):
            raise ValueError('Invalid OneWire ROM')
        result = convert(exe, data, owner)
        if parse(result)['addr'] != rom:
            raise ValueError('Changed OneWire ROM')
        rows.append(result + line[len(data):])
    return b''.join(rows)


def rewrite(source, target, exe):
    names = set()
    count = changed = size = 0
    with ZipFile(source) as old, ZipFile(target, 'w') as new:
        owner = panel_owner(exe, old)
        new.comment = old.comment
        for info in old.infolist():
            name = info.filename
            size += info.file_size
            if (name in names or name != info.orig_filename or '\\' in name or ':' in name
                    or any(part in ('', '.', '..') for part in name.removesuffix('/').split('/'))
                    or stat.S_IFMT(info.external_attr >> 16) not in (0, stat.S_IFREG, stat.S_IFDIR)
                    or size > 32 * 1024 * 1024):
                raise ValueError
            names.add(name)
            raw = old.read(info)
            if ((name.startswith('config/') and name.endswith(('.json', '.json.bak', '.jsonl'))) or
                    (name.startswith('screen/') and name.endswith(('.json', '.json.bak')))):
                if name.startswith('screen/') and name.count('/') != 1:
                    raise ValueError('Unknown screen layout')
                saved = convert_file(exe, name, raw, owner)
                count += 1
                changed += saved != raw
                raw = saved
            new.writestr(copy(info), raw)
    with ZipFile(target) as check:
        if not count or check.testzip() is not None:
            raise ValueError
    return count, changed


def migrate(source, destination, board):
    if os.path.lexists(destination):
        raise FileExistsError
    with TemporaryDirectory() as tmp, TemporaryDirectory(dir=destination.parent) as out:
        if any(stat.S_IMODE(Path(d).stat().st_mode) != 0o700 for d in (tmp, out)):
            raise PermissionError
        exe = compile_codec(board, tmp)
        archive = Path(out) / 'converted.zip'
        with archive.open('x+b') as f:
            os.fchmod(f.fileno(), 0o600)
            if stat.S_IMODE(os.fstat(f.fileno()).st_mode) != 0o600:
                raise PermissionError
            counts = rewrite(source, f, exe)
        # Публикуем готовый файл без замены существующего пути.
        os.link(archive, destination)
        return counts


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--board', required=True, choices=PROFILES)
    parser.add_argument('source', type=Path)
    parser.add_argument('destination', type=Path)
    args = parser.parse_args()
    try:
        count, changed = migrate(args.source, args.destination, args.board)
    except FileExistsError:
        print('Выходной путь занят. Укажите новый путь.', file=sys.stderr)
        return 1
    except PermissionError:
        print('Проверьте доступ и поддержку прав 0700 и 0600 на диске.', file=sys.stderr)
        return 1
    except (OSError, BadZipFile, ValueError, RuntimeError, subprocess.SubprocessError,
            EOFError, zlib.error):
        print('Перенос прерван. Проверьте ZIP, конфигурацию, g++ и ArduinoJson.', file=sys.stderr)
        return 1
    print(f'Проверено файлов конфигурации {count}. Изменено {changed}.')
    return 0


if __name__ == '__main__':
    raise SystemExit(main())
