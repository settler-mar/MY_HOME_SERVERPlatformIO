#!/usr/bin/env python3
"""Client for the fixed offline queue. No arbitrary executable jobs."""
import argparse
import json
import os
from pathlib import Path
import time
import uuid
import runner


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument('--project', type=Path, default=runner.PROJECT)
    parser.add_argument('--wait', type=int, default=0)
    sub = parser.add_subparsers(dest='action', required=True)
    sub.add_parser('status')
    sub.add_parser('inspect')
    prep = sub.add_parser('prepare')
    prep.add_argument('--board', type=int, choices=sorted(runner.BOARDS), required=True)
    prep.add_argument('--version', required=True)
    sub.add_parser('result').add_argument('id')
    args = parser.parse_args()
    if args.project.resolve(strict=True) != runner.PROJECT or not 0 <= args.wait <= 1800:
        parser.error('fixed project or wait')
    os.umask(0o077)
    resultfd = runner.private_dir(runner.QUEUE / 'results')
    try:
        if args.action == 'result':
            if not runner.match(runner.ID, args.id):
                parser.error('invalid ID')
            jid = args.id
        else:
            jid = uuid.uuid4().hex
            request = {'schema': 1, 'id': jid, 'action': args.action,
                       'expires_at': int(time.time()) + 1200}
            if args.action == 'prepare':
                request.update(board=args.board, version=args.version)
            runner.validate(request, jid + '.json')
            fd = runner.private_dir(runner.QUEUE / 'requests')
            try:
                runner.atomic_write(fd, jid + '.json', request)
            finally:
                os.close(fd)
            print(jid, flush=True)
            if not args.wait:
                return
        end = time.monotonic() + args.wait
        while True:
            try:
                result = runner.strict_json(runner.read_regular(resultfd, jid + '.json', runner.MAX_RESULT))
                runner.require(result.get('id') == jid and type(result.get('schema')) is int and
                               result['schema'] == 1 and result.get('status') in
                               ('PASS', 'HOLD_NOT_ADMITTED', 'REJECTED', 'INTERRUPTED'), 'invalid_receipt')
                print(json.dumps(result, ensure_ascii=False, sort_keys=True))
                if result['status'] != 'PASS':
                    raise SystemExit(1)
                return
            except FileNotFoundError:
                if time.monotonic() >= end:
                    print('PENDING')
                    raise SystemExit(2)
                time.sleep(.25)
    finally:
        os.close(resultfd)


if __name__ == '__main__':
    main()
