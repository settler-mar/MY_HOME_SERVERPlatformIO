#!/usr/bin/env python3
"""One owner-run install of exact read-only Runner. Never touch OTA."""
import hashlib
import json
import os
from pathlib import Path
import sqlite3
import stat
import subprocess
import sys
import tempfile

PROJECT = Path('/mnt/Files/PlatformIO/Projects/MY_HOME')
PINS = {
    'runner.py': '4c0277a93a7644c53eba9cb55c49df94a19c85bf770440d4929386ed077afa98',
    'install.py': 'c71792b298fa783b2277770cfc7b3b868e682a40d0a2c1b6d71f669dc3a9beff',
    'runnerctl.py': '4a4b7b0c676d81cf9fdf0bafddfdc132d91b3f1be9cb1c8f39f0ccdb046d9a5f',
    'artifact_adapter.py': '7fe57729b2ae5b7b766ae8b7854b6863208d1ef27f8f30019298c6e458a69318',
}


def require(ok, reason):
    if not ok:
        raise ValueError(reason)


def stage_files(base):
    source = PROJECT / 'tools/my_home_runner'
    stage = Path(tempfile.mkdtemp(prefix='my-home-runner-install.', dir=base))
    fd = os.open('/', os.O_RDONLY | os.O_DIRECTORY)
    try:
        for part in source.parts[1:]:
            child = os.open(part, os.O_RDONLY | os.O_DIRECTORY | os.O_NOFOLLOW, dir_fd=fd)
            os.close(fd)
            fd = child
        for name, digest in PINS.items():
            child = os.open(name, os.O_RDONLY | os.O_NOFOLLOW | os.O_NONBLOCK, dir_fd=fd)
            with os.fdopen(child, 'rb') as stream:
                st = os.fstat(stream.fileno())
                require(stat.S_ISREG(st.st_mode) and st.st_nlink == 1 and st.st_size <= 262144, 'source_scope')
                raw = stream.read(262145)
            require(len(raw) == st.st_size and hashlib.sha256(raw).hexdigest() == digest, 'source_digest')
            with (stage / name).open('xb') as out:
                out.write(raw)
                out.flush()
                os.fsync(out.fileno())
    finally:
        os.close(fd)
    return stage


def sc(*args):
    return subprocess.run(['/usr/bin/systemctl', '--user', *args], check=True, text=True,
                          capture_output=True, timeout=45).stdout.strip()


def main():
    os.umask(0o077)
    base = Path.home() / '.local/share'
    require(os.getuid() != 0 and base.resolve(strict=True) == base, 'owner_path')
    st = base.stat()
    require(st.st_uid == os.getuid() and stat.S_IMODE(st.st_mode) == 0o700, 'private_stage_parent')
    stage = stage_files(base)
    sys.path.insert(0, str(stage))
    import runner
    import install
    print(install.install(), flush=True)
    unit = 'my-home-runner-readonly.service'
    sc('daemon-reload')
    require(sc('show', unit, '-p', 'FragmentPath', '--value') == str(install.SERVICE) and
            not sc('show', unit, '-p', 'DropInPaths', '--value') and
            sc('show', unit, '-p', 'LoadState', '--value') == 'loaded' and
            sc('show', unit, '-p', 'ActiveState', '--value') in ('inactive', 'failed'), 'unit_scope')
    sc('enable', '--now', unit)
    result = subprocess.run(['/usr/bin/python3', '-I', '-B', '-c',
                             'import sys;sys.path.insert(0,sys.argv.pop(1));import runnerctl;runnerctl.main()',
                             str(stage), '--wait', '10', 'status'], check=True,
                            text=True, capture_output=True, timeout=30)
    jid, line = result.stdout.strip().splitlines()
    value = json.loads(line)
    require(runner.match(runner.ID, jid) and value['id'] == jid and value['status'] == 'PASS' and
            value['phase'] == 'status' and value['mode'] == 'read_only' and value['network'] is False and
            value['deploy_boards'] == [] and value['verified_adapters'] == ['build', 'test'] and
            value['ota_admission'] == 'NOT_EVALUATED' and value['interlock'] is None, 'status_receipt')
    with sqlite3.connect((runner.HOME / 'ledger.sqlite3').as_uri() + '?mode=ro', uri=True) as db:
        digest, req, res, finished = db.execute('SELECT digest,request,result,finished FROM jobs WHERE id=?', (jid,)).fetchone()
        req = json.loads(req)
        require(req['id'] == jid and req['action'] == 'status' and
                hashlib.sha256(runner.canonical(req)).hexdigest() == digest and
                json.loads(res) == value and type(finished) is int, 'private_receipt')
    print('RUNNER_READONLY_PRIVATE_LEDGER_PASS', jid, flush=True)


if __name__ == '__main__':
    main()
