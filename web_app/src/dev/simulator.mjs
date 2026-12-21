import { checkRewrite } from '../rule-json.mjs'
// Local events only. No browser, storage or transport dependencies.
const address = /^l[\w.:=/-]{1,160}$/;
const validTime = value => Number.isSafeInteger(value) && value >= 0;
const interval = value => validTime(value) && value <= 2147483647;
const parameters = raw => typeof raw === 'string' ? JSON.parse(raw || '{}') : raw;

export function parseScenarioJSON(text) {
  const data = JSON.parse(text);
  checkRewrite(text, JSON.stringify(data));
  return data;
}

export function eventBlock(params, send) {
  const { operation = 0, interval_ms: duration = 1000, low = 0, high = 1 } = params;
  const lower = Math.fround(low), upper = Math.fround(high);
  if (!Number.isInteger(operation) || operation < 0 || operation > 8 || !interval(duration) ||
      ![low, high, lower, upper].every(Number.isFinite) || lower >= upper)
    throw new Error('Проверьте операцию, время и границы');

  let output = false, previous, allowedAt = 0;
  const state = {
    due: Infinity,
    tick(now) {
      if (state.due > now) return;
      state.due = Infinity;
      set(operation === 6 || (operation !== 3 && previous));
    },
    input(now, value) {
      const number = Math.fround(value);
      if (!Number.isFinite(number) || String(value).trim() === '') return;
      const active = number !== 0;
      const last = previous;
      previous = active;
      switch (operation) {
        case 0:
          if (number >= upper) set(true);
          else if (number <= lower) set(false);
          break;
        case 3:
          if (duration && active && !last && !output) {
            set(true);
            state.due = now + duration;
          }
          break;
        case 4:
        case 5:
          if (last != null && last !== active && active === (operation === 4)) send(255);
          break;
        case 6:
          set(!duration);
          state.due = duration ? now + duration : Infinity;
          break;
        case 8:
          if (now >= allowedAt) {
            allowedAt = now + duration;
            send(value);
          }
          break;
        default:
          if (active === output) state.due = Infinity;
          else if (!duration || (operation === 1 && !active) || (operation === 2 && active)) set(active);
          else if (!Number.isFinite(state.due)) state.due = now + duration;
      }
    }
  };
  function set(active) {
    if (output === active) return;
    output = active;
    send(output ? 255 : 0);
  }
  return state;
}

function logicBlock({ operation = 0 }, send, shared) {
  if (!Number.isInteger(operation) || operation < 0 || operation > 7)
    throw new Error('Недопустимая логическая операция');
  let a, b, output = false;
  return (second, value) => {
    const number = Math.fround(value);
    if (!Number.isFinite(number) || String(value).trim() === '') return;
    if (second) b = number;
    if (!second || shared) a = number;
    if (a === undefined || b === undefined) return;
    const set = a !== 0, reset = b !== 0;
    let next;
    switch (operation) {
      case 0: next = set && reset; break;
      case 1: next = set || reset; break;
      case 2: next = set !== reset; break;
      case 3: next = !reset && (set || output); break;
      case 4: next = set || (!reset && output); break;
      case 5: next = a > b; break;
      case 6: next = a < b; break;
      case 7: next = a === b; break;
    }
    if (output === next) return;
    output = next;
    send(output ? 255 : 0);
  };
}

function localPorts(type, key, p) {
  return [1, 2, 15, 16].includes(type) && typeof key === 'string' && address.test(key) &&
    typeof p?.addr_out === 'string' && address.test(p.addr_out) &&
    (type !== 16 || (typeof p.input2 === 'string' && address.test(p.input2)));
}

function checkGroup(group) {
  if (group?.id !== 'rewriter-0' || !Array.isArray(group.mode) || group.mode.length > 1000 ||
      ![group.mode_param, group.mode_type].every(list => Array.isArray(list) && list.length === group.mode.length))
    throw new Error('Нужна группа rewriter-0 с согласованными массивами');
}

function checkEvents(events) {
  let last = 0;
  if (!Array.isArray(events) || events.length > 4096) throw new Error('Допустимо до 4096 событий');
  for (const row of events) {
    if (!Array.isArray(row) || row.length !== 3 || !validTime(row[0]) || row[0] > 2 ** 48 || row[0] < last ||
        typeof row[1] !== 'string' || !address.test(row[1]) || !(row[2] === null || Number.isFinite(row[2])))
      throw new Error('Проверьте время, локальный адрес и число в событии');
    last = row[0];
  }
}

// Rebuild links locally. Never import URLs or arbitrary form data from a file.
export function importScenario(data) {
  const { group, events = [] } = data?.id === 'rewriter-0' ? { group: data } : data;
  checkGroup(group);
  checkEvents(events);
  const mode_type = group.mode_type.slice();
  const mode_param = group.mode_param.map((raw, i) => {
    const p = parameters(raw);
    if (typeof raw === 'string' && raw) checkRewrite(raw, JSON.stringify(p));
    if (!localPorts(mode_type[i], group.mode[i], p))
      throw new Error('Для импорта нужны типы 1, 2, 15 или 16 и локальные адреса');
    for (const [key, value] of Object.entries(p)) {
      if (key === 'addr_out' || (key === 'publish_value' && value === 0)) continue;
      if (['check', 'val'].includes(key) && value === '') continue;
      if (mode_type[i] === 16 && ['operation', 'input2'].includes(key)) continue;
      if (mode_type[i] === 15 && ['operation', 'interval_ms', 'low', 'high'].includes(key)) continue;
      if (!['delay', 'val', 'check'].includes(key) ||
          !(Number.isFinite(value) || (typeof value === 'string' && /^-?\d+(\.\d+)?$/.test(value))))
        throw new Error('Неподдерживаемый параметр блока ' + i);
    }
    if (!interval(Number(p.delay ?? 0))) throw new Error('Проверьте задержку');
    if (mode_type[i] === 16) logicBlock(p, () => {});
    if (mode_type[i] === 15) eventBlock(p, () => {});
    return JSON.stringify(p);
  });
  return { events, group: {
    id: group.id, mode: group.mode, mode_type, mode_param,
    mode_name: mode_type.map(() => 'config'),
    mode_href: mode_type.map((type, i) => '#rewriter-0-' + type + ':id=' + i)
  } };
}

export function simulate(group, events = [], deferTimerSend = false) {
  checkGroup(group);
  checkEvents(events);
  const values = new Map(), commands = [], skipped = [];
  const inputs = new Map(), timers = [], pending = [];
  const ready = new Map(), history = new Map();
  let now = 0, index = 0, failed = false, budget, depth = 0;

  // pub_value_t replaces a pending value without moving its address.
  function publish(key, value) {
    while (ready.size === 64 && !ready.has(key)) sendBatch();
    ready.set(key, value);
  }
  function enqueue(delay, key, value) {
    if (!delay) return publish(key, value);
    if (pending.length >= 2048) throw new Error('Очередь заполнена');
    pending.push({ at: now + delay + 1, key, value });
  }
  group.mode.forEach((key, i) => {
    const type = group.mode_type[i];
    const p = parameters(group.mode_param[i]);
    if (!p || typeof p !== 'object' || Array.isArray(p)) throw new Error('Повреждён блок ' + i);
    const delay = Number(p.delay ?? 0);
    if (!localPorts(type, key, p) ||
        p.if_mode?.length || Number(p.publish_value) || !interval(delay)) {
      skipped.push(i);
      return;
    }
    // delaySend::test uses strictly greater than the deadline.
    const send = value => enqueue(delay, p.addr_out, value);
    const timer = type === 15 && eventBlock(p, send);
    if (timer) timers.push(timer);
    const shared = key === p.input2;
    const logic = type === 16 && logicBlock(p, send, shared);
    for (const port of logic && !shared ? [key, p.input2] : [key]) {
      if (!inputs.has(port)) inputs.set(port, []);
      inputs.get(port).push(value => {
        if (p.check != null && p.check !== '' && String(value) !== String(p.check)) return;
        if (p.val != null && p.val !== '') value = p.val;
        if (logic) logic(port === p.input2, value);
        else if (timer) timer.input(now, value);
        else send(type === 2 ? (String(value) === '255' ? 0 : 255) : value);
      });
    }
  });

  function receive(key, value) {
    if (--budget < 0) throw new Error('Слишком много событий. Проверьте обратные связи');
    values.set(key, value);
    if (value !== null) for (const process of inputs.get(key) || []) process(value);
  }
  function sendBatch() {
    if (++depth > 32) throw new Error('Слишком много вложенных отправок');
    for (let i = 0; i < 64 && ready.size; i++) {
      const [key, value] = ready.entries().next().value;
      ready.delete(key);
      // ModelSetLocalStart suppresses repeat deliveries in this pass.
      if (history.get(key) === String(value)) continue;
      history.delete(key);
      if (history.size === 6) history.delete(history.keys().next().value);
      history.set(key, String(value));
      if (commands.length >= 4096) throw new Error('Журнал заполнен. Сбросьте сценарий');
      commands.push([now, key, value]);
      receive(key, value);
    }
    depth--;
  }
  function flush() {
    while (ready.size) {
      sendBatch();
      history.clear();
    }
    history.clear();
  }
  function releaseDelayed() {
    // delaySendLoopStart visits only items present at the beginning of its pass.
    for (let i = 0, end = pending.length; i < end;) {
      if (pending[i].at > now) {
        i++;
        continue;
      }
      const [item] = pending.splice(i, 1);
      end--;
      publish(item.key, item.value);
    }
  }
  function next() {
    let at = events[index]?.[0] ?? Infinity;
    for (const timer of timers) at = Math.min(at, timer.due);
    for (const item of pending) at = Math.min(at, item.at);
    return at;
  }
  function advance(until) {
    if (failed || !validTime(until) || until < now) throw new Error('Сбросьте сценарий');
    budget = 8192;
    try {
      while (next() <= until) {
        now = next();
        releaseDelayed();
        const timerDue = deferTimerSend && timers.some(timer => timer.due === now);
        for (const timer of timers) timer.tick(now);
        // A local input can replace a timer publication before the queue drains.
        if (!timerDue || events[index]?.[0] !== now) flush();
        if (events[index]?.[0] === now) {
          const [, key, value] = events[index++];
          receive(key, value);
          flush();
        }
      }
      now = until;
    } catch (error) {
      failed = true;
      throw error;
    }
  }
  return { get now() { return now; }, values, commands, skipped, next, advance };
}
