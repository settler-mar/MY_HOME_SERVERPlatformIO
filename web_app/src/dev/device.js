import { deviceSettings, resetSettings } from './device-settings.mjs';
import { legacySettings, clearForms, gpioFormValues, gpioKey, gpioSettings, saveGpio } from './settings-index.mjs';
import { localOutputs, assignOutputs, rulePorts, normalizeRule, checkRule, commandOwners } from './rule-links.mjs';
import { portsKey, readPorts, decodePorts, portValues } from './ports.mjs';
import { portCatalog } from '../port-catalog.mjs';

const valuesKey = 'my-home.dev.values';
const rulesKey = 'my-home.dev.rewriter-0';
let scenario = 'normal';
let socket;
let virtualRules;
let onRules;

// Храним только исходные данные стенда. Изменения из вкладки применяем при чтении.
const snapshots = new Map();

async function snapshot(path) {
  if (!['127.0.0.1', 'localhost', '[::1]'].includes(new URL(location.origin).hostname) ||
      scenario === 'offline' || (scenario === 'low' && path === '/values'))
    throw Error('Нет данных модели');
  let pending = snapshots.get(path);
  if (!pending) {
    pending = fetch(new URL(path,location.origin).href, { mode:'same-origin', redirect:'error' })
      .then(async response => {
        if (!response.ok) throw Error('HTTP ' + response.status);
        const data = JSON.parse(await response.text());
        if (path === '/values' && !Array.isArray(data)) throw Error('Неверный формат /values');
        return data;
      });
    snapshots.set(path,pending);
  }
  try {
    const data = await pending;
    if (snapshots.get(path) !== pending) throw Error('Модель изменилась');
    return structuredClone(data);
  } catch (error) {
    if (snapshots.get(path) === pending) snapshots.delete(path);
    throw error;
  }
}

async function currentValues() {
  return deviceValues(await snapshot('/values'));
}

export async function formValues(schema, values) {
  if (values.err || !schema.ports) return values;
  if (schema.url === '/rewriter-0') {
    values.rs_revision ??= 1;
    values.mode_name = values.mode.map(() => 'Configure');
  }
  if (schema.url.startsWith('/rewriter-0-') && values.id === 'new') {
    const source = schema.data.find(field => field.name === 'mode_source');
    Object.assign(source, { type:'signal', title:'Trigger input', preserve:true,
      kinds:['temperature','numeric','event','command'] });
  }
  const fields = [...(schema.data || []), ...Object.values(schema.types || {}).flat()];
  const needsSignals = field => field.type === 'signal' || field.data?.some(needsSignals);
  if (!fields.some(needsSignals)) return values;
  try {
    const items = await currentValues();
    const index = schema.url.startsWith('/rewriter-0-') && values.id !== 'new' ? Number(values.id) : -1;
    const ports = schema.url === '/termost' ? await signals(items) :
      rulePorts(items, await modelData('/rewriter-0'), index);
    return { ...values, ports };
  } catch {
    return { ...values, err:'Не удалось получить список сигналов.' };
  }
}

export function watchRules(listener) {
  onRules = listener;
}

export function selectDevice(group) {
  snapshots.clear();
  virtualRules = group && JSON.stringify(group);
}

// Старые правила используют номер строки. Его нельзя передать другому источнику.
function preservesPorts(before, after) {
  if (virtualRules) return true;
  const t = readPorts().termost;
  for (const key of [t.source, t.target, ...t.monitor]) {
    const match = /^lrewriter-0-(\d+):id=(\d+)/.exec(key);
    if (!match) continue;
    const id = match[0].slice(1);
    const row = group => group.mode_href?.findIndex(h => h.replace(/^\/?#/, '') === id) ?? Number(match[2]);
    const oldIndex = row(before), index = row(after);
    if (index < 0 || oldIndex < 0 || Number(after.mode_type[index]) !== Number(match[1]) ||
        before.mode[oldIndex] !== after.mode[index]) return false;
  }
  return true;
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
  if (!preservesPorts(before, after)) throw Error('Сначала измените привязку термостата.');
  storeGroup(after);
}

export function connected() {
  return socket?.readyState === WebSocket.OPEN;
}

export function setScenario(name) {
  snapshots.clear();
  scenario = name;
  if (name === 'offline') socket?.close();
}

export function reset() {
  virtualRules = null;
  sessionStorage.removeItem(valuesKey);
  resetSettings();
  clearForms();
  sessionStorage.removeItem(gpioKey);
  sessionStorage.removeItem(portsKey);
  sessionStorage.removeItem('my-home.dev.ports.v2');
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

function modelData(path) {
  return new Promise((resolve, reject) => {
    request(path, '', text => resolve(JSON.parse(text)), () => reject(Error('Нет данных модели'))).catch(reject);
  });
}

function modelPortKey(code, port) {
  if (port?.key != null) return port.key;
  // LocalAddress::makeAddress(29, 0, slot, 0, 7).
  if (code === 'gpio.0' || code === 'gpio.1') return (29 << 26) | (Number(code.slice(5)) << 14) | 7;
  return 'l' + code;
}

async function signals(items) {
  const groups = new Set();
  function collect(menu) {
    for (const entry of menu) {
      const match = /^\/?#(rewriter-\d+)$/.exec(entry.url);
      if (match) groups.add(match[1]);
      if (entry.items) collect(entry.items);
    }
  }
  collect(await modelData('/nav.json'));
  for (const item of items) {
    const match = /^(?:\/?#|l)?(rewriter-\d+)-/.exec(item.href || item.code);
    if (match) groups.add(match[1]);
  }
  const rules = [];
  for (const id of groups) rules.push(await modelData('/' + id));
  const busy = new Set(rules.flatMap(rule => [...commandOwners(rule)]));
  return portCatalog(items, rules, modelPortKey).filter(p => p.code !== 'termost.temp').map(p => busy.has('l' + p.code) ? { ...p, busy:true } : p);
}

// Перестраиваем каналы из данных вкладки. Повторный запрос /values не нужен.
function applyLinkChannels(items) {
  const link = deviceSettings('/my_home_link');
  if (!link.channels) return items;
  const byCode = new Map(link.channels.map(c => [c.address.slice(1),c]));
  const kept = items.filter(item => item.port?.route !== 'Link' || byCode.has(item.code));
  const codes = new Set(kept.flatMap(item => item.data || [item]).map(item => item.code));
  for (const [code,c] of byCode) {
    const item = kept.find(v => v.port?.route === 'Link' && v.code === code);
    if (!item && codes.has(code)) continue;
    const kind = c.direction ? 'command' : ['numeric','temperature','event'][c.value_type];
    const port = { key:'link:'+c.peer+':'+c.channel_id, kind, route:'Link' };
    const type = c.direction ? 'out.didgi' : kind==='event' ? 'in.didgi' : 'in.text';
    if (item) Object.assign(item,{port,type});
    else kept.push({code,port,type,title:c.peer_text+' · '+c.channel_id,href:'/#my_home_link',val:0});
  }
  return kept;
}

function deviceValues(items) {
  if (scenario === 'no-values') return [];
  if (scenario === 'many-values') {
    items.push({ title: 'Controller inputs', href: '/#gpio', data: [
      { code: 'demo.online.0', type: 'in.digital', val: 0 },
      { code: 'demo.temperature', type: 'in.analog', val: '' }
    ] });
    for (let i = 0; i < 500; i++) {
      items.push({ title: 'Датчик ' + i + (i ? '' : ' · ' + 'АБВ'.repeat(24)), code: 'demo.' + i, type: 'in.int', val: i });
    }
  }
  const gpio = gpioSettings();
  const bus = deviceSettings('/my_485');
  items = applyLinkChannels(items);
  for (const field of items.flatMap(item => item.data || [item])) {
    if (field.code === 'my_485.device_count') field.val = bus.device_count;
    if (field.code === 'my_485.mode') field.val = bus.mode_text;
    if (field.code === 'my_485.status') field.val = bus.status_message;
    if (/^counter-(18|23)\.reacalc$/.test(field.code))
      field.val = deviceSettings('/'+field.code.split('.')[0]).reacalc;
    if (/^gpio\.[014]$/.test(field.code)) {
      const input = gpio['role' + field.code.slice(5)];
      field.type = input ? 'in.didgi' : 'out.didgi';
      field.port.kind = input ? 'event' : 'command';
    }
  }
  items.unshift({ title: 'Test relay', type: 'out.didgi', code: 'demo.relay', val: 0 });
  const values = { ...overrides(), ip: '127.0.0.1', wifi: 'MY_HOME Demo' };
  for (const item of items) {
    for (const field of item.data || [item]) {
      if (Object.hasOwn(values, field.code)) field.val = values[field.code];
    }
  }
  const thermostat = items.find(item => item.code === 'termost.temp');
  if (thermostat) {
    const source = readPorts().termost.source;
    const rules = virtualRules || sessionStorage.getItem(rulesKey);
    const port = rules && String(source).startsWith('lrewriter-') ?
      portCatalog(items, [JSON.parse(rules)], modelPortKey).find(p => p.key === source) :
      items.flatMap(i => i.data || [i]).find(p => p.port?.key === source ||
        (p.port?.key == null && 'l' + p.code === source));
    const unit = port?.unit || port?.units || (port?.port?.kind === 'temperature' ? '°C' : '');
    thermostat.val = port?.val != null ? String(port.val) + (unit ? ' ' + unit : '') : '—';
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

function staleRule(params, block) {
  return params.has('rs_revision') && (params.getAll('rs_revision').length !== 1 ||
    params.get('rs_revision') !== String(block.rs_revision ?? 1));
}

function ruleData(raw) {
  return typeof raw === 'string' ? JSON.parse(raw || '{}') : raw;
}

function keepLinkedResults(block) {
  const t = readPorts().termost;
  const used = new Set([...block.mode, t.source, t.target, ...t.monitor]);
  const params = block.mode_param.map(ruleData);
  for (const p of params)
    for (const source of [p.input2,p.temp_addr,...(p.values || []),...(p.if_v1 || []),...(p.if_v2 || [])])
      used.add(source);
  for (const [i,p] of params.entries()) {
    if (!used.has('l' + block.mode_href[i].replace(/^\/?#/, ''))) continue;
    p.publish_value = 1;
    block.mode_param[i] = typeof block.mode_param[i] === 'string' ? JSON.stringify(p) : p;
  }
}

async function prepareRuleTable(before, rules) {
  if (rules.mode.length > 64 || rules.mode.length < before.mode.length ||
      before.mode_type.some((type,i) => Number(type) !== rules.mode_type[i]))
    return 'Сохраните номера и типы существующих правил.';
  let items;
  try { items = await currentValues(); }
  catch { return 'Не удалось проверить адреса.'; }
  const owner = portCatalog(items, [], modelPortKey).find(p => p.key === readPorts().termost.output);
  const changed = [];
  for (const [i, raw] of rules.mode_param.entries()) {
    if (rules.mode[i] === before.mode[i] && raw === before.mode_param[i]) continue;
    const params = ruleData(raw);
    normalizeRule(params);
    assignOutputs(rules,i,params);
    rules.mode_param[i] = JSON.stringify(params);
    changed.push(i);
  }
  for (const i of changed) {
    const previous = ruleData(before.mode_param[i]) || {};
    const ports = rulePorts(items, rules, i);
    const error = checkRule(rules,i,previous,ports,owner && 'l' + owner.code);
    if (error) return 'Правило № ' + i + '. ' + error;
  }
  if (changed.length) keepLinkedResults(rules);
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
      const data = ruleData(mode_param[i]);
      if (!validRule(type, data)) return null;
      for (const name of ['values','values_out','if_v1','if_v2','if_mode'])
        if (name in data && !Array.isArray(data[name])) return null;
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
  if (path === '/gpio') {
    const state = readPorts();
    if (!body) return reply(gpioFormValues(overrides()));
    if (scenario !== 'normal' || virtualRules) return errCb?.(409, 'Read only');
    return reply(saveGpio(body, state, await modelData('/rewriter-0')));
  }
  if (!body || (scenario === 'normal' && !virtualRules)) {
    const settings = deviceSettings(path, body, target.search);
    if (settings) return reply(settings);
    if (path === '/config-ethernet') return reply(legacySettings(path,body));
    if (body && !['/rewriter-0','/termost','/config-mqtt','/bme280'].includes(path)) {
      const saved = legacySettings(path, body);
      if (saved) return reply(saved);
    }
  }
  if (['/config-mqtt','/bme280','/termost'].includes(path)) {
    if (path === '/termost' && ['low','no-values'].includes(scenario)) return reply({ err: 'Нет данных модели' });
    let result;
    try {
      let readings;
      if (path === '/bme280' && !body) {
        const live = overrides();
        readings = (await snapshot('/bme280')).map(({title,code,val,unit}) => {
          const value = Number(live[code] ?? val);
          return { title, code, value:Number.isFinite(value) ? String(value) : '—', unit };
        });
      }
      let data = readPorts();
      if (body) {
        if (scenario !== 'normal' || virtualRules) return errCb?.(409, 'Read only');
        const posted = new URLSearchParams(body).getAll('ports_revision');
        if (posted.length !== 1 || posted[0] !== String(data.revision)) return errCb?.(409, 'Stale form');
        const ports = path === '/termost' ? await signals(await currentValues()) : [];
        data = decodePorts(path, body, data, ports);
        data.revision++;
        sessionStorage.setItem(portsKey, JSON.stringify(data));
      }
      result = portValues(path, data, readings);
    } catch (error) {
      return reply({ err: error.message });
    }
    return reply(body ? { ports_revision: result.ports_revision, msg: 'Настройки сохранены в этой вкладке' } : result);
  }
  const ruleSchema = /^\/pages\/rewriter-0-(\d+)\.json$/.exec(path);
  if (ruleSchema) {
    const schema = require('./rule-pages').rulePage(ruleSchema[1]);
    return schema ? reply(schema) : errCb?.(404, 'Unknown type');
  }
  const single = /^\/rewriter-0-(\d+)$/.exec(path);
  if (!single && path.startsWith('/rewriter-0-')) return errCb?.(400, 'Invalid rule address');
  if (single) {
    if (scenario !== 'normal') return errCb?.(scenario === 'low' ? 503 : 409, 'Read only');
    const params = new URLSearchParams(body || target.search);
    const validNumber = text => /^\d{1,3}$/.test(text) && Number(text) <= 255;
    const create = params.get('id') === 'new';
    if ((!create && !validNumber(params.get('id'))) || !validNumber(single[1])) return errCb?.(400, 'Invalid rule address');
    let id = Number(params.get('id'));
    const type = Number(single[1]);
    const block = await new Promise(resolve => request('/rewriter-0', '', text => resolve(JSON.parse(text)), () => resolve(null)));
    if (create && block && type >= 1 && type <= 16) {
      id = block.mode.length;
      if (id >= 64 || virtualRules || 'rs_next' in block) return reply({ err:'Добавление недоступно в этой модели.' });
      block.mode.push('');
      block.mode_type.push(type);
      block.mode_param.push('{}');
      block.mode_href.push('#rewriter-0-' + type + ':id=' + id);
      block.mode_name.push('config');
    }
    if (!block || Number(block.mode_type[id]) !== type)
      return body ? errCb?.(409, 'Changed') : reply({err:'Правило изменилось. Откройте список ReSender.'});
    if (body && staleRule(params,block)) return errCb?.(409, 'Changed');
    const editing = params.has('mode_source');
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
      const previous = structuredClone(values);
      const conditions = ['if_v1','if_mode','if_v2'];
      const clear = params.has('clear_conditions');
      if (params.has('clear_conditions[]') || (clear && (params.getAll('clear_conditions').length !== 1 ||
          params.get('clear_conditions') !== '1' || !values.if_v1?.length ||
          conditions.some(key => params.has(key) || params.has(key+'[]')))))
        return errCb?.(400, 'Invalid condition reset');
      for (const key of conditions) if (clear || values[key] == null) values[key] = [];
      if (editing) block.mode[id] = params.get('mode_source');
      for (const key of new Set(params.keys())) {
        if (key === 'mode_source' || key === 'rs_revision' || key === 'clear_conditions') continue;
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
        if (key !== name) values[name] = params.getAll(key).map((v, i) => {
          if (name === 'if_v1' || name === 'if_v2')
            return /^[+-]?(?:\d+\.?\d*|\.\d+)$/.test(v) ? Number(v) : v;
          return number(values[name]?.[i]) && v !== '' && Number.isFinite(Number(v)) ? Number(v) : v;
        });
        else values[name] = number(values[name]) ? Number(params.get(key)) : params.get(key);
      }
      if (editing) {
        normalizeRule(values);
        assignOutputs(block,id,values);
      }
      if (!validRule(type, values)) return errCb?.(400, 'Invalid parameters');
      if (type === 11) delete values.preset;
      block.mode_param[id] = typeof raw === 'string' ? JSON.stringify(values) : values;
      if (editing) {
        let items;
        try { items = await currentValues(); }
        catch { return reply({ err:'Не удалось проверить адреса.' }); }
        const ports = rulePorts(items, block, id);
        const owner = portCatalog(items, [], modelPortKey).find(p => p.key === readPorts().termost.output);
        const error = checkRule(block,id,previous,ports,owner && 'l' + owner.code);
        if (error) return reply({err:error});
        keepLinkedResults(block);
        block.rs_revision = (block.rs_revision ?? 1) + 1;
      }
      storeGroup(block);
      if (editing) return reply({ rs_revision:block.rs_revision, msg:'Правило сохранено в этой вкладке', ...(create ? { openRule:block.mode_href[id] } : {}) });
    }
    return reply({ ...values, rs_revision:block.rs_revision ?? 1, type, id:create ? 'new' : id, localOutputs:localOutputs(block,id), mode_source:block.mode[id],
      if:values.if_v1 || [], back:'Back to rules', href:'#rewriter-0' });
  }
  if (path === '/rewriter-0') {
    const params = new URLSearchParams(body);
    if (params.has('id')) {
      if (scenario !== 'normal') return errCb?.(409, 'Read only');
      const rules = readRules(params);
      if (!rules) return errCb?.(400, 'Invalid rule list');
      if (!virtualRules && sessionStorage.getItem(portsKey)) {
        const before = await modelData('/rewriter-0');
        if (!preservesPorts(before, rules)) return reply({ err: 'Сначала измените привязку термостата.' });
      }
      if (params.has('rs_revision')) {
        const before = await modelData('/rewriter-0');
        if (staleRule(params,before) || virtualRules || 'rs_next' in before) return errCb?.(409, 'Changed');
        const error = await prepareRuleTable(before, rules);
        if (error) return reply({ err:error });
        rules.rs_revision = (before.rs_revision ?? 1) + 1;
      }
      storeGroup(rules);
      return reply({ ...rules, refresh:true, msg: 'Настройки сохранены в этой вкладке' });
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
  if (path === '/config') return reply({ name: 'MY_HOME Demo', mac:'02:00:00:00:00:01', ip: '127.0.0.1', network: [], network_pass: [], ...legacySettings(path) });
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
      network: 'connected', mqtt: readPorts().mqtt ? 'enabled' : 'disabled', uptime: '19541 s', heap: '81920',
      chip_model: 'ESP32', chip_cores: 2,
      internal_heap_total: 262144, internal_heap_min: 61440,
      internal_heap_largest: 32768, loop_processing_us: 108, loop_main_us: 240
    });
  }

  if (!['127.0.0.1', 'localhost', '[::1]'].includes(target.hostname))
    return errCb?.(403, 'Local fixtures only');
  if (['/values','/nav.json','/rewriter-0'].includes(path)) {
    try {
      const data = path === '/values' ? await currentValues() : await snapshot(path);
      return reply(data);
    } catch { return errCb?.(0, 'network'); }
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
  const saved = legacySettings(path);
  if (saved) {
    const settings = { ...JSON.parse(text), ...saved };
    if (path === '/ha_discovery') settings.mqtt_connected = readPorts().mqtt;
    if (path === '/ws-didgi') {
      for (const name of ['val_addr','msg_addr','dot_addr','addr_color_mode','color_addr','addr_br']) {
        if (settings[name]?.startsWith('m/')) settings[name] = '';
      }
    }
    if (path === '/ina3221') {
      settings.ch_i_d ??= [0,0,0];
      settings.min_time_change ??= 3600;
      settings.min_balance_current ??= 0.2;
      settings.min_balance_time ??= 5;
      settings.power_addr ??= '';
    }
    if (path === '/ina3221' || path === '/fpm') {
      for (const name of Object.keys(settings)) {
        if (name.startsWith('addr_') && !['addr_fan','addr_changer'].includes(name)) delete settings[name];
      }
    }
    return reply(settings);
  }
  return callback(text);
}
