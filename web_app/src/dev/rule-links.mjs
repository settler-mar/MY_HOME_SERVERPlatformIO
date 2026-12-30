import { ruleOutputs } from '../port-catalog.mjs';
import { heatingSignals } from './heating-settings.mjs';
import { portCatalog } from '../port-catalog.mjs';
import { catalogRuleId, catalogChannels } from '../signals.mjs';

function ruleParameters(group, i) {
  const raw = group.mode_param[i];
  return typeof raw === 'string' ? JSON.parse(raw || '{}') : raw;
}

function own(group, i) {
  return 'l' + catalogRuleId(group,i);
}

export function localOutputs(group, index) {
  const key = own(group, index);
  const type = Number(group.mode_type[index]);
  return ruleOutputs(key,type);
}

export function assignOutputs(group, index, params) {
  for (const [name, address] of Object.entries(localOutputs(group,index))) {
    if (!params[name] || params[name] === 'l') params[name] = address;
  }
  if (Number(group.mode_type[index]) !== 9) return;
  const key = own(group,index);
  const slots = catalogChannels(group,key,params.values?.length || 0);
  params.values_out = (params.values || []).map((_,i) => {
    const address = params.values_out?.[i];
    if (address && address !== 'l') return address;
    return key + '.ch_' + (slots ? slots[i] : i);
  });
}

function outputs(obj) {
  return [obj.addr_out,obj.out_left,obj.out_right,...(obj.values_out || [])];
}

export function commandOwners(group) {
  const used = new Set();
  group.mode.forEach((_,i) => {
    for (const key of outputs(ruleParameters(group,i))) if (key) used.add(key);
  });
  return used;
}

export function rulePorts(items, group, index) {
  const self = own(group, index);
  return portCatalog(items, [group]).concat(heatingSignals()).filter(p => p.key !== self && !String(p.key).startsWith(self + '.'))
    .map(p => ({ ...p, key: 'l' + p.code }));
}

export function normalizeRule(values) {
  for (const [columns, meaningful] of [
    [['if_v1','if_v2','if_mode'], ['if_v1','if_v2']],
    [['values','values_out','values_mode','values_method','values_method_fix_value'], ['values','values_out']]
  ]) {
    if (!Array.isArray(values[columns[0]])) continue;
    let length = values[columns[0]].length;
    while (length && !meaningful.some(key => String(values[key]?.[length - 1] ?? '') !== '')) length--;
    for (const name of columns) if (Array.isArray(values[name])) values[name].length = length;
  }
}

// Проверяем владельца каждого ребра. Обычный вход правила не принимает команду.
export function checkRule(group, index, previous, ports, thermostat) {
  const p = ruleParameters(group,index);
  const inputs = [group.mode[index],p.input2,p.temp_addr,...(p.values || []),...(p.if_v1 || []),...(p.if_v2 || [])];
  if (!group.mode[index]) return 'Выберите источник данных.';
  for (const name of ['if_v1','if_v2']) {
    if (p[name]?.some(value => value == null || value === '')) return 'Заполните оба операнда условия.';
  }
  for (const address of inputs) {
    if (!String(address).startsWith('lrewriter-')) continue;
    if (!ports.some(port => port.key === address)) return 'Проверьте источник ReSender. Нельзя выбрать собственный выход.';
  }
  const used = new Set();
  for (let i = 0; i < group.mode.length; i++) {
    if (i !== index) for (const key of outputs(ruleParameters(group,i))) used.add(key);
  }
  const before = outputs(previous);
  const local = localOutputs(group,index);
  const allowed = [local.addr_out, local.out_left, local.out_right];
  const self = own(group,index);
  const slots = Number(group.mode_type[index]) === 9 && catalogChannels(group,self,p.values?.length || 0);
  for (const [n,key] of outputs(p).entries()) {
    if (!key || key === 'l') continue;
    if (key === allowed[n] || (n >= 3 && Number(group.mode_type[index]) === 9 &&
        key === self + '.ch_' + (slots ? slots[n - 3] : n - 3))) continue;
    const port = ports.find(port => port.key === key && port.kind === 'command');
    if (!port && before[n] !== key) return 'Выберите доступный командный вход.';
    if (port && (used.has(key) || key === thermostat)) return 'Назначение уже используется. Выберите другой выход.';
    used.add(key);
  }
  if (Number(group.mode_type[index]) === 9) {
    for (let i = 0; i < group.mode.length; i++) {
      if (i === index) continue;
      const other = ruleParameters(group,i);
      for (const input of [group.mode[i],other.input2,other.temp_addr,...(other.values || []),
        ...(other.if_v1 || []),...(other.if_v2 || [])]) {
        if (!String(input).startsWith(self + '.ch_')) continue;
        const slot = Number(input.split('.ch_')[1]);
        const row = slots ? slots.indexOf(slot) : slot;
        if (row < 0 || !p.values?.[row] || previous.values?.[row] !== p.values[row])
          return 'Канал ' + input + ' используется в правиле № ' + i + '. Сначала измените связь.';
      }
    }
  }
  const stack = new Set(), done = new Set();
  function loop(i) {
    if (stack.has(i)) return true;
    if (done.has(i)) return false;
    stack.add(i);
    const rule = ruleParameters(group,i);
    const sources = [group.mode[i],rule.input2,rule.temp_addr,...(rule.values || []),...(rule.if_v1 || []),...(rule.if_v2 || [])];
    for (const key of sources) {
      if (!String(key).startsWith('lrewriter-')) continue;
      const parent = group.mode.findIndex((_,j) => own(group,j) === key.split('.')[0]);
      if (parent >= 0 && loop(parent)) return true;
    }
    stack.delete(i);
    done.add(i);
    return false;
  }
  if (loop(index)) return 'Связь создаёт цикл ReSender.';
}
