"""Offline backup tests. No connection to a controller."""
import gzip
import json
from pathlib import Path
import tempfile
import unittest
from unittest.mock import patch
import zipfile
from backup_board_ui import backup


class BackupTest(unittest.TestCase):
    def setUp(self):
        folder = tempfile.TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        self.folder = Path(folder.name)
        self.files = {'/config/test.json': b'{}', '/config/test.json.bak': b'{"a":1}'}
        for name in ('main.js', 'index.html', 'style.css'):
            self.files['/' + name + '.gz'] = gzip.compress(b'web')
        self.chip = 42
        self.requests = []

    def run_backup(self):
        def request(method, path, headers):
            self.assertEqual(method, 'GET')
            self.requests.append(path)
            if path == '/info':
                data = json.dumps(dict(config_name='test', chip_id=self.chip,
                                       version='1', fs_name='LittleFS')).encode()
            elif path.startswith('/list?dir='):
                folder = path.split('=')[1]
                data = json.dumps([dict(type='file', name=Path(p).name, size=str(len(v)) + 'B')
                                   for p, v in self.files.items() if str(Path(p).parent) == folder]).encode()
            else:
                data = self.files[path]
            reply.read.return_value = data

        with patch('backup_board_ui.http.client.HTTPConnection') as conn:
            reply = conn.return_value.getresponse.return_value
            reply.status = 200
            reply.getheader.return_value = None
            conn.return_value.request.side_effect = request
            return backup('127.0.0.1', 'test', '42', '1', self.folder)

    def test_verified(self):
        path = self.run_backup()
        self.assertEqual(path.stat().st_mode & 0o777, 0o600)
        with zipfile.ZipFile(path) as archive:
            self.assertEqual({'/' + k: archive.read(k) for k in archive.namelist()}, self.files)

    def test_wrong_chip(self):
        self.chip = 43
        with self.assertRaises(ValueError):
            self.run_backup()
        self.assertEqual(self.requests, ['/info'])

    def test_corrupt(self):
        self.files['/main.js.gz'] = b'bad'
        with self.assertRaises(gzip.BadGzipFile):
            self.run_backup()
        self.assertFalse(list(self.folder.iterdir()))


if __name__ == '__main__':
    unittest.main()
