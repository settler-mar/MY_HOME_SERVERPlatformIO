"""Приёмочная серия 3.10.1-16. 108 POST /status к 49 за ~16 мин.
Записывает http_last_us, age и TCP до первого байта по монотонному времени ПК."""
import json
import socket
import struct
import sys
import time
from pathlib import Path

HOST = '192.168.1.49'
PORT = 80
N = 108
PERIOD = 9.0
BODY = b''
REQ = (b'POST /status HTTP/1.1\r\nHost: ' + HOST.encode() + b'\r\n'
       b'Content-Length: 0\r\nConnection: close\r\n\r\n')


def probe(idx):
    row = {'index': idx, 'start_ns': time.time_ns()}
    s = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
    s.settimeout(5)
    t0 = time.monotonic_ns()
    try:
        s.connect((HOST, PORT))
        tcp = time.monotonic_ns()
        s.sendall(REQ)
        sent = time.monotonic_ns()
        buf = b''
        first_byte = None
        while True:
            chunk = s.recv(4096)
            if not chunk:
                break
            if first_byte is None:
                first_byte = time.monotonic_ns()
            buf += chunk
        full = time.monotonic_ns()
        row['tcp_us'] = (tcp - t0) // 1000
        row['first_us'] = (first_byte - sent) // 1000 if first_byte else None
        row['full_us'] = (full - t0) // 1000
        header, _, body = buf.partition(b'\r\n\r\n')
        row['code'] = int(header.split(b' ', 2)[1]) if header else None
        try:
            obj = json.loads(body)
            row['http_requests'] = obj.get('http_requests')
            row['http_last_us'] = obj.get('http_last_us')
            row['http_peak_us'] = obj.get('http_peak_us')
            row['age'] = obj.get('storage', [None] * 7)[6]
        except (ValueError, IndexError):
            row['parse_error'] = True
    except OSError as exc:
        row['error'] = type(exc).__name__
    finally:
        s.close()
    return row


def stats(values):
    v = sorted(x for x in values if x is not None)
    if not v:
        return None
    def q(p):
        k = max(0, min(len(v) - 1, int(round(p * (len(v) - 1)))))
        return v[k]
    return {'n': len(v), 'median_us': q(0.5), 'p95_us': q(0.95),
            'p99_us': q(0.99), 'max_us': v[-1]}


def main():
    out = Path(__file__).with_name(f'accept-{time.time_ns()}.jsonl')
    rows = []
    with out.open('x') as fh:
        start = time.monotonic()
        for i in range(N):
            target = start + i * PERIOD
            delay = target - time.monotonic()
            if delay > 0:
                time.sleep(delay)
            row = probe(i)
            rows.append(row)
            fh.write(json.dumps(row) + '\n')
            fh.flush()
            if i % 10 == 0:
                print(f'POST {i+1}/{N} age={row.get("age")} '
                      f'http_last_us={row.get("http_last_us")}', flush=True)
    print('Журнал', out.name)
    print('TCP', stats(r.get('tcp_us') for r in rows))
    print('До первого байта', stats(r.get('first_us') for r in rows))
    print('Полный ответ', stats(r.get('full_us') for r in rows))
    print('Маршрут http_last_us', stats(r.get('http_last_us') for r in rows))
    ages = [r.get('age') for r in rows if r.get('age') is not None]
    if ages:
        print(f'age: мин {min(ages)} с, макс {max(ages)} с')
    errors = [r for r in rows if r.get('error') or r.get('parse_error')]
    print('Ошибок', len(errors))
    big = [r for r in rows if (r.get('http_last_us') or 0) > 100_000]
    if big:
        print('Маршруты от 100 мс:')
        for r in big:
            print(' ', r)


if __name__ == '__main__':
    main()
