"""Проверка переноса на искусственных данных и доступных локальных снимках."""
import json
from pathlib import Path
from shutil import copyfile
import stat
import subprocess
from tempfile import TemporaryDirectory
import unittest
from unittest.mock import patch
from zipfile import ZipFile, ZipInfo

from migrate_signal_addresses import compile_codec, convert, migrate, rewrite


class MigrationTest(unittest.TestCase):
    def setUp(self):
        folder = TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        self.tmp = Path(folder.name)
        self.source = self.tmp / 'archive.zip'
        self.destination = self.tmp / 'result.zip'

    def test_profiles(self):
        old = 'lpanel.pressure'
        target = 'lrewriter-0-3:id=0'
        for board in ('25', '49'):
            exe = compile_codec(board, self.tmp)
            raw = json.dumps({'addr': old, 'mqtt_pass': old, 'name': old,
                              'addr_out': 'mA/☂', 'param': '{"addr":"lgpio.0"}'}).encode()
            saved = convert(exe, raw, 3)
            obj = json.loads(saved)
            self.assertEqual(obj['mqtt_pass'], old)
            self.assertEqual(obj['name'], old)
            self.assertEqual(obj['addr_out'][0], -702)
            self.assertEqual(json.loads(obj['param'])['addr'][0], -701)
            self.assertEqual(saved, convert(exe, saved))
            nested = json.dumps({'param': json.dumps({'addr': 'mA/☂'})}).encode()
            self.assertIn(b'[-702,', convert(exe, nested))
            self.assertEqual(saved == convert(exe, raw.replace(old.encode(), target.encode(), 1)),
                             board == '25')

    def test_owners(self):
        exe = compile_codec('25', self.tmp)
        rows = [{'type': 3, 'addr': 'lads1115-48.3', 'param': {'addr_out': 'lpanel.pressure'}},
                {'type': 14, 'addr': 'lpanel.geiger.rate_sample',
                 'param': {'addr_out': 'lpanel.geiger.radiation'}},
                {'type': 3, 'addr': 'lads1115-48.2', 'param': {'addr_out': 'lpanel.pressure_ch2'}}]
        consumer = br'{"addr":"lpa\u006eel.pressure","name":"lpanel.pressure","other":42}'
        for active in (None, rows[::-1], rows[:2], rows):
            with ZipFile(self.source, 'w') as z:
                z.writestr('config/main.json', consumer)
                z.writestr('config/rewriter-0.json.bak', json.dumps(rows[:2]))
                if active:
                    z.writestr('config/rewriter-0.json', json.dumps(active).replace('lpanel.', r'lpa\u006eel.'))
            if active is None or active == rows[::-1]:
                with self.assertRaises(subprocess.CalledProcessError):
                    rewrite(self.source, self.destination, exe)
                continue
            self.assertEqual(rewrite(self.source, self.destination, exe), (3, 3))
            with ZipFile(self.destination) as z:
                self.assertEqual(json.loads(z.read('config/main.json')),
                                 {'addr': [-701, 2415919953], 'name': 'lpanel.pressure', 'other': 42})
            self.assertEqual(rewrite(self.destination, self.tmp / 'again.zip', exe), (3, 0))
        with self.assertRaises(subprocess.CalledProcessError):
            convert(exe, br'{"addr":"lpa\u006eel.pressure_ch2"}', 2)
        with self.assertRaises(subprocess.CalledProcessError):
            convert(exe, json.dumps(rows[::-1]).replace('lpanel.', r'lpa\u006eel.').encode(), 3)

    def test_ha_publications(self):
        old = {'enabled': True, 'prefix': 'homeassistant', 'publications': [
            {'target': 'path', 'code': 'counter-39.rate', 'mqtt': 'lpanel.pressure', 'group': 'separate'},
            {'target': 'device_paths', 'code': 'counter-39', 'paths': [{'path': 'rate', 'component': 'sensor'}]},
            {'target': 'path', 'code': 'external/object', 'mqtt': 'lgpio.00', 'object_id': 'keep'}]}
        raw = json.dumps(old).encode()
        for board in ('25', '49'):
            exe = compile_codec(board, self.tmp)
            with ZipFile(self.source, 'w') as archive:
                archive.writestr('config/ha_discovery.json', raw)
                archive.writestr('config/ha_discovery.json.bak', raw)
            self.assertEqual(rewrite(self.source, self.destination, exe), (2, 2))
            with ZipFile(self.destination) as archive:
                saved = json.loads(archive.read('config/ha_discovery.json'))
                self.assertIsInstance(saved['publications'][0]['code'], int)
                self.assertEqual(saved['publications'][1]['paths'][0]['path'], [saved['publications'][0]['code']])
                self.assertEqual(saved['publications'][0]['mqtt'], 'lpanel.pressure')
                self.assertEqual(saved['publications'][2], old['publications'][2])
                self.assertEqual(saved['publications'][0]['group'], 'separate')
            self.assertEqual(rewrite(self.destination, self.tmp / 'again.zip', exe), (2, 0))

    def test_screen(self):
        exe = compile_codec('49', self.tmp)
        screen = {'menu': [{'addr': 'lgpio.0', 'addres': 'lgpio.1', 'screen': 'index'},
                           {'command_addr': 'lgpio.2', 'title': 'lgpio.2'}]}
        raw = json.dumps(screen).encode()
        with ZipFile(self.source, 'w') as archive:
            archive.writestr('config/main.json', b'{}')
            archive.writestr('screen/index.json', raw)
            archive.writestr('screen/index.json.bak', raw)
            archive.writestr('screen/icon.bin', b'\x01\x02')
        self.assertEqual(rewrite(self.source, self.destination, exe), (3, 2))
        with ZipFile(self.destination) as archive:
            saved = json.loads(archive.read('screen/index.json'))
            self.assertEqual(saved['menu'][0]['screen'], 'index')
            self.assertEqual(saved['menu'][1]['title'], 'lgpio.2')
            for index, key in ((0, 'addr'), (0, 'addres'), (1, 'command_addr')):
                self.assertEqual(saved['menu'][index][key][0], -701)
            self.assertEqual(archive.read('screen/icon.bin'), b'\x01\x02')
            self.assertEqual(archive.read('screen/index.json'), archive.read('screen/index.json.bak'))
        self.assertEqual(rewrite(self.destination, self.tmp / 'again.zip', exe), (3, 0))
        with ZipFile(self.source, 'a') as archive:
            archive.writestr('screen/sub/index.json', raw)
        with self.assertRaises(ValueError):
            rewrite(self.source, self.tmp / 'nested.zip', exe)

    def test_onewire(self):
        exe = compile_codec('49', self.tmp)
        path = 'config/one-wire-4.jsonl'
        raw = b'{"addr":[40,1,2,3,4,5,6,7],"mqtt":"mprobe"}\r\n'
        with ZipFile(self.source, 'w') as archive:
            archive.writestr(path, raw)
        self.assertEqual(rewrite(self.source, self.destination, exe), (1, 1))
        with ZipFile(self.destination) as archive:
            stored = archive.read(path)
            self.assertTrue(stored.endswith(b'\r\n'))
            self.assertEqual(json.loads(stored)['addr'], json.loads(raw)['addr'])
            self.assertEqual(json.loads(stored)['mqtt'][0], -702)
        self.assertEqual(rewrite(self.destination, self.tmp / 'second.zip', exe), (1, 0))

    def test_rejection(self):
        exe = compile_codec('25', self.tmp)
        for bad in (b'{"addr":[-701,0]}', b'{"addr":"a","addr":"b"}', b'{"addr":', b'{}{}',
                    b'{"other":NaN}', json.dumps({'param': '{"addr":}'}).encode()):
            with ZipFile(self.source, 'w') as z:
                z.writestr('config/main.json', bad)
            with self.assertRaises((ValueError, subprocess.CalledProcessError)):
                rewrite(self.source, self.destination, exe)
        link = ZipInfo('config/link.json')
        link.external_attr = (stat.S_IFLNK | 0o777) << 16
        for name in ('../x', 'config/../x', '/x', 'C:\\x', link):
            with ZipFile(self.source, 'w') as z:
                z.writestr(name, b'{}')
                z.writestr('config/main.json', b'{}')
            with self.assertRaises(ValueError):
                rewrite(self.source, self.destination, exe)
        with ZipFile(self.source, 'w') as z:
            z.writestr('config/main.json', b'{}')
            z.writestr('config/last.json.bak', b'{"addr":')
        self.destination.unlink()
        with self.assertRaises(ValueError):
            migrate(self.source, self.destination, '25')
        self.assertFalse(self.destination.exists())

    def test_insecure_directory(self):
        with patch('migrate_signal_addresses.stat.S_IMODE', return_value=0o777):
            with self.assertRaises(PermissionError):
                migrate(self.source, self.destination, '25')
        self.assertFalse(self.destination.exists())

    def test_no_overwrite(self):
        self.source.write_bytes(b'existing')
        for dest in (self.source, self.destination):
            if dest != self.source:
                dest.symlink_to('missing')
            with self.assertRaises(FileExistsError):
                migrate(self.source, dest, '49')
        self.assertEqual(self.source.read_bytes(), b'existing')
        self.assertTrue(self.destination.is_symlink())

    def snapshot(self, board, folder):
        path = Path.home() / 'MY_HOME-private/3101' / folder / 'reference' / f'{board}.zip'
        if not path.is_file():
            self.skipTest('Нет локального снимка')
        copyfile(path, self.source)
        again = self.tmp / 'again.zip'
        count, changed = migrate(self.source, self.destination, board)
        self.assertGreater(changed, 0)
        self.assertEqual(stat.S_IMODE(self.destination.stat().st_mode), 0o600)
        self.assertEqual(migrate(self.destination, again, board), (count, 0))
        self.assertTrue(self.source.read_bytes() == path.read_bytes())
        with ZipFile(self.source) as old, ZipFile(self.destination) as new, ZipFile(again) as repeat:
            self.assertTrue(old.namelist() == new.namelist() == repeat.namelist())
            for name in old.namelist():
                self.assertTrue(new.read(name) == repeat.read(name))
                if not (name.startswith('config/') and name.endswith(('.json', '.json.bak'))):
                    self.assertTrue(old.read(name) == new.read(name))

    def test_panel(self):
        self.snapshot('25', 'T1-28')

    def test_master(self):
        self.snapshot('49', 'T1-27')

    def test_panel_35(self):
        self.snapshot('25', 'T1-35')

    def test_master_35(self):
        self.snapshot('49', 'T1-35')


if __name__ == '__main__':
    unittest.main()
