#!/usr/bin/env python3
"""Check one MY_HOME Codex thread every 120 seconds via its existing app-server."""
import argparse
import fcntl
import json
from pathlib import Path
import queue
import subprocess
import sys
import threading
import time

ROOT = Path(__file__).resolve().parents[1]
TITLE = 'Оптимизация MY_HOME'
INTERVAL = 120
PREFIX = 'MY_HOME WATCHDOG:'
PROMPT = '''MY_HOME WATCHDOG: Проверь фактическое состояние production-релиза 3.10.2.
Прочитай действующий план и результаты проверок. Найди первый незавершённый
разрешённый этап. Выполни пропущенные обязательные проверки. Не ограничивайся
обещанием следующего действия. Продолжи работу до проверенного результата.
Не повторяй подтверждённые действия, не обходи разрешения и реальные блокеры.
Не выполняй OTA без существующего допуска. Не изменяй отопление.
При завершении ответа укажи доказательства и ровно один статус последней строкой:
WATCHDOG: CONTINUE — есть следующий разрешённый этап, подтверждён прогресс.
WATCHDOG: DONE — все критерии приёмки подтверждены.
WATCHDOG: BLOCKED — требуется действие владельца, нет доступного шага или прогресса.
Последняя строка должна содержать только статус без пояснения.'''


def log(message):
    print(time.strftime('%Y-%m-%d %H:%M:%S'), message, flush=True)


class Rpc:
    def __init__(self):
        self.proc = subprocess.Popen(['codex', 'app-server', 'proxy'],
                                     stdin=subprocess.PIPE, stdout=subprocess.PIPE,
                                     text=True, encoding='utf-8', bufsize=1)
        self.events = queue.Queue()
        self.counter = 0
        threading.Thread(target=self.read, daemon=True).start()

    def read(self):
        for line in self.proc.stdout:
            try:
                self.events.put(json.loads(line))
            except ValueError:
                self.events.put(None)
                return
        self.events.put(None)

    def send(self, message):
        self.proc.stdin.write(json.dumps(message, ensure_ascii=False) + '\n')
        self.proc.stdin.flush()

    def request(self, method, params):
        self.counter += 1
        self.send({'jsonrpc': '2.0', 'id': self.counter, 'method': method, 'params': params})
        deadline = time.monotonic() + 30
        while True:
            remaining = deadline - time.monotonic()
            if remaining <= 0:
                raise RuntimeError('Тайм-аут RPC: ' + method)
            try:
                event = self.events.get(timeout=remaining)
            except queue.Empty as exc:
                raise RuntimeError('Тайм-аут RPC: ' + method) from exc
            if event is None:
                raise RuntimeError('Соединение с Codex закрыто или получен неверный JSON')
            if event.get('method') and 'id' in event:
                raise RuntimeError('Codex ожидает решение клиента. Watchdog не даёт разрешения.')
            if event.get('id') == self.counter:
                if 'error' in event:
                    raise RuntimeError(str(event['error']))
                return event['result']

    def initialize(self):
        self.request('initialize', {'clientInfo': {'name': 'my_home_watchdog', 'version': '1.0.0'}})
        self.send({'jsonrpc': '2.0', 'method': 'initialized'})

    def close(self):
        # Stop only this proxy process. Do not stop the app-server or the task.
        self.proc.terminate()
        try:
            self.proc.wait(timeout=3)
        except subprocess.TimeoutExpired:
            self.proc.kill()
            self.proc.wait()


def target(rpc, title):
    cursor = None
    matches = []
    while True:
        result = rpc.request('thread/list', {'cwd': str(ROOT), 'searchTerm': title,
                                             'archived': False, 'limit': 100, 'cursor': cursor})
        matches.extend(t for t in result['data'] if t.get('name') == title
                       and Path(t['cwd']).resolve() == ROOT)
        cursor = result.get('nextCursor')
        if not cursor:
            break
    if len(matches) != 1:
        raise RuntimeError(f'Найдено точных совпадений: {len(matches)}. Команды не отправлены.')
    return matches[0]['id']


def decision(thread, turn):
    status = thread.get('status', {}).get('type')
    if status == 'active':
        return 'WAIT'
    if status != 'idle':
        return 'STOP: состояние ' + str(status)
    if not turn or turn.get('status') != 'completed':
        return 'STOP: нет подтверждённого завершения предыдущего запроса'
    items = turn.get('items', [])
    messages = [i for i in items if i.get('type') == 'agentMessage']
    if not messages:
        return 'STOP: нет ответа агента'
    if any(i.get('questions') for i in messages):
        return 'STOP: агент запрашивает решение владельца'
    final_text = messages[-1].get('text', '').strip()
    last_line = final_text.splitlines()[-1].strip() if final_text else ''
    if last_line in ('WATCHDOG: DONE', 'WATCHDOG: BLOCKED'):
        return 'STOP: ' + last_line
    prior_watchdog = any(i.get('type') == 'userMessage' and
                         any(c.get('type') == 'text' and c.get('text', '').startswith(PREFIX)
                             for c in i.get('content', []) if isinstance(c, dict)) for i in items)
    if prior_watchdog and last_line != 'WATCHDOG: CONTINUE':
        return 'STOP: нет корректного статуса после команды Watchdog'
    return 'SEND'


def read_thread(rpc, thread_id):
    return rpc.request('thread/read', {'threadId': thread_id, 'includeTurns': False})['thread']


def cycle(rpc, thread_id, title, run, sent_after):
    thread = read_thread(rpc, thread_id)
    if thread.get('name') != title or Path(thread['cwd']).resolve() != ROOT:
        return 'STOP: имя или каталог сессии изменены'
    if thread.get('status', {}).get('type') != 'idle':
        return decision(thread, None)
    result = rpc.request('thread/turns/list', {'threadId': thread_id, 'limit': 1,
                                               'itemsView': 'full', 'sortDirection': 'desc'})
    turns = result['data']
    action = decision(thread, turns[0] if turns else None)
    if action != 'SEND' or not run:
        return 'DRY RUN: требуется команда' if action == 'SEND' else action
    previous_id = turns[0]['id']
    if previous_id in sent_after:
        return 'WAIT: команда для этого запроса уже отправлена'
    # Recheck status immediately before turn/start. Never interrupt an active turn.
    fresh = read_thread(rpc, thread_id)
    if fresh.get('status', {}).get('type') != 'idle':
        return 'WAIT: состояние изменилось'
    if fresh.get('name') != title or Path(fresh['cwd']).resolve() != ROOT:
        return 'STOP: имя или каталог сессии изменены'
    sent_after.add(previous_id)
    response = rpc.request('turn/start', {'threadId': thread_id,
                                         'input': [{'type': 'text', 'text': PROMPT}]})
    return 'SENT: ' + response['turn']['id']


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--title', default=TITLE)
    parser.add_argument('--run', action='store_true', help='Send commands; default checks once without sending')
    args = parser.parse_args()
    lock_dir = Path.home() / '.cache'
    lock_dir.mkdir(exist_ok=True)
    with (lock_dir / 'my_home_watchdog.lock').open('a') as lock:
        fcntl.flock(lock, fcntl.LOCK_EX | fcntl.LOCK_NB)
        rpc = Rpc()
        try:
            rpc.initialize()
            thread_id = target(rpc, args.title)
            log(f'Найдена сессия {args.title}: {thread_id}')
            sent_after = set()
            while True:
                action = cycle(rpc, thread_id, args.title, args.run, sent_after)
                log(action)
                if not args.run or action.startswith('STOP'):
                    break
                time.sleep(INTERVAL)
        finally:
            rpc.close()


if __name__ == '__main__':
    try:
        main()
    except KeyboardInterrupt:
        log('Остановлено владельцем')
    except (OSError, RuntimeError, KeyError, ValueError) as exc:
        log(f'STOP: {exc}')
        sys.exit(1)
