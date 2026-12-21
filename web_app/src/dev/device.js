const valuesKey = 'my-home.dev.values';
const rulesKey = 'my-home.dev.rewriter-0';
let scenario = 'normal';
let socket;
let virtualRules;
let onRules;

export function watchRules(listener) {
  onRules = listener;
}

export function selectDevice(group) {
  virtualRules = group && JSON.stringify(group);
}

function storeGroup(group) {
  const data = JSON.stringify(group);
  if (virtualRules) virtualRules = data;
  else sessionStorage.setItem(rulesKey, data);
  onRules?.(group);
}

export async function applyCopy(before, after) {
  if (scenario !== 'normal' || before?.id !== 'rewriter-0' || after?.id !== before.id)
    throw new Error('Запись доступна только в штатной модели');
  const previous = virtualRules || sessionStorage.getItem(rulesKey);
  const current = previous || await new Promise((resolve, reject) =>
    request('/rewriter-0', '', resolve, () => reject(new Error('Модель недоступна'))));
  if (scenario !== 'normal' || previous !== (virtualRules || sessionStorage.getItem(rulesKey)) ||
      JSON.stringify(JSON.parse(current)) !== JSON.stringify(before))
    throw new Error('Конфигурация изменилась. Обновите схему');
  storeGroup(after);
}

export function connected() {
  return socket?.readyState === WebSocket.OPEN;
}

export function setScenario(name) {
  scenario = name;
  if (name === 'offline') socket?.close();
}

export function reset() {
  virtualRules = null;
  sessionStorage.removeItem(valuesKey);
  sessionStorage.removeItem(rulesKey);
  setScenario('normal');
}

function overrides() {
  return JSON.parse(sessionStorage.getItem(valuesKey) || '{}');
}

export function openSocket() {
  socket?.close();
  socket = {
    readyState: WebSocket.CONNECTING,
    close() {
      if (this.readyState === WebSocket.CLOSED) return;
      this.readyState = WebSocket.CLOSED;
      setTimeout(() => this.onclose?.(), 0);
    },
    send(message) {
      if (this.readyState !== WebSocket.OPEN) throw new Error('Socket closed');
      if (message.startsWith('?rs ')) {
        if (scenario === 'legacy') return;
        if (message === '?rs stop') {
          this.trace = null;
          return;
        }
        const reply = { state: 'active' };
        if (message.startsWith('?rs start ')) {
          this.trace = { id: message.slice(10), start: Date.now() };
        } else if (this.trace) {
          const age = Date.now() - this.trace.start;
          if (age >= 30000) reply.state = 'stopped';
          else Object.assign(reply, {
            id: this.trace.id, age, input: '0', checks: [[0, '<', 5, true]],
            result: 'delay', delay: 15000, address: 'ldemo.out', value: '1', demo: true
          });
        } else reply.state = 'stopped';
        setTimeout(() => {
          if (this.readyState === WebSocket.OPEN) this.onmessage?.({ data: '!rs ' + JSON.stringify(reply) });
        }, 0);
        return;
      }
      const split = message.indexOf('#');
      if (split < 1) return;
      const code = message.slice(0, split);
      const values = overrides();
      values[code] = message.slice(split + 1);
      sessionStorage.setItem(valuesKey, JSON.stringify(values));
      setTimeout(() => {
        if (this.readyState === WebSocket.OPEN) this.onmessage?.({ data: message });
      }, 0);
    }
  };
  const current = socket;
  setTimeout(() => {
    if (current.readyState !== WebSocket.CONNECTING) return;
    if (scenario === 'offline') return current.close();
    current.readyState = WebSocket.OPEN;
    current.onopen?.();
  }, 0);
  return current;
}

function deviceValues(items) {
  if (scenario === 'no-values') return [];
  if (scenario === 'many-values') {
    items.push({ title: 'Входы контроллера', href: '/#gpio', data: [
      { code: 'demo.online.0', type: 'in.digital', val: 0 },
      { code: 'demo.temperature', type: 'in.analog', val: '' }
    ] });
    for (let i = 0; i < 500; i++) {
      items.push({ title: 'Датчик ' + i + (i ? '' : ' · ' + 'АБВ'.repeat(24)), code: 'demo.' + i, type: 'in.int', val: i });
    }
  }
  items.unshift({ title: 'Тестовое реле', type: 'out.didgi', code: 'demo.relay', val: 0 });
  const values = { ...overrides(), ip: '127.0.0.1', wifi: 'MY_HOME Demo' };
  for (const item of items) {
    for (const field of item.data || [item]) {
      if (Object.hasOwn(values, field.code)) field.val = values[field.code];
    }
  }
  return items;
}

function validRule(type, values) {
  if (!values || typeof values !== 'object' || Array.isArray(values)) return false;
  if (type !== 15 && type !== 16) return true;
  if (['if_v1', 'if_v2', 'if_mode'].every(key => Array.isArray(values[key]) && values[key].length > 10)) return false;
  const { operation = 0, input2 = '', interval_ms = 1000, low = 0, high = 1 } = values;
  if (!Number.isInteger(operation) || operation < 0 || operation > (type === 15 ? 8 : 7)) return false;
  if (type === 16) return typeof input2 === 'string' && (!input2 || /^[lm][^\x00-\x20]+$/.test(input2));
  return Number.isInteger(interval_ms) && interval_ms >= 0 && interval_ms <= 2147483647 &&
    [low, high, Math.fround(low), Math.fround(high)].every(Number.isFinite) &&
    Math.fround(low) < Math.fround(high);
}

function readRules(params) {
  const column = key => [...params].filter(([name]) => name === key || name === key + '[]').map(([, value]) => value);
  const mode = column('mode');
  const mode_param = column('mode_param');
  const types = column('mode_type');
  if (mode.length !== mode_param.length || mode.length !== types.length || mode.length > 255 ||
      types.some(value => !/^\d*$/.test(value))) return null;
  // The form appends empty rows for new rules.
  while (mode.length && !mode[mode.length - 1] && !mode_param[mode.length - 1]) mode.pop();
  const mode_type = types.slice(0, mode.length).map(Number);
  for (const [i, type] of mode_type.entries()) {
    if (type < 1 || type > 16) return null;
    try {
      if (!validRule(type, JSON.parse(mode_param[i] || '{}'))) return null;
    } catch { return null; }
  }
  return {
    id: 'rewriter-0', mode, mode_type,
    mode_param: mode_param.slice(0, mode.length),
    mode_name: mode.map(() => 'config'),
    mode_href: mode_type.map((type, i) => '#rewriter-0-' + type + ':id=' + i)
  };
}

export async function request(url, body, callback, errCb) {
  await Promise.resolve();
  let target;
  try {
    target = new URL(url, location.origin);
  } catch {
    return errCb?.(400, 'Invalid URL');
  }
  if (target.origin !== location.origin || target.protocol !== location.protocol)
    return errCb?.(403, 'External URL');
  if (scenario === 'offline') return errCb?.(0, 'network');

  const path = target.pathname;
  if (scenario === 'low' && ['/values', '/rewriter-0', '/status'].includes(path))
    return errCb?.(503, '{"error":"low_memory"}');
  const reply = data => callback(JSON.stringify(data));
  if (path === '/pages/rewriter-0-15.json' || path === '/pages/rewriter-0-16.json') {
    const binary = path.endsWith('-16.json');
    const page = binary ? require('../../../data/pages_base/rw/logic.json') : require('../../../data/pages_base/rw/event.json');
    return reply({ ...page, title: binary ? 'Логика' : 'Событие', url: binary ? '/rewriter-0-16' : '/rewriter-0-15',
      data: [...require('../../../data/pages_base/rw/data.json'), ...page.data] });
  }
  const single = /^\/rewriter-0-(\d+)$/.exec(path);
  if (!single && path.startsWith('/rewriter-0-')) return errCb?.(400, 'Invalid rule address');
  if (single) {
    if (scenario !== 'normal') return errCb?.(scenario === 'low' ? 503 : 409, 'Read only');
    const params = new URLSearchParams(body || target.search);
    const validNumber = text => /^\d{1,3}$/.test(text) && Number(text) <= 255;
    if (!validNumber(params.get('id')) || !validNumber(single[1])) return errCb?.(400, 'Invalid rule address');
    const id = Number(params.get('id'));
    const type = Number(single[1]);
    const block = await new Promise(resolve => request('/rewriter-0', '', text => resolve(JSON.parse(text)), () => resolve(null)));
    if (!block || Number(block.mode_type[id]) !== type) return errCb?.(409, 'Changed');
    const raw = block.mode_param[id];
    let values;
    try {
      values = typeof raw === 'string' ? JSON.parse(raw || '{}') : raw;
      if (!values || typeof values !== 'object' || Array.isArray(values)) throw Error();
    } catch { return errCb?.(400, 'Invalid parameters'); }
    if (type === 16) values.operation ??= 0;
    if (type === 15) {
      values.operation ??= 0;
      values.interval_ms ??= 1000;
      values.low ??= 0;
      values.high ??= 1;
    }
    if (params.has('type')) {
      if (params.get('type') !== single[1] || scenario !== 'normal') return errCb?.(409, 'Changed');
      for (const key of new Set(params.keys())) {
        if (['type', 'id', 'href', 'back', 'plain'].includes(key)) continue;
        const name = key.replace(/\[\]$/, '');
        if (!/^[a-z][a-z0-9_]*$/.test(name)) return errCb?.(400, 'Invalid field');
        if ((type === 15 || type === 16) && (['operation', 'interval_ms'].includes(name) ||
            (type === 15 && ['low', 'high'].includes(name)))) {
          for (const text of params.getAll(key)) {
            const value = Number(text);
            if (!/^\s*[+-]?(?:\d+\.?\d*|\.\d+)(?:[eE][+-]?\d+)?$/.test(text) || !Number.isFinite(value) ||
                (['operation', 'interval_ms'].includes(name) && (!Number.isInteger(value) || value < 0 || value > 2147483647)))
              return errCb?.(400, 'Invalid event parameter');
            values[name] = value;
          }
          continue;
        }
        const number = value => typeof value === 'number' || ['delay', 'publish_value'].includes(name);
        if (key !== name) values[name] = params.getAll(key).map((v, i) => number(values[name]?.[i]) ? Number(v) : v);
        else values[name] = number(values[name]) ? Number(params.get(key)) : params.get(key);
      }
      if (!validRule(type, values)) return errCb?.(400, 'Invalid parameters');
      if (type === 11) delete values.preset;
      block.mode_param[id] = typeof raw === 'string' ? JSON.stringify(values) : values;
      storeGroup(block);
    }
    return reply({ ...values, type, id, href: '#rewriter-0' });
  }
  if (path === '/rewriter-0') {
    const params = new URLSearchParams(body);
    if (params.has('id')) {
      if (scenario !== 'normal') return errCb?.(409, 'Read only');
      const rules = readRules(params);
      if (!rules) return errCb?.(400, 'Invalid rule list');
      storeGroup(rules);
      return reply({ ...rules, msg: 'Настройки сохранены в этой вкладке' });
    }
    if (['#diagrams', '#signals'].includes(location.hash) && ['branches', 'chain', 'empty'].includes(scenario)) {
      const pairs = scenario === 'branches' ? [
        ['ldemo.relay', 'lstart'], ['lstart', 'lbranch'], ['lbranch', 'lresult'],
        ['lstart', 'lresult'], ['lresult', 'lbranch'], ['lloop', 'lloop'],
        ['lunknown_' + 'long_name_'.repeat(8), 'lmissing']
      ] : Array.from({ length: scenario === 'chain' ? 1000 : 0 }, (_, i) => ['lx' + i, 'lx' + (i + 1)]);
      return reply({
        id: 'rewriter-0', mode: pairs.map(pair => pair[0]),
        mode_type: pairs.map((_, i) => scenario === 'branches' && i === 6 ? 999 : 1),
        mode_param: pairs.map(pair => ({ addr_out: pair[1], check: 0 }))
      });
    }
    const saved = virtualRules || sessionStorage.getItem(rulesKey);
    if (saved) return callback(saved);
  } else if (body) {
    return reply({ msg: 'Запись этой формы в деморежиме недоступна' });
  }
  if (path === '/config') return reply({ name: 'MY_HOME Demo', ip: '127.0.0.1', network: [], network_pass: [] });
  if (path === '/wifi.json') return reply({ networks: [] });
  if (path === '/info') {
    const info = { version: '3.9.0', config_name: 'demo', run_time: 19541640 };
    if (scenario === 'legacy') return reply({ version: '3.8.7', run_time: 19541640 });
    if (scenario === 'low')
      return reply({ ...info, http_low_memory: true, dma_heap_free: 1536, dma_heap_min: 1024, dma_heap_largest: 512 });
    return reply({
      ...info, name: 'MY_HOME Demo', ssid: 'demo', rssi: '-54', fs_name: 'LittleFS',
      dma_heap_total: 196608, dma_heap_free: 61440, dma_heap_min: 40960, dma_heap_largest: 32768,
      loop_core0_stack_min: 3072, loop_core1_stack_min: 4096
    });
  }
  if (path === '/status') {
    if (scenario === 'legacy')
      return reply({ network: 'connected', mqtt: 'disabled', heap: '32768', reset_reason: 'Power on' });
    const tick = Math.floor(Date.now() / 5000);
    return reply({
      ...(scenario === 'psram' ? {
        psram_total: 4194304, psram_free: 3145728, psram_min: 2097152, psram_largest: 1048576,
        cpu_percent: [tick * 17 % 88, tick * 7 % 60], internal_heap_free: 81920 + tick % 5 * 1024
      } : { cpu_percent: [0, 27], internal_heap_free: 81920 }),
      storage: [1966080, 655360, 3, 750, 15, 3341, 41, [8,8,128,0,0,0,16],
        [6,4,960,2,0,0,8], [4,1,300,3,0,0,1], [7,7,4100,0,0,0,0], [0,0,0,0,0,0,0]],
      reset_reason: '1', brownout_reset: 'no',
      network: 'connected', mqtt: 'disabled', uptime: '19541 s', heap: '81920',
      chip_model: 'ESP32', chip_cores: 2,
      internal_heap_total: 262144, internal_heap_min: 61440,
      internal_heap_largest: 32768, loop_processing_us: 108, loop_main_us: 240
    });
  }

  if (!['127.0.0.1', 'localhost', '[::1]'].includes(target.hostname))
    return errCb?.(403, 'Local fixtures only');
  let response, text;
  try {
    response = await fetch(target.href, { mode: 'same-origin', redirect: 'error' });
    text = await response.text();
  } catch {
    return errCb?.(0, 'network');
  }
  if (scenario === 'offline') return errCb?.(0, 'network');
  if (!response.ok) return errCb?.(response.status, text);
  if (path === '/values') return reply(deviceValues(JSON.parse(text)));
  return callback(text);
}
