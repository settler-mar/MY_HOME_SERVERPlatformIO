#!/usr/bin/env python3
"""Offline contract tests. No network access."""
import json
import tempfile
import unittest
from pathlib import Path
from resource_update import digest, validate_bundle, run, acknowledge_forms


class Device:
    def __init__(self):
        self.identity = dict(schema_version=1, profile='clock', firmware_version='3.10.3-2', chip_id='42', templates_pending=False, templates_booted=False)
        self.files = {'/config/wifi.json': b'private', '/screen/custom.json': b'custom', '/unknown': b'other'}
        self.posts = []
        self.can_fit = True
        self.interrupt = False

    def info(self):
        return self.identity.copy()

    def forms_verified(self, manifest):
        self.identity.update(templates_pending=False, templates_booted=False)
        return {'templates_pending': False, 'templates_booted': False}

    def file(self, manifest, entry, payload=None):
        path = entry['path']
        changed = digest(self.files.get(path, b'')) != entry['sha256']
        if payload is None:
            return dict(changed=changed, can_fit=self.can_fit or not changed)
        self.posts.append(path)
        self.files[path] = payload
        if entry['category'] == 'template':
            self.identity['templates_pending'] = True
        if self.interrupt:
            self.interrupt = False
            raise OSError('Connection lost after commit')
        return dict(applied=True, changed=True)


class ContractTest(unittest.TestCase):
    def setUp(self):
        self.tmp = tempfile.TemporaryDirectory()
        self.addCleanup(self.tmp.cleanup)
        self.root = Path(self.tmp.name)
        self.payloads = {'/main.js.gz': b'main', '/index.html.gz': b'index',
                         '/pages_base/clock.json': b'{}', '/system.chunk.js.gz': b'chunk'}
        self.entries = []
        for path, data in sorted(self.payloads.items()):
            file = self.root / 'files' / path[1:]
            file.parent.mkdir(parents=True, exist_ok=True)
            file.write_bytes(data)
            self.entries.append(dict(path=path, size=len(data), sha256=digest(data),
                                     category='template' if '/pages_base/' in path else 'static'))
        self.manifest = dict(schema_version=1, profile='clock', firmware_compatibility={'version': '3.10.3-2'}, files=self.entries)
        self.update_digest()

    def update_digest(self):
        self.manifest['resource_version'] = digest(json.dumps(self.entries, sort_keys=True, separators=(',', ':'), ensure_ascii=True).encode('ascii'))

    def test_local(self):
        self.assertEqual(validate_bundle(self.root, self.manifest), (self.manifest, self.payloads))
        (self.root / 'files/main.js.gz').write_bytes(b'bad!')
        with self.assertRaises(ValueError):
            validate_bundle(self.root, self.manifest)

    def test_bad_version(self):
        self.manifest['resource_version'] = '0' * 64
        with self.assertRaises(ValueError):
            validate_bundle(self.root, self.manifest)

    def test_protected(self):
        for path in ('/config/x.json', '/screen/x.json', '/logs/x.json', '/backups/x.json', '/../config/x.json', '//main.js.gz', '/pages/generated.json', '/secret.json', '/Config/x.json'):
            with self.subTest(path=path):
                self.entries[0]['path'] = path
                self.update_digest()
                with self.assertRaises(ValueError):
                    validate_bundle(self.root, self.manifest)

    def test_wrong_category_and_unsorted_paths(self):
        self.entries[0]['category'] = 'template'
        self.update_digest()
        with self.assertRaises(ValueError):
            validate_bundle(self.root, self.manifest)
        self.entries[0]['category'] = 'static'
        self.entries.reverse()
        self.update_digest()
        with self.assertRaises(ValueError):
            validate_bundle(self.root, self.manifest)

    def test_mismatch(self):
        for key, value in [('profile', 'other'), ('firmware_version', '3.10.2'), ('chip_id', '99')]:
            device = Device()
            device.identity[key] = value
            with self.assertRaises(ValueError):
                run(device, self.manifest, self.payloads, '42', True)
            self.assertEqual(device.posts, [])

    def test_dry_run_and_space(self):
        device = Device()
        device.can_fit = False
        self.assertTrue(all(not entry['can_fit'] for entry in run(device, self.manifest, self.payloads, '42')))
        with self.assertRaises(ValueError):
            run(device, self.manifest, self.payloads, '42', True)
        self.assertEqual(device.posts, [])

    def test_forms_ack(self):
        device = Device()
        run(device, self.manifest, self.payloads, '42', True)
        with self.assertRaises(ValueError):
            acknowledge_forms(device, self.manifest, '42')
        device.identity['templates_booted'] = True
        device.files['/main.js.gz'] = b'changed'
        with self.assertRaises(ValueError):
            acknowledge_forms(device, self.manifest, '42')
        device.files['/main.js.gz'] = self.payloads['/main.js.gz']
        self.assertFalse(acknowledge_forms(device, self.manifest, '42')['templates_pending'])

    def test_resume_and_order(self):
        device = Device()
        original = device.files.copy()
        device.interrupt = True
        with self.assertRaises(OSError):
            run(device, self.manifest, self.payloads, '42', True)
        self.assertEqual(device.posts, ['/pages_base/clock.json'])
        result = run(device, self.manifest, self.payloads, '42', True)
        self.assertTrue(result['verified'])
        self.assertTrue(result['templates_pending'])
        self.assertEqual(device.posts, ['/pages_base/clock.json', '/system.chunk.js.gz', '/main.js.gz', '/index.html.gz'])
        self.assertTrue(all(device.files[path] == data for path, data in original.items()))
        self.assertEqual(run(device, self.manifest, self.payloads, '42', True), result)
        self.assertEqual(len(device.posts), len(self.entries))


if __name__ == '__main__':
    unittest.main()
