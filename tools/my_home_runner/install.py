#!/usr/bin/env python3
"""Owner-only installer for the separate permanent read-only service."""
import argparse
import hashlib
import os
from pathlib import Path
import stat
import runner

SOURCE = Path(__file__).resolve().parent
RUNNER_SHA = '4c0277a93a7644c53eba9cb55c49df94a19c85bf770440d4929386ed077afa98'
SERVICE = Path.home() / '.config/systemd/user/my-home-runner-readonly.service'
UNIT = """[Unit]
Description=MY_HOME offline evidence runner
StartLimitIntervalSec=60
StartLimitBurst=3

[Service]
Type=simple
ExecStart=/usr/bin/python3 -I -B %h/.local/share/my-home-runner-readonly/runner.py serve
WorkingDirectory=%h/.local/share/my-home-runner-readonly
UMask=0077
NoNewPrivileges=yes
RestrictAddressFamilies=AF_UNIX
Restart=on-failure
RestartSec=3
KillMode=control-group
TimeoutStopSec=30

[Install]
WantedBy=default.target
"""


def ensure_dir(path, private=False):
    path = Path(path)
    runner.require(path.is_absolute() and '..' not in path.parts, 'directory_path')
    fd = os.open('/', os.O_RDONLY | os.O_DIRECTORY)
    try:
        for part in path.parts[1:]:
            try:
                child = os.open(part, os.O_RDONLY | os.O_DIRECTORY | os.O_NOFOLLOW, dir_fd=fd)
            except FileNotFoundError:
                os.mkdir(part, 0o700, dir_fd=fd)
                child = os.open(part, os.O_RDONLY | os.O_DIRECTORY | os.O_NOFOLLOW, dir_fd=fd)
            os.close(fd)
            fd = child
        info = os.fstat(fd)
        runner.require(info.st_uid == os.getuid() and
                       (not private or stat.S_IMODE(info.st_mode) == 0o700), 'directory_owner_mode')
    finally:
        os.close(fd)


def source_bytes(name, expected):
    path = SOURCE / name
    runner.require(path.resolve() == path and path.is_file(), 'source_path')
    raw = path.read_bytes()
    runner.require(hashlib.sha256(raw).hexdigest() == expected, 'source_digest')
    return raw


def write_new(path, raw):
    fd = os.open(path, os.O_CREAT | os.O_EXCL | os.O_WRONLY | os.O_NOFOLLOW, 0o600)
    with os.fdopen(fd, 'wb') as stream:
        stream.write(raw)
        stream.flush()
        os.fsync(stream.fileno())


def verify_file(path, expected):
    fd = os.open(path.parent, os.O_RDONLY | os.O_DIRECTORY | os.O_NOFOLLOW)
    try:
        runner.require(runner.read_regular(fd, path.name, 1024 * 1024) == expected,
                       'existing_file_differs')
    finally:
        os.close(fd)


def install(home=runner.HOME, queue=runner.QUEUE, service=SERVICE):
    home, queue, service = map(Path, (home, queue, service))
    files = {home / 'runner.py': source_bytes('runner.py', RUNNER_SHA),
             home / 'artifact_adapter.py': source_bytes('artifact_adapter.py', runner.ADAPTER_SHA),
             home / 'policy.json': runner.canonical(runner.policy(queue)) + b'\n',
             service: UNIT.encode()}
    # A previously used or partial installation is not overwritten or repaired implicitly.
    existing = [os.path.lexists(path) for path in (home, queue, service)]
    if any(existing):
        runner.require(all(existing), 'partial_installation_requires_owner_review')
        for path in (home, queue, queue / 'requests', queue / 'results'):
            fd = runner.private_dir(path)
            os.close(fd)
        for path, data in files.items():
            verify_file(path, data)
        runner.require((home / 'ledger.sqlite3').is_file() and
                       not (home / 'ledger.sqlite3').is_symlink(), 'ledger_missing')
        return 'EXISTING_READONLY_VERIFIED'
    # Validate parent chains and create strictly private native directories.
    ensure_dir(home, private=True)
    ensure_dir(queue, private=True)
    ensure_dir(queue / 'requests', private=True)
    ensure_dir(queue / 'results', private=True)
    ensure_dir(service.parent)
    for path, data in files.items():
        write_new(path, data)
    runner.init_ledger(home / 'ledger.sqlite3')
    for path, data in files.items():
        verify_file(path, data)
    return 'INSTALLED_READONLY_NO_NETWORK_NO_OTA'


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument('--project', type=Path, required=True)
    args = parser.parse_args()
    os.umask(0o077)
    if args.project.resolve(strict=True) != runner.PROJECT:
        parser.error('fixed MY_HOME project required')
    try:
        print(install())
    except (OSError, ValueError) as error:
        raise SystemExit('HOLD_INSTALL_REVIEW: ' + type(error).__name__) from None


if __name__ == '__main__':
    main()
