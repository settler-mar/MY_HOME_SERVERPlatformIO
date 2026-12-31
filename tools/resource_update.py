#!/usr/bin/env python3
"""Verify a resource bundle, plan changes, or apply an authorized update."""
import argparse
import hashlib
import ipaddress
import json
import re
import secrets
import sys
from pathlib import Path, PurePosixPath
from urllib.parse import urlencode
from urllib.request import HTTPRedirectHandler, ProxyHandler, Request, build_opener
from resource_catalog import build_catalog
from resource_build import ResourceError, resource_category


def digest(data):
    return hashlib.sha256(data).hexdigest()


def validate_bundle(root, manifest):
    if type(manifest['schema_version']) is not int or manifest['schema_version'] != 1:
        raise ValueError('Unsupported manifest schema')
    if not re.fullmatch(r'[A-Za-z0-9_.-]+', manifest['profile']):
        raise ValueError('Invalid profile')
    if not re.fullmatch(r'\d+\.\d+\.\d+(?:-\d+)?', manifest['firmware_compatibility']['version']):
        raise ValueError('Invalid firmware version')
    files = manifest['files']
    if not isinstance(files, list) or not files:
        raise ValueError('Empty resource bundle')
    payloads = {}
    for entry in files:
        if set(entry) != {'path', 'size', 'sha256', 'category'}:
            raise ValueError('Invalid manifest file fields')
        path = entry['path']
        parts = PurePosixPath(path).parts
        if (not path.startswith('/') or len(path) > 127 or path.startswith('//') or '\\' in path
                or str(PurePosixPath(path)) != path or '..' in path or len(parts) < 2
                or any(not re.fullmatch(r'[A-Za-z0-9_.-]+', p) or p.startswith('.') for p in parts[1:])):
            raise ValueError(f'Invalid resource path: {path!r}')
        if path in payloads or parts[1] in ('config', 'screen', 'logs', 'backups'):
            raise ValueError(f'Duplicate or protected resource: {path}')
        try:
            expected_category = resource_category(path)
        except ResourceError as error:
            raise ValueError(str(error)) from error
        if entry['category'] != expected_category:
            raise ValueError(f'Invalid category: {path}')
        if type(entry['size']) is not int or not 0 < entry['size'] <= 99999999 or not re.fullmatch(r'[a-f0-9]{64}', entry['sha256']):
            raise ValueError(f'Invalid size or SHA-256: {path}')
        source = root / 'files' / path[1:]
        if any(p.is_symlink() for p in [source, *source.parents] if p != root and p.is_relative_to(root)) or not source.resolve().is_relative_to((root / 'files').resolve()):
            raise ValueError(f'Resource escapes bundle: {path}')
        data = source.read_bytes()
        if len(data) != entry['size'] or digest(data) != entry['sha256']:
            raise ValueError(f'Bundle verification failed: {path}')
        payloads[path] = data
    if list(payloads) != sorted(payloads):
        raise ValueError('Resource paths must be sorted')
    canonical = json.dumps(files, sort_keys=True,
                           separators=(',', ':'), ensure_ascii=True).encode('ascii')
    if digest(canonical) != manifest['resource_version']:
        raise ValueError('Resource version does not match manifest')
    return manifest, payloads


class NoRedirect(HTTPRedirectHandler):
    def redirect_request(self, req, fp, code, msg, headers, newurl):
        return None


class Device:
    def __init__(self, host, timeout=30):
        self.base = 'http://' + str(ipaddress.IPv4Address(host))
        self.timeout = timeout
        self.opener = build_opener(ProxyHandler({}), NoRedirect())

    def request(self, path, data=None, headers=None):
        req = Request(self.base + path, data=data, headers=headers or {})
        with self.opener.open(req, timeout=self.timeout) as response:
            return json.load(response)

    def info(self):
        return self.request('/resource/info')

    def forms_verified(self, manifest):
        query = dict(schema_version=1, profile=manifest['profile'],
                     firmware_version=manifest['firmware_compatibility']['version'])
        return self.request('/resource/forms-verified?' + urlencode(query), b'')

    def file(self, manifest, entry, payload=None):
        query = dict(schema_version=1, profile=manifest['profile'],
                     firmware_version=manifest['firmware_compatibility']['version'], **entry)
        endpoint = '/resource/file?' + urlencode(query)
        if payload is None:
            return self.request(endpoint)
        boundary = 'resource-' + secrets.token_hex(16)
        body = (f'--{boundary}\r\nContent-Disposition: form-data; name="file"; '
                f'filename="resource.bin"\r\nContent-Type: application/octet-stream\r\n\r\n').encode()
        body += payload + f'\r\n--{boundary}--\r\n'.encode()
        return self.request(endpoint, body, {'Content-Type': f'multipart/form-data; boundary={boundary}'})


def check_identity(device, manifest, chip):
    info = device.info()
    if (info.get('schema_version') != 1 or info.get('profile') != manifest['profile']
            or info.get('firmware_version') != manifest['firmware_compatibility']['version']
            or str(info.get('chip_id')) != chip):
        raise ValueError('Device identity, firmware or resource protocol mismatch')
    return info


def update_order(entry):
    path = entry['path']
    if entry['category'] == 'template':
        return (0, path)
    if path in ('/index.html.gz', '/index.html'):
        return (3, path)
    if path in ('/main.js.gz', '/main.js'):
        return (2, path)
    return (1, path)


def run(device, manifest, payloads, chip, apply=False):
    check_identity(device, manifest, chip)
    files = sorted(manifest['files'], key=update_order)
    result = []
    for entry in files:
        status = device.file(manifest, entry)
        if type(status.get('changed')) is not bool or type(status.get('can_fit')) is not bool:
            raise ValueError('Invalid resource status response')
        result.append(dict(path=entry['path'], **status))
    if not apply:
        return result
    if any(s['changed'] and not s['can_fit'] for s in result):
        raise ValueError('Insufficient free space in dry-run')
    for entry in files:
        check_identity(device, manifest, chip)
        status = device.file(manifest, entry)
        if status['changed']:
            if not status['can_fit']:
                raise ValueError(f"Insufficient space: {entry['path']}")
            reply = device.file(manifest, entry, payloads[entry['path']])
            if reply.get('applied') is not True and reply.get('changed') is not False:
                raise ValueError(f"Write not confirmed: {entry['path']}")
            if device.file(manifest, entry).get('changed') is not False:
                raise ValueError(f"Readback verification failed: {entry['path']}")
    for entry in files:
        if device.file(manifest, entry).get('changed') is not False:
            raise ValueError(f"Final verification failed: {entry['path']}")
    info = check_identity(device, manifest, chip)
    return {'verified': True, 'resource_version': manifest['resource_version'],
            'templates_pending': info['templates_pending'],
            'templates_booted': info.get('templates_booted', False), 'files': len(files)}


def acknowledge_forms(device, manifest, chip):
    info = check_identity(device, manifest, chip)
    if not info.get('templates_pending'):
        return {'templates_pending': False, 'templates_booted': False}
    if info.get('templates_booted') is not True:
        raise ValueError('Normal startup after template update is not confirmed')
    for entry in manifest['files']:
        if device.file(manifest, entry).get('changed') is not False:
            raise ValueError('Bundle does not match device')
    check_identity(device, manifest, chip)
    reply = device.forms_verified(manifest)
    if reply.get('templates_pending') is not False:
        raise ValueError('Form acknowledgment failed')
    return reply


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('environment', help='PlatformIO environment')
    parser.add_argument('--host', help='Device IPv4 address; without host only verify local bundle')
    parser.add_argument('--chip', help='Expected chip_id from device inventory')
    mode = parser.add_mutually_exclusive_group()
    mode.add_argument('--apply', action='store_true', help='Write changed files; default is read-only')
    mode.add_argument('--forms-verified', action='store_true', help='Acknowledge only after operator verifies generated forms')
    args = parser.parse_args()
    if (args.host and not args.chip) or ((args.apply or args.forms_verified) and not args.host):
        parser.error('--host requires --chip; write modes require --host')
    try:
        response = build_catalog(args.environment)
        manifest, payloads = validate_bundle(Path(response['bundle_path']), response['catalog'])
        if args.host:
            device = Device(args.host)
            if args.forms_verified:
                result = acknowledge_forms(device, manifest, args.chip)
            else:
                result = run(device, manifest, payloads, args.chip, args.apply)
        else:
            result = {'verified': True, 'profile': manifest['profile'], 'files': len(payloads),
                      'bytes': sum(map(len, payloads.values())), 'resource_version': manifest['resource_version']}
        print(json.dumps(result, ensure_ascii=False, indent=2))
    except (OSError, ValueError, KeyError, TypeError) as exc:
        print(f'Resource update stopped: {exc}', file=sys.stderr)
        return 1
    return 0


if __name__ == '__main__':
    sys.exit(main())
