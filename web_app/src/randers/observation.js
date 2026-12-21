import ws from '../ws.js'
import { observe } from '../observe.js'

const states = {
  waiting: 'Проверка поддержки…',
  active: 'Трассировка включена',
  busy: 'Трассировка занята',
  offline: 'Нет связи',
  unsupported: 'Сборка не подтвердила поддержку трассировки',
  stopped: 'Трассировка остановлена'
};
const results = {
  input: 'Блокировка на входе',
  blocked: 'Блокировка по условию',
  passed: 'Проверка пройдена. Отправка неизвестна',
  sent: 'Команда передана в очередь публикации. Исполнение не подтверждено',
  delay: 'Отправка запланирована'
};

function explain(event, now) {
  if (!event) return 'Причина неизвестна';
  const { time, input, checks = [], address, value, result, delay } = event;
  const lines = [(event.demo ? 'Пример · ' : '') + 'Последнее событие · ' + new Date(time).toLocaleTimeString() + ' · вход ' + (input === '' ? '—' : input ?? '—')];
  if (result === 'input') lines.push('Ожидалось ' + event.expected);
  for (const [i, [left, op, right, ok]] of checks.entries()) {
    const verdict = left == null || right == null ? 'нет данных' : ok ? 'да' : 'нет';
    lines.push('№' + (i + 1) + ' · ' + (left ?? '—') + ' ' + op + ' ' + (right ?? '—') + ' · ' + verdict);
  }
  lines.push(results[result] || 'Причина неизвестна');
  if (address) lines.push('Последняя команда → ' + address + ' = ' + (value === '' ? '—' : value ?? '—'));
  if (result === 'delay') {
    const remaining = time + delay - now;
    lines.push(remaining > 0 ? 'Осталось ≈ ' + remaining + ' мс' : 'Срок истёк. Отправка неизвестна');
  }
  return lines.join(' · ');
}

export function observation(panel, frame, signals, routes, add, button, centerRule) {
  const toggle = button(panel.querySelector('.tools'), 'Наблюдение', () => {
    if (box.hidden) start();
    else close();
  });
  toggle.setAttribute('aria-pressed', 'false');
  const box = add(panel, 'div', '', 'observation');
  frame.before(box);
  box.hidden = true;
  const header = add(box, 'div', '', 'tools');
  const trace = button(header, '', () => {
    if (running()) {
      stop();
      stop = null;
      state = 'stopped';
    } else {
      event = null;
      state = 'waiting';
      if (frame.clientWidth > 0 && frame.clientWidth < 600) centerRule();
      const target = rule;
      stop = observe(target.id, update => {
        if (rule !== target || !running()) return;
        state = update.state;
        if (update.event?.id === target.id) event = update.event;
        refresh();
      });
    }
    refresh();
  });
  const status = add(header, 'strong');
  const history = add(box, 'div', '', 'trace-event');
  const current = add(box, 'div', '', 'port-values');
  const detached = new MutationObserver(() => {
    if (!panel.isConnected) close();
  });
  let rule, selected, conflict, event, state, timer, stop;
  let snapshot = ws.ws?.readyState === WebSocket.OPEN ? ws.ws : null;
  const running = () => state === 'waiting' || state === 'active';

  function start() {
    box.hidden = false;
    toggle.setAttribute('aria-pressed', 'true');
    for (let parent = panel.parentNode; parent; parent = parent.parentNode)
      detached.observe(parent, { childList: true });
    window.addEventListener('pagehide', close);
    timer = setInterval(refresh, 500);
    refresh();
  }

  function reset() {
    stop?.();
    stop = event = state = null;
  }

  function close() {
    detached.disconnect();
    window.removeEventListener('pagehide', close);
    clearInterval(timer);
    reset();
    box.hidden = true;
    toggle.setAttribute('aria-pressed', 'false');
    for (const pin of frame.querySelectorAll('[data-port]')) pin.textContent = pin.title = pin.dataset.port;
  }

  function refresh() {
    if (box.hidden) return;
    const now = Date.now();
    const online = ws.ws?.readyState === WebSocket.OPEN;
    if (!online) snapshot = null;
    function reading(address, full) {
      if (!online) return 'нет связи';
      if (!address.startsWith('l')) return 'нет данных';
      const code = address.slice(1);
      const node = signals.get(address);
      const live = ws.received[code];
      const initial = snapshot === ws.ws && node?.receivedAt;
      const useLive = live && (!initial || live >= initial);
      const value = useLive ? ws.values[code] : node?.value;
      const received = useLive ? live : initial;
      if (!received || value == null || value === '') return 'нет данных';
      const stale = now - received > 30000;
      return (stale ? 'устарело ' : '') + value + (node?.unit ? ' ' + node.unit : '') +
        (full ? ' (' + new Date(received).toLocaleTimeString() + ')' : '');
    }
    for (const pin of frame.querySelectorAll('[data-port]')) {
      const address = pin.dataset.port;
      const label = '→ ' + reading(address, false) + ' · ' + address;
      if (label !== pin.textContent) pin.textContent = pin.title = label;
    }
    trace.hidden = !rule;
    trace.disabled = !online;
    trace.textContent = running() ? 'Остановить' : 'Трассировка · 30 с';
    status.textContent = !online ? 'Нет связи' : states[state] || (rule ? rule.id : 'Выберите блок правила');
    history.textContent = rule ? explain(event, now) : '';
    const addresses = rule ? [...rule.inputs, ...rule.outputs] : [selected];
    current.textContent = 'Получено · ' + addresses.map(address =>
      address + ' = ' + reading(address, true)).join(' · ') + conflict;
  }

  return {
    select(next, address) {
      if (next !== rule || selected !== address) {
        reset();
        rule = next;
        selected = address;
        const shared = (rule ? rule.outputs : [selected]).filter(port =>
          routes.filter(route => route.outputs.has(port)).length > 1);
        conflict = shared.length ? ' · Несколько правил могут отправить команду на ' + shared.join(', ') : '';
      }
      if (!box.hidden) refresh();
    }
  };
}
