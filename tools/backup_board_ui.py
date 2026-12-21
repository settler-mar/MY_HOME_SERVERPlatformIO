"""Save configuration and compressed UI files before testing an ESP32. GET only."""
import gzip
import http.client
import ipaddress
import json
import os
from pathlib import Path
import re
import sys
import tempfile
import zipfile


def backup(host, profile, chip, version, folder):
    host = str(ipaddress.IPv4Address(host))

    def read(path):
        connection = http.client.HTTPConnection(host, timeout=10)
        try:
            connection.request('GET', path, headers={'Accept-Encoding': 'identity'})
            reply = connection.getresponse()
            if reply.status != 200 or reply.getheader('Content-Encoding'):
                raise ValueError('Unexpected HTTP response ' + str(reply.status))
            data = reply.read(1048577)
            if not data or len(data) > 1048576:
                raise ValueError('Invalid file size')
            return data
        finally:
            connection.close()

    def identify():
        info = json.loads(read('/info'))
        if (info['config_name'], str(info['chip_id']), info['version'], info['fs_name']) != (
                profile, chip, version, 'LittleFS'):
            raise ValueError('Wrong device, version or filesystem')

    def catalog():
        files = {}
        for directory in ('/config', '/'):
            for entry in json.loads(read('/list?dir=' + directory)):
                name = entry['name']
                if directory == '/' and not name.endswith(('.js.gz', '.css.gz', '.html.gz')):
                    continue
                if entry['type'] != 'file' or not re.fullmatch(r'[A-Za-z0-9_][A-Za-z0-9_.-]*', name):
                    raise ValueError('Unsupported directory entry')
                path = directory.rstrip('/') + '/' + name
                if path in files:
                    raise ValueError('Duplicate entry')
                files[path] = entry['size']
        if not any(p.startswith('/config/') for p in files) or not {
                '/index.html.gz', '/main.js.gz', '/style.css.gz'}.issubset(files):
            raise ValueError('Incomplete file list')
        return files

    identify()
    sizes = catalog()
    contents = {}
    for path, size in sizes.items():
        data = read(path)
        if size.endswith('KB'):
            if abs(float(size[:-2]) * 1024 - len(data)) > 6:
                raise ValueError('File size mismatch')
        elif size != str(len(data)) + 'B':
            raise ValueError('File size mismatch')
        if path.endswith('.gz'):
            if not gzip.decompress(data):
                raise ValueError('Empty UI file')
        if path.startswith('/config/') and data != read(path):
            raise ValueError('Configuration changed during backup')
        contents[path[1:]] = data
    if catalog() != sizes:
        raise ValueError('File list changed')
    identify()
    folder.mkdir(exist_ok=True, mode=0o700)
    with tempfile.NamedTemporaryFile(dir=folder, prefix='board-', suffix='.partial', delete=False) as temp:
        with zipfile.ZipFile(temp, 'w') as archive:
            for name, data in contents.items():
                archive.writestr(name, data)
        temp.flush()
        os.fsync(temp.fileno())
    path = Path(temp.name)
    with zipfile.ZipFile(path) as archive:
        if archive.testzip() or any(archive.read(k) != v for k, v in contents.items()):
            raise ValueError('Archive verification failed')
    final = path.with_suffix('.zip')
    os.link(path, final)
    path.unlink()
    print('Verified', len(contents), 'files:', final)
    return final


if __name__ == '__main__':
    if len(sys.argv) != 5:
        sys.exit('Usage: backup_board_ui.py IPv4 profile chip_id version')
    backup(*sys.argv[1:], Path.home() / '.my-home-backups')
