import { groupPorts } from './group-ports.mjs';
import { portCatalog, ruleOutputs } from './port-catalog.mjs';

let snapshot;

export function resetPorts() {
  snapshot = undefined;
}

export function ruleIds(items, ids) {
  for (const item of items) {
    const match = /^\/?#(rewriter-\d+)$/.exec(item?.url);
    if (match) ids.add(match[1]);
    if (Array.isArray(item?.items)) ruleIds(item.items, ids);
  }
}

async function load(read, current) {
  const values = await read('/values');
  if (!Array.isArray(values)) throw Error('Incomplete values');
  const ids = new Set();
  ruleIds(await read('/nav.json'), ids);
  for (const group of values) {
    const match = /^(?:\/?#|l)?(rewriter-\d+)-/.exec(group?.href || group?.code);
    if (match) ids.add(match[1]);
  }
  if (current) ids.add(current.id);
  const rules = [];
  for (const id of ids) {
    const block = current?.id === id && !current.rule ? current : await read('/' + id);
    if (block?.id !== id || !Array.isArray(block.mode) ||
        ['mode_param','mode_type','mode_href'].some(key => !Array.isArray(block[key]) ||
          block[key].length !== block.mode.length)) throw Error('Incomplete rules');
    rules.push(block);
  }
  const savedOutputs = new Map();
  return { ports: portCatalog(values,rules,undefined,savedOutputs), savedOutputs, rules };
}

export function ruleContext(url, values) {
  const match = /^\/(rewriter-\d+)(-\d+)?$/.exec(url);
  if (!match) return null;
  if (!match[2]) return values;
  return { id:match[1], rs_revision:values.rs_revision, rule:values };
}

export async function formPorts(read, device, ws, current, values = current?.rule || current) {
  if (current && (typeof current.id !== 'string' || !/^rewriter-\d+$/.test(current.id))) {
    throw Error('Invalid rule group');
  }
  const key = device + '/' + ws.session;
  const fresh = snapshot?.key !== key || (current?.rs_revision != null && snapshot.revisions.has(current.id) &&
      snapshot.revisions.get(current.id) !== current.rs_revision);
  if (fresh) {
    const revisions = new Map();
    if (current?.id) revisions.set(current.id, current.rs_revision);
    snapshot = { key, revisions, pending: load(read,current) };
  }
  const entry = snapshot;
  try {
    const {ports,rules,savedOutputs} = await entry.pending;
    for (const rule of rules) entry.revisions.set(rule.id, rule.rs_revision);
    if (entry !== snapshot || key !== device + '/' + ws.session) throw Error('Stale catalog');
    if (current && (!entry.revisions.has(current.id) ||
        (current.rs_revision != null && entry.revisions.get(current.id) !== current.rs_revision))) {
      if (fresh) throw Error('Stale rule revision');
      resetPorts();
      return formPorts(read, device, ws, current, values);
    }
    if (current?.rule?.localOutputs) {
      const group = rules.find(block => block.id === current.id);
      const rule = current.rule;
      const owner = current.id + '-' + rule.type + ':id=' + rule.id;
      if (!group?.mode_href.some((href,i) => group.mode[i] != null &&
          Number(group.mode_type[i]) === Number(rule.type) && String(href).replace(/^\/?#/,'') === owner))
        throw Error('Missing rule owner');
    }
    if (values) values.savedOutputs = savedOutputs;
    return ports.map(p => ws.received[p.code] != null ? {...p, val:ws.values[p.code]} : p);
  } catch (error) {
    if (entry === snapshot) resetPorts();
    throw error;
  }
}

export function prepareSignals(page, values, baseTypes) {
  const rules = /^\/rewriter-\d+(-\d+)?$/.exec(page.url);
  if (page.type === 'group') {
    groupPorts(page, values);
    return [...page.data.flatMap(block => block.data || []), ...Object.values(page.types || {}).flat()]
      .some(f => f.type === 'signal');
  }
  if (!rules && !page.ports && page.url !== '/clock') return false;
  if (rules && !rules[1] && (page.url !== '/' + values.id || !Array.isArray(values.mode))) {
    throw Error('Invalid rule group');
  }
  if (rules?.[1]) {
    if (!/^(0|[1-9]\d*)$/.test(String(values.id)) || Number(values.id) > 255 ||
        !/^-(?:[1-9]|1[0-6])$/.test(rules[1]) ||
        Number(values.type) !== Number(rules[1].slice(1))) throw Error('Invalid rule');
    values.localOutputs = ruleOutputs('l' + page.url.slice(1) + ':id=' + values.id,Number(values.type));
    const conditions = page.data.find(field => field.subtype === 'if_input');
    if (conditions) {
      const columns = [values.if_v1, values.if_mode, values.if_v2];
      if (columns.some(column => column !== undefined) &&
          (!columns.every(column => Array.isArray(column) && column.length === columns[0]?.length) ||
           columns[0].length > conditions.maxLine)) throw Error('Incomplete rule conditions');
      if (!page.types?.if_input) {
        if (!Array.isArray(baseTypes?.if_input)) throw Error('Missing rule conditions');
        page.types = {...page.types, if_input:baseTypes.if_input.map(field => ({...field}))};
      }
    }
  }
  let needed = false;
  for (const field of [...page.data, ...Object.values(page.types || {}).flat()]) {
    if (field.type === 'addr_in' || (rules && field.type === 'addr_out')) {
      if (field.type === 'addr_out') {
        field.kinds = ['command'];
        field.autoOutput = !!values.localOutputs?.[field.name];
      }
      else if (page.url === '/clock' && field.name === 'set_addr') {
        field.direction = 'in';
        field.kinds = ['numeric','temperature','event','text'];
        field.title = 'Time source';
        field.preserve = true;
      }
      else field.direction = 'in';
      field.operand = field.name === 'v1' || field.name === 'v2';
      if (field.operand && !field.title) field.title = field.name === 'v1' ? 'Left operand' : 'Right operand';
      field.type = 'signal';
      field.empty = 'Not selected';
      if (field.name === '@parent' && !rules?.[1]) field.title = 'Trigger input';
    }
    if (field.type === 'signal') needed = true;
  }
  if (rules?.[1] && !page.sections) {
    const common = ['type','id','href','rs_revision','addr_out','check','val','delay','publish_value','unit','is_or','if'];
    const fields = page.data.map(f => f.name).filter(name => name && !common.includes(name));
    page.sections = [
      {title:'Rule settings',fields: fields.filter(name => !['val_a','val_b','val_c'].includes(name))},
      {title:'Custom coefficients', fields:['val_a','val_b','val_c'],collapsed:true},
      {title:'Output',fields:['addr_out']},
      {title:'Input filter and override',fields:['check','val'],collapsed:true},
      {title:'Delay and publication',fields:['delay','publish_value','unit'],collapsed:true},
      {title:'Conditions',fields:['is_or','if'],collapsed:true}
    ];
  }
  return needed;
}
