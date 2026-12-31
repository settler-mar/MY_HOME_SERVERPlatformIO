#!/usr/bin/env python3
"""Permanent offline evidence runner. No network, OTA or executable job input."""
import argparse
import contextlib
import datetime
import fcntl
import hashlib
import json
import os
from pathlib import Path
import re
import sqlite3
import stat
import time
import uuid

PROJECT = Path('/mnt/Files/PlatformIO/Projects/MY_HOME')
HOME = Path.home() / '.local/share/my-home-runner-readonly'
QUEUE = Path('/tmp') / ('my-home-runner-readonly-' + str(os.getuid()))
ADAPTER_SHA = '7fe57729b2ae5b7b766ae8b7854b6863208d1ef27f8f30019298c6e458a69318'
ID = re.compile(r'[0-9a-f]{32}')
SHA = re.compile(r'[0-9a-f]{64}')
VERSION = re.compile(r'[0-9]{1,3}\.[0-9]{1,3}\.[0-9]{1,3}(?:-[0-9]{1,6})?')
BOARDS = {25, 49, 109, 222, 243}
MAX_REQUEST = 4096
MAX_RESULT = 65536
MAX_QUEUE = 512


def require(ok, reason):
    if not ok:
        raise ValueError(reason)


def canonical(value):
    return json.dumps(value, ensure_ascii=False, sort_keys=True,
                      separators=(',', ':'), allow_nan=False).encode()


def strict_json(raw):
    def pairs(items):
        result = dict(items)
        require(len(result) == len(items), 'duplicate_key')
        return result
    def invalid(_):
        raise ValueError('invalid_number')
    value = json.loads(raw, object_pairs_hook=pairs, parse_constant=invalid)
    require(type(value) is dict, 'object_required')
    return value


def match(pattern, value):
    return type(value) is str and pattern.fullmatch(value) is not None


def private_dir(path):
    """Check every path component without following links; return owned directory FD."""
    path = Path(path)
    require(path.is_absolute() and '..' not in path.parts, 'directory_path')
    fd = os.open('/', os.O_RDONLY | os.O_DIRECTORY)
    try:
        for part in path.parts[1:]:
            child = os.open(part, os.O_RDONLY | os.O_DIRECTORY | os.O_NOFOLLOW, dir_fd=fd)
            os.close(fd)
            fd = child
        info = os.fstat(fd)
        require(info.st_uid == os.getuid() and stat.S_IMODE(info.st_mode) == 0o700,
                'private_directory_required')
        return fd
    except BaseException:
        os.close(fd)
        raise


def read_regular(fd, name, limit):
    require(Path(name).name == name, 'file_name')
    child = os.open(name, os.O_RDONLY | os.O_NONBLOCK | os.O_NOFOLLOW, dir_fd=fd)
    try:
        info = os.fstat(child)
        require(stat.S_ISREG(info.st_mode) and info.st_nlink == 1 and
                info.st_uid == os.getuid() and stat.S_IMODE(info.st_mode) == 0o600 and
                0 <= info.st_size <= limit, 'private_regular_file_required')
        with os.fdopen(child, 'rb', closefd=False) as stream:
            data = stream.read(limit + 1)
        require(len(data) == info.st_size and len(data) <= limit, 'file_length_changed')
        return data
    finally:
        os.close(child)


def atomic_write(fd, name, value, replace=False):
    temp = '.tmp-' + uuid.uuid4().hex
    out = os.open(temp, os.O_CREAT | os.O_EXCL | os.O_WRONLY | os.O_NOFOLLOW,
                  0o600, dir_fd=fd)
    try:
        with os.fdopen(out, 'wb') as stream:
            stream.write(canonical(value) + b'\n')
            stream.flush()
            os.fsync(stream.fileno())
        if replace:
            os.replace(temp, name, src_dir_fd=fd, dst_dir_fd=fd)
        else:
            os.link(temp, name, src_dir_fd=fd, dst_dir_fd=fd, follow_symlinks=False)
            os.unlink(temp, dir_fd=fd)
        os.fsync(fd)
    finally:
        with contextlib.suppress(FileNotFoundError):
            os.unlink(temp, dir_fd=fd)


def policy(queue=QUEUE):
    return {'schema': 1, 'mode': 'read_only', 'network': False, 'project': str(PROJECT),
            'queue': str(queue), 'prepare_boards': [25], 'deploy_boards': [],
            'adapter_sha256': ADAPTER_SHA}


def init_ledger(path):
    fd = os.open(path, os.O_CREAT | os.O_EXCL | os.O_WRONLY | os.O_NOFOLLOW, 0o600)
    os.close(fd)
    with sqlite3.connect(path) as db:
        db.execute('PRAGMA synchronous=FULL')
        db.executescript('CREATE TABLE jobs(id TEXT PRIMARY KEY,digest TEXT NOT NULL,'
                         'request TEXT NOT NULL,result TEXT,finished INTEGER); PRAGMA user_version=1;')
    db.close()


def validate(req, filename):
    require(type(req.get('schema')) is int and req['schema'] == 1 and
            match(ID, req.get('id')) and filename == req['id'] + '.json', 'request_identity')
    action = req.get('action')
    require(type(action) is str, 'action')
    fields = {'schema', 'id', 'action', 'expires_at'}
    if action in ('prepare', 'deploy'):
        fields |= {'board', 'version'}
        if action == 'deploy':
            fields.add('prepare_id')
        require(type(req.get('board')) is int and req['board'] in BOARDS and
                match(VERSION, req.get('version')), 'board_version')
        if action == 'deploy':
            require(match(ID, req.get('prepare_id')), 'prepare_id')
    else:
        require(action in ('status', 'inspect', 'ota_health'), 'unknown_action')
    require(set(req) == fields, 'unexpected_or_missing_fields')
    require(type(req['expires_at']) is int and
            time.time() < req['expires_at'] <= time.time() + 1800, 'expired_or_invalid_ttl')


def receipt(req, status, phase, **extra):
    return {'schema': 1, 'id': req['id'], 'action': req['action'], 'status': status,
            'phase': phase, 'mode': 'read_only', 'ota_admission': 'NOT_EVALUATED',
            'time_utc': datetime.datetime.now(datetime.timezone.utc).isoformat(), **extra}


class Runner:
    def __init__(self, home=HOME, queue=QUEUE):
        self.home = Path(home)
        self.queue = Path(queue)
        self.hfd = self.qfd = self.requests = self.results = self.lock = self.db = None
        try:
            self.hfd = private_dir(self.home)
            self.qfd = private_dir(self.queue)
            require(self.home != self.queue and self.home not in self.queue.parents and
                    self.queue not in self.home.parents, 'separate_storage_required')
            self.requests = private_dir(self.queue / 'requests')
            self.results = private_dir(self.queue / 'results')
            self.check_policy()
            self.lock = os.open('worker.lock', os.O_CREAT | os.O_RDWR | os.O_NOFOLLOW,
                                0o600, dir_fd=self.hfd)
            info = os.fstat(self.lock)
            require(stat.S_ISREG(info.st_mode) and info.st_nlink == 1 and
                    info.st_uid == os.getuid() and stat.S_IMODE(info.st_mode) == 0o600, 'worker_lock')
            fcntl.flock(self.lock, fcntl.LOCK_EX | fcntl.LOCK_NB)
            # A missing ledger is an error, never silently reinitialize it.
            fd = os.open('ledger.sqlite3', os.O_RDONLY | os.O_NOFOLLOW | os.O_NONBLOCK,
                         dir_fd=self.hfd)
            try:
                info = os.fstat(fd)
                require(stat.S_ISREG(info.st_mode) and info.st_nlink == 1 and
                        info.st_uid == os.getuid() and stat.S_IMODE(info.st_mode) == 0o600, 'ledger_file')
            finally:
                os.close(fd)
            for name in ('ledger.sqlite3-journal', 'ledger.sqlite3-wal', 'ledger.sqlite3-shm'):
                try:
                    read_regular(self.hfd, name, 64 * 1024 * 1024)
                except FileNotFoundError:
                    pass
            self.db = sqlite3.connect((self.home / 'ledger.sqlite3').as_uri() + '?mode=rw', uri=True)
            self.db.execute('PRAGMA synchronous=FULL')
            require(self.db.execute('PRAGMA user_version').fetchone() == (1,), 'ledger_schema')
            for jid, raw in self.db.execute('SELECT id,request FROM jobs WHERE result IS NULL').fetchall():
                self.finish(jid, receipt(strict_json(raw), 'INTERRUPTED', 'restart',
                                         reason='previous_job_not_completed'))
        except BaseException:
            self.close()
            raise

    def close(self):
        if self.db is not None:
            self.db.close()
            self.db = None
        for name in ('lock', 'requests', 'results', 'qfd', 'hfd'):
            fd = getattr(self, name)
            if fd is not None:
                os.close(fd)
                setattr(self, name, None)

    def __enter__(self):
        return self

    def __exit__(self, *_):
        self.close()

    def check_policy(self):
        actual = strict_json(read_regular(self.hfd, 'policy.json', 16384))
        require(canonical(actual) == canonical(policy(self.queue)), 'read_only_policy_mismatch')

    def adapter(self, req):
        # Only this reviewed module, exact bytes, fixed input schema. No arbitrary command.
        raw = read_regular(self.hfd, 'artifact_adapter.py', 256 * 1024)
        require(hashlib.sha256(raw).hexdigest() == ADAPTER_SHA, 'adapter_digest_mismatch')
        namespace = {'__name__': 'verified_offline_artifact_adapter'}
        exec(compile(raw, 'verified_offline_artifact_adapter.py', 'exec'), namespace)
        ctx = {'schema': 1, 'project': str(PROJECT), 'board': req['board'],
               'version': req['version'], 'job_id': req['id']}
        build = namespace['adapter'](dict(ctx, stage='build'))
        require(build.get('status') == 'PASS' and build.get('board') == 25 and
                build.get('version') == '3.10.2-5' and
                match(SHA, build.get('artifact_sha256')) and
                match(SHA, build.get('build_evidence')), 'build_evidence_unavailable')
        test = namespace['adapter'](dict(ctx, stage='test', artifact_sha256=build['artifact_sha256'],
                                         build_evidence=build['build_evidence']))
        require(test.get('status') == 'PASS' and
                all(test.get(k) == build[k] for k in ('board', 'version', 'artifact_sha256', 'build_evidence')) and
                match(SHA, test.get('test_evidence')), 'test_evidence_unavailable')
        self.check_policy()
        return receipt(req, 'PASS', 'offline_evidence_only', deploy_eligible=False,
                       board=25, version='3.10.2-5', artifact_sha256=build['artifact_sha256'],
                       build_evidence=build['build_evidence'], test_evidence=test['test_evidence'])

    def execute(self, req):
        action = req['action']
        if action == 'status':
            raw = read_regular(self.hfd, 'artifact_adapter.py', 256 * 1024)
            ready = hashlib.sha256(raw).hexdigest() == ADAPTER_SHA
            return receipt(req, 'PASS' if ready else 'HOLD_NOT_ADMITTED', 'status',
                           deploy_boards=[], prepare_boards=[25], network=False,
                           verified_adapters=['build', 'test'] if ready else [], interlock=None)
        if action == 'inspect':
            present = {name: (PROJECT / name).exists() and not (PROJECT / name).is_symlink()
                       for name in ('AGENTS.md', 'platformio.ini', 'src', 'data', 'docs')}
            return receipt(req, 'PASS', 'inspect', present=present)
        if action in ('deploy', 'ota_health'):
            return receipt(req, 'HOLD_NOT_ADMITTED', 'policy', reason='permanent_read_only')
        if req['board'] != 25 or req['version'] != '3.10.2-5':
            return receipt(req, 'HOLD_NOT_ADMITTED', 'policy', reason='unsupported_offline_scope')
        return self.adapter(req)

    def finish(self, jid, result):
        with self.db:
            self.db.execute('UPDATE jobs SET result=?,finished=? WHERE id=?',
                            (canonical(result).decode(), int(time.time()), jid))

    def process(self, filename):
        jid = filename[:-5]
        try:
            req = strict_json(read_regular(self.requests, filename, MAX_REQUEST))
            require(req.get('id') == jid, 'filename_mismatch')
            digest = hashlib.sha256(canonical(req)).hexdigest()
        except (OSError, ValueError, RecursionError):
            atomic_write(self.results, filename, {'schema': 1, 'id': jid, 'status': 'REJECTED',
                                                  'reason': 'invalid_request_file'}, replace=True)
            return
        row = self.db.execute('SELECT digest,result FROM jobs WHERE id=?', (jid,)).fetchone()
        if row:
            result = strict_json(row[1]) if row[0] == digest and row[1] else {
                'schema': 1, 'id': jid, 'status': 'REJECTED', 'reason': 'duplicate_id_or_unfinished'}
        else:
            try:
                validate(req, filename)
            except ValueError as error:
                result = {'schema': 1, 'id': jid, 'status': 'REJECTED', 'reason': str(error)}
            else:
                with self.db:
                    self.db.execute('INSERT INTO jobs(id,digest,request) VALUES(?,?,?)',
                                    (jid, digest, canonical(req).decode()))
                try:
                    self.check_policy()
                    result = self.execute(req)
                except Exception:
                    result = receipt(req, 'HOLD_NOT_ADMITTED', 'offline', reason='offline_evidence_unavailable')
                self.finish(jid, result)
        atomic_write(self.results, filename, result, replace=True)

    def tick(self):
        # Bound enumeration; an overloaded transport never runs an unknown job.
        names = []
        with os.scandir(self.requests) as entries:
            for count, entry in enumerate(entries, 1):
                require(count <= MAX_QUEUE, 'queue_limit')
                if entry.name.endswith('.json') and match(ID, entry.name[:-5]):
                    names.append(entry.name)
        for name in sorted(names):
            # If client is between link and unlink, wait for the next scan.
            try:
                if os.stat(name, dir_fd=self.requests, follow_symlinks=False).st_nlink != 1:
                    continue
            except FileNotFoundError:
                continue
            self.process(name)
            with contextlib.suppress(FileNotFoundError):
                os.unlink(name, dir_fd=self.requests)


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument('command', choices=('serve', 'once'))
    args = parser.parse_args()
    os.umask(0o077)
    with Runner() as runner:
        if args.command == 'once':
            runner.tick()
        else:
            while True:
                runner.tick()
                time.sleep(1)


if __name__ == '__main__':
    main()
