import { buildCatalog, ruleOutputs } from './signals.mjs';
export { ruleOutputs };

export const ruleTitles = [
  '', 'Pass-through', 'Inversion', 'Range mapping', 'Trigger',
  'Fade', 'Formula', 'Value mapping', 'Pulse sequence',
  'Change detection', 'Arithmetic', 'NTC', 'TDS',
  'Moving average', 'Trimmed mean', 'Event', 'Logic'
];

function resultName(rule, suffix) {
  const number = rule.id.split('=')[1];
  const part = { left:'Left operand', right:'Right operand', val:'Result', r:'Resistance' }[suffix];
  const channel = suffix?.startsWith('ch_') ? 'Channel ' + suffix.slice(3) : '';
  const name = ruleTitles[rule.type] || 'Result';
  const reading = rule.type === 11 ? (suffix === 'u' ? 'Sensor resistance' : 'Temperature') : '';
  return [name + ' #' + number, part || channel || reading || (suffix === 'u' ? 'Sensor reading' : '')].filter(Boolean).join(' · ');
}

export function portCatalog(values, rules, keyFor, savedOutputs) {
  const { nodes, routes } = buildCatalog({ values, rules });
  const owners = new Map(routes.map(rule => [rule.id, rule]));
  const metadata = new Map();
  const aliases = new Map();
  const reported = new Map();
  for (const group of values) {
    for (const field of Array.isArray(group.data) ? group.data : [group]) {
      if (field.port) metadata.set(field.code, field.port);
      if (!field.mqtt) continue;
      // appendVal публикует адрес правила, getVal — адрес его результата.
      const rule = owners.get(field.code);
      const code = rule?.localOutputs?.addr_out.slice(1) || field.code;
      reported.set(code, reported.has(code) && reported.get(code) !== field.mqtt ? null : field.mqtt);
      if (typeof field.mqtt === 'string' && /^l[^\s]+$/.test(field.mqtt) &&
          !String(field.type || '').startsWith('out.'))
        aliases.set(field.mqtt, aliases.has(field.mqtt) && aliases.get(field.mqtt) !== code ? null : code);
    }
  }

  const result = [];
  for (const node of nodes) {
    if (node.unknown || !node.source || !node.address.startsWith('l')) continue;
    const code = node.address.slice(1);
    const val = node.value ?? null;
    if (code.startsWith('rewriter-')) {
      // Снимок /values может содержать каналы удалённого правила.
      const [id, suffix] = code.split('.', 2);
      const rule = owners.get(id);
      if (!rule || !rule.outputs.has(node.address) || !Number.isInteger(rule.type) ||
          rule.type < 1 || rule.type > 16) continue;
      if ([9,10].includes(rule.type) && !node.localOutput) continue;
      const temperature = rule.type === 11 && code === id;
      const reading = suffix === 'u' && [11, 12].includes(rule.type) && node.type === 'in.analog';
      if (node.instance !== id && !reading) continue;
      if (!temperature && !reading && !/^(val|left|right|r|ch_\d+)$/.test(suffix) &&
          !(code === id && node.localOutput)) continue;
      result.push({
        key: node.address, direction:'in', kind: temperature ? 'temperature' : 'numeric',
        name: resultName(rule,suffix), code, val,
        unit: temperature ? '°C' : node.unit, route: 'ReSender'
      });
      continue;
    }

    const port = metadata.get(code);
    if (port?.available === false) continue;
    const direction = port?.direction || node.type.match(/^(in|out)\./)?.[1];
    const unit = String(node.unit || '').trim() ||
      ({'opentherm.supply_set':'°C','opentherm.max_modulation':'%'})[code] || '';
    let kind = port?.kind;
    if (!kind && unit === '°C' && direction === 'in') kind = 'temperature';
    if (!kind && code.startsWith('clock.')) kind = 'text';
    if (!kind && ['in.analog','in.int','in.number'].includes(node.type)) kind = 'numeric';
    if (!kind && node.type === 'out.didgi') kind = 'command';
    if (!kind && node.type === 'in.didgi') kind = 'event';
    if (!kind && node.type === 'in.text')
      kind = String(val ?? '').trim() && Number.isFinite(Number(val)) ? 'numeric' : 'text';
    if (!kind && node.type === 'in.digital') kind = 'event';
    if (!kind && node.type === 'out.digital') kind = 'command';
    if (!kind && node.type) kind = node.type.split('.').pop();
    if (kind === 'command' && direction === 'in') continue;
    result.push({
      key: keyFor ? keyFor(code, port) : node.address, direction, kind, name: port?.name || (port && node.title) || [node.title, code].join(' · '),
      code, val, unit, route: port?.route || 'Local'
    });
  }
  // Локальная публикация использует значение и код WS своего источника.
  const channelRows = new Map();
  const saved = new Map();
  for (const rule of routes) {
    const outputs = new Map();
    function bind(key, code) {
      if (key) outputs.set(key, outputs.has(key) ? null : code);
    }
    for (const [name,own] of Object.entries(rule.localOutputs || {})) {
      if (name === 'values_out') {
        own.forEach((key, row) => {
          const code = key.slice(1);
          bind(rule.params.values_out[row], code);
          channelRows.set(code, row);
        });
      } else bind(rule.params[name], own.slice(1));
    }
    for (const key of rule.outputs) {
      const code = outputs.get(key);
      if (typeof key === 'string' && /^l[^\s]+$/.test(key)) {
        const conflict = saved.has(key) || (reported.has(code) && reported.get(code) !== key) ||
          (aliases.has(key) && aliases.get(key) !== code);
        saved.set(key, conflict ? null : code);
      }
    }
  }
  for (const port of result)
    if (channelRows.has(port.code)) port.channelRow = channelRows.get(port.code);
  if (!aliases.size && !saved.size) return result;
  const byKey = new Map(result.map(port => [port.key, port]));
  for (const node of nodes) {
    // Старый адрес нужен только для чтения настроек. Для выбора есть один код источника.
    if (!node.unknown || node.cycle || node.address.startsWith('lrewriter-') || byKey.has(node.address)) continue;
    const code = saved.has(node.address) ? saved.get(node.address) : aliases.get(node.address);
    if (!code) continue;
    const rule = owners.get(code.split('.',1)[0]);
    if (rule && !rule.outputs.has(node.address)) continue;
    const key = 'l' + code;
    const port = byKey.get(key);
    if (port?.direction === 'in') port.savedKey = node.address;
    else if (!port && rule) savedOutputs?.set(node.address,key);
  }
  return result;
}
