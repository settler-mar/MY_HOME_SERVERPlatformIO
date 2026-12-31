#!/usr/bin/env python3
"""Verify the catalogue transport without starting PlatformIO or using a device."""
import json
from pathlib import Path
import subprocess
import tempfile
import unittest
from unittest.mock import patch

from resource_catalog import PREFIX, build_catalog
from resource_update import validate_bundle, digest


class CatalogueTransportTest(unittest.TestCase):
    def setUp(self):
        self.temp = tempfile.TemporaryDirectory()
        self.addCleanup(self.temp.cleanup)
        self.root = Path(self.temp.name)
        self.bundle = self.root / 'build' / 'clock' / 'resources'
        (self.bundle / 'files').mkdir(parents=True)
        body = b'ui'
        (self.bundle / 'files' / 'main.js.gz').write_bytes(body)
        entries = [{'path': '/main.js.gz', 'category': 'static', 'size': len(body), 'sha256': digest(body)}]
        canonical = json.dumps(entries, sort_keys=True, ensure_ascii=True, separators=(',', ':')).encode('ascii')
        catalog = {'schema_version': 1, 'profile': 'clock', 'firmware_compatibility': {'version': '3.10.3-2'},
                   'resource_version': digest(canonical), 'files': entries}
        self.response = {'catalog_version': 2, 'bundle_path': str(self.bundle), 'catalog': catalog,
                         'default_configs': {'available': False, 'files': [], 'reason': 'firmware_initialization'}}

    def result(self, responses=1, exit_code=0):
        line = (PREFIX + json.dumps(self.response) + '\n').encode()
        return subprocess.CompletedProcess([], exit_code, b'PIO output\n' + line * responses)

    def test_response_without_manifest(self):
        with patch('resource_catalog.subprocess.run', return_value=self.result()) as proc:
            response = build_catalog('clock', self.root)
        self.assertEqual(proc.call_args.args[0], ['pio', 'run', '-e', 'clock', '-t', 'resources'])
        self.assertFalse((self.bundle / 'manifest.json').exists())
        self.assertEqual(validate_bundle(self.bundle, response['catalog'])[1], {'/main.js.gz': b'ui'})
        (self.bundle / 'files' / 'main.js.gz').write_bytes(b'no')
        with self.assertRaises(ValueError):
            validate_bundle(self.bundle, response['catalog'])

    def test_missing_duplicate_failed(self):
        for count, code in ((0, 0), (2, 0), (1, 1)):
            with self.subTest(count=count, code=code), patch('resource_catalog.subprocess.run', return_value=self.result(count, code)):
                with self.assertRaises(ValueError):
                    build_catalog('clock', self.root)

    def test_mismatch_and_outside_path(self):
        self.response['catalog']['profile'] = 'other'
        with patch('resource_catalog.subprocess.run', return_value=self.result()), self.assertRaises(ValueError):
            build_catalog('clock', self.root)
        self.response['catalog']['profile'] = 'clock'
        for path in ('/tmp', 'build/clock/resources'):
            self.response['bundle_path'] = path
            with patch('resource_catalog.subprocess.run', return_value=self.result()), self.assertRaises(ValueError):
                build_catalog('clock', self.root)


if __name__ == '__main__':
    unittest.main()
