const valuesKey = 'my-home.dev.values';
const rulesKey = 'my-home.dev.rewriter-0';
let scenario = 'normal';
let socket;

export function connected() {
  return socket?.readyState === WebSocket.OPEN;
}

export function setScenario(name) {
  scenario = name;
  if (name === 'offline') socket?.close();
}

export function reset() {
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
  items.unshift({ title: 'Тестовое реле', type: 'out.didgi', code: 'demo.relay', val: 0 });
  const values = { ...overrides(), ip: '127.0.0.1', wifi: 'MY_HOME Demo' };
  for (const item of items) {
    for (const field of item.data || [item]) {
      if (Object.hasOwn(values, field.code)) field.val = values[field.code];
    }
  }
  return items;
}

function saveRules(params) {
  const column = key => params.getAll(params.has(key + '[]') ? key + '[]' : key);
  const mode = column('mode');
  const mode_param = column('mode_param');
  // The form appends empty rows for new rules.
  while (mode.length && !mode[mode.length - 1] && !mode_param[mode.length - 1]) mode.pop();
  const mode_type = column('mode_type').slice(0, mode.length).map(Number);
  const rules = {
    id: 'rewriter-0', mode, mode_type,
    mode_param: mode_param.slice(0, mode.length),
    mode_name: mode.map(() => 'config'),
    mode_href: mode_type.map((type, i) => '#rewriter-0-' + type + ':id=' + i)
  };
  sessionStorage.setItem(rulesKey, JSON.stringify(rules));
  return rules;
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
  const single = /^\/rewriter-0-(\d+)$/.exec(path);
  if (single) {
    if (scenario !== 'normal') return errCb?.(scenario === 'low' ? 503 : 409, 'Read only');
    const params = new URLSearchParams(body || target.search);
    const id = Number(params.get('id'));
    const type = Number(single[1]);
    const block = await new Promise(resolve => request('/rewriter-0', '', text => resolve(JSON.parse(text)), () => resolve(null)));
    if (!block || !params.has('id') || block.mode_type[id] !== type) return errCb?.(409, 'Changed');
    const values = JSON.parse(block.mode_param[id]);
    if (params.has('type')) {
      if (Number(params.get('type')) !== type || scenario !== 'normal') return errCb?.(409, 'Changed');
      for (const key of new Set(params.keys())) {
        if (key === 'type' || key === 'id') continue;
        const name = key.replace(/\[\]$/, '');
        if (!/^[a-z][a-z0-9_]*$/.test(name)) return errCb?.(400, 'Invalid field');
        const number = value => typeof value === 'number' || ['delay', 'publish_value'].includes(name);
        if (key !== name) values[name] = params.getAll(key).map((v, i) => number(values[name]?.[i]) ? Number(v) : v);
        else values[name] = number(values[name]) ? Number(params.get(key)) : params.get(key);
      }
      if (type === 11) delete values.preset;
      block.mode_param[id] = JSON.stringify(values);
      sessionStorage.setItem(rulesKey, JSON.stringify(block));
    }
    return reply({ ...values, type, id, href: '#rewriter-0' });
  }
  if (path === '/rewriter-0') {
    const params = new URLSearchParams(body);
    if (params.has('id'))
      return reply({ ...saveRules(params), msg: 'Настройки сохранены в этой вкладке' });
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
    const saved = sessionStorage.getItem(rulesKey);
    if (saved) return callback(saved);
  } else if (body) {
    return reply({ msg: 'Запись этой формы в деморежиме недоступна' });
  }
  if (path === '/config') return reply({ name: 'MY_HOME Demo', ip: '127.0.0.1', network: [], network_pass: [] });
  if (path === '/wifi.json') return reply({ networks: [] });
  if (path === '/info') {
    const info = { version: '3.9.0', config_name: 'demo', run_time: 19541640 };
    if (scenario === 'low')
      return reply({ ...info, http_low_memory: true, dma_heap_free: 1536, dma_heap_min: 1024, dma_heap_largest: 512 });
    return reply({
      ...info, name: 'MY_HOME Demo', fs_name: 'LittleFS',
      dma_heap_total: 196608, dma_heap_free: 61440, dma_heap_min: 40960, dma_heap_largest: 32768,
      loop_core0_stack_min: 3072, loop_core1_stack_min: 4096
    });
  }
  if (path === '/status') {
    return reply({
      network: 'connected', mqtt: 'disabled', uptime: '19541 s', heap: '81920',
      chip_model: 'ESP32', chip_cores: 2, cpu_percent: [0, 27],
      internal_heap_total: 262144, internal_heap_free: 81920, internal_heap_min: 61440,
      internal_heap_largest: 32768, loop_processing_us: 108, loop_main_us: 240
    });
  }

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
