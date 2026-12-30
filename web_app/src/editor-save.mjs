import { checkGroup, ruleSlot } from './editor.mjs'
import { checkRewrite } from './rule-json.mjs'

const json = JSON.stringify;
const limit = 'Группа слишком велика. Максимум 8 правил и 2048 байт с учётом ограничений формы';
const bytes = value => new TextEncoder().encode(value).length;
const conflict = 'Группа изменилась. Перед обновлением схемы нажмите «Экспорт копии JSON»';
const uncertain = 'Запись не подтверждена. Нажмите «Экспорт копии JSON», проверьте группу на ESP и обновите схему';

function parse(raw) {
  const value = JSON.parse(raw);
  checkRewrite(raw, json(value));
  return value;
}

function params(raw) {
  const value = typeof raw === 'string' ? parse(raw || '{}') : raw;
  if (!value || typeof value !== 'object' || Array.isArray(value)) throw Error('Повреждены параметры');
  return value;
}

// Only firmware fields have defaults. Other file keys stay opaque.
const common = { check: '', addr_out: '', val: '', unit: '', delay: 0, publish_value: 0,
  is_or: 0, if_v1: [], if_v2: [], if_mode: [] };
const defaults = {
  3: { in_min: '', in_max: '', out_min: '', out_max: '' },
  5: { mode: 0, param: 0 },
  6: { mode: 0, var_a: 0, var_b: 0, var_c: 0, var_d: 0 },
  7: { mode: 0, def: '', case: [], case_out: [] },
  8: { tact: 10, pause: 5, codes: [], codes_in: [], codes_count: [], codes_pause: [] },
  9: { interval: 100, interval_type: 0, mehod: 0, mehod_fix_value: '255', mode: 0,
    values: [], values_out: [], values_method: [], values_method_fix_value: [], values_mode: [] },
  10: { mode: 0, mode_v1: 0, mode_v2: 0, input2: '', out_left: '', out_right: '' },
  // NTC coefficients depend on the board. Require explicit matching values.
  11: { connect: 0, preset: 0, vcc: undefined, val_a: undefined, val_b: undefined,
    val_c: undefined, r_bals: undefined },
  12: { temp_addr: '' },
  13: { depth: 5 },
  14: { depth: 10, trim_lo: 2, trim_hi: 2 },
  15: { operation: 0, interval_ms: 1000, low: 0, high: 1 },
  16: { operation: 0, input2: '' }
};

function verifyParams(type, saved, live) {
  const fields = { ...common, ...defaults[type] };
  function value(data, key) {
    const v = Object.hasOwn(data, key) ? data[key] : fields[key];
    // Type 3 returns six decimal places. Compare exact numbers without rounding the file.
    if (type === 3 && Object.hasOwn(defaults[3], key) && typeof v === 'string' && v !== '') {
      if (!/^-?\d+(?:\.\d+)?(?:[eE][+-]?\d+)?$/.test(v)) throw Error(conflict);
      const number = Number(v);
      try { checkRewrite(v, json(number)); } catch { throw Error(conflict); }
      return number;
    }
    // The interrupts form appends one blank row for a new channel.
    if (type === 9 && key.startsWith('values') && Array.isArray(v) &&
        data.values_out?.at(-1) === '' && v.length === data.values_out.length &&
        v.at(-1) === (key === 'values' || key === 'values_out' ? '' : 0)) return v.slice(0,-1);
    if (type === 15 && (key === 'low' || key === 'high') && typeof v === 'number') return Math.fround(v);
    return v;
  }
  for (const key of new Set([...Object.keys(fields), ...Object.keys(live)])) {
    if (json(value(saved, key)) !== json(value(live, key))) throw Error(conflict);
  }
}

function verify(live, expected, changed = false) {
  checkGroup(live);
  if (live.id !== expected.id || json(live.mode) !== json(expected.mode) ||
      json(live.mode_type) !== json(expected.mode_type)) throw Error(conflict);
  if (live.rs_next !== expected.rs_next || ('rs_next' in expected &&
      (json(live.mode_href) !== json(expected.mode_href) || json(live.rs_channels) !== json(expected.rs_channels) ||
       (live.rs_revision !== expected.rs_revision) !== changed))) throw Error(conflict);
  live.mode_param.forEach((raw, i) =>
    verifyParams(live.mode_type[i], params(expected.mode_param[i]), params(raw)));
}

function file(raw, group) {
  if (bytes(raw) > 2048 || group.mode.length > 8) throw Error(limit);
  const data = parse(raw || '[]');
  const rows = Array.isArray(data) ? data : data?.configs;
  if (!Array.isArray(rows) || rows.length !== group.mode.length) throw Error(conflict);
  let usage = 160;
  rows.forEach((row, i) => {
    if (!Number.isInteger(row?.type) || row.type < 1 || row.type > 16)
      throw Error('Неизвестный тип правила. Доступно только чтение');
    if (row.addr !== group.mode[i] || row.type !== group.mode_type[i]) throw Error(conflict);
    usage += 240 + bytes(row.addr) + bytes(typeof row.param === 'string' ? row.param : json(row.param));
    // Account for the fields getParams() adds to the live 3000-byte form.
    const saved = params(row.param);
    if (row.type === 9) usage += 160 + 8 * Math.min(saved.values?.length || 0, saved.values_out?.length || 0);
    else if (row.type === 3) usage += 120;
    else if ([6,7,8,10,11].includes(row.type)) usage += 64;
    if (usage > 3000) throw Error(limit);
    if (row.type === 8 && ['codes','codes_in','codes_count','codes_pause'].some(key => saved[key]?.length > 10))
      throw Error('Блок #' + ruleSlot(group, i) + ' содержит больше 10 кодов');
    verifyParams(row.type, saved, params(group.mode_param[i]));
  });
  return { data, rows };
}

function merge(raw, before, next, origins) {
  const { data, rows } = file(raw, before);
  const stable = 'rs_next' in before;
  const retained = new Set(next.mode.map((_, i) => ruleSlot(next, i)));
  // The graph cannot remap references hidden by the firmware's form.
  function protect(fields, visible) {
    for (const [key, value] of Object.entries(fields)) {
      if (Object.hasOwn(visible, key)) continue;
      for (const match of json(value).matchAll(/l(rewriter-\d+)-\d+:id=(\d+)/g)) {
        const index = Number(match[2]);
        if (match[1] === before.id && (stable ? !retained.has(index) : origins.indexOf(index) !== index))
          throw Error('Скрытая ссылка на блок #' + index + ' · ' + match[0] + '. Изменение недоступно');
      }
    }
  }
  if (!Array.isArray(data)) protect(data, { configs: true });
  const result = next.mode.map((addr, i) => {
    const type = next.mode_type[i];
    const old = origins[i];
    if (old === null) return { addr, type, param: json(params(next.mode_param[i])) };
    const row = rows[old];
    if (!row || row.type !== type) throw Error(conflict);
    const saved = params(row.param);
    const original = params(before.mode_param[old]);
    protect(row, { addr: true, type: true, param: true });
    protect(saved, original);
    let changed = false;
    const edited = params(next.mode_param[i]);
    if (type === 9) {
      if (stable && ['values','values_out'].some(key => json(original[key]) !== json(edited[key])))
        throw Error('Для изменения каналов используйте обычную форму');
      const oldOut = original.values_out || [];
      const newOut = edited.values_out || [];
      for (let i = 0; i < Math.max(oldOut.length, newOut.length); i++) {
        if (!!oldOut[i] !== !!newOut[i])
          throw Error('Для добавления или удаления канала используйте обычную форму');
      }
    }
    for (const [key, value] of Object.entries(edited)) {
      if (json(original[key]) === json(value)) continue;
      if (!Object.hasOwn(original, key) && Object.hasOwn(saved, key) && !Object.hasOwn(common, key))
        throw Error('Скрытый параметр ' + key + '. Используйте обычную форму');
      saved[key] = value;
      changed = true;
    }
    if (changed && typeof row.param === 'string') row.param = json(saved);
    row.addr = addr;
    return row;
  });
  if (!Array.isArray(data)) data.configs = result;
  const text = json(Array.isArray(data) ? result : data);
  file(text, next);
  return text;
}

export async function openStore(group, request = fetch) {
  checkGroup(group);
  const url = '/' + group.id;
  const stable = 'rs_next' in group;
  const editor = stable ? '2' : '1';
  const marker = 'RS' + editor + '\n';
  async function read(path) {
    const response = await request(path, { cache: 'no-store', redirect: 'error', signal: AbortSignal.timeout(10000) });
    if (response.status === 413) throw Error(limit);
    if (response.status === 409) throw Error('Проверьте исходный файл и резервную копию группы');
    if (response.status !== 200) throw Error('Чтение ESP недоступно · HTTP ' + response.status);
    return response.text();
  }
  async function snapshot() {
    const text = await read(url + '?editor=' + editor);
    if (!text.startsWith(marker)) throw Error('Прошивка не поддерживает безопасную запись');
    return text.slice(marker.length);
  }
  let raw = await snapshot();
  file(raw, group);
  const initial = JSON.parse(await read(url));
  verify(initial, group);
  file(raw, initial);
  let previous, blocked, current = initial;
  return async (before, next, origins) => {
    if (blocked) throw Error(blocked);
    if (before.id !== group.id || next.id !== group.id) throw Error(conflict);
    const after = origins ? merge(raw, before, next, origins) : previous;
    if (!after) throw Error('Нет сохранённой копии');
    const body = new URLSearchParams({ editor, editor_before: raw, editor_after: after });
    if (stable) {
      verify(current, before);
      checkGroup(next);
      if (next.rs_revision !== before.rs_revision ||
          (raw === after && json(next.mode_href) !== json(before.mode_href))) throw Error(conflict);
      let available = before.rs_next;
      const slots = next.mode.map((_, i) => {
        const slot = ruleSlot(next, i);
        if (origins && origins[i] === null) {
          if (slot !== available++) throw Error(conflict);
        } else {
          const old = origins ? origins[i] : before.mode_href.indexOf(next.mode_href[i]);
          if (before.mode_href[old] !== next.mode_href[i] ||
              json(before.rs_channels[slot]) !== json(next.rs_channels[slot])) throw Error(conflict);
        }
        return slot;
      });
      if (available !== next.rs_next) throw Error(conflict);
      body.set('rs_revision', before.rs_revision);
      body.set('editor_slots', slots.join(','));
    }
    // Never send id. Older controllers would treat it as an unconditional write.
    blocked = uncertain;
    try {
      const response = await request(url, {
        method: 'POST', body, cache: 'no-store', redirect: 'error', signal: AbortSignal.timeout(10000)
      });
      if (response.status === 409) blocked = conflict;
      if ([400,413,503].includes(response.status)) {
        blocked = null;
        throw Error(response.status === 413 ? limit : 'ESP отклонила запись · HTTP ' + response.status);
      }
      if (response.status !== 200 || await response.text() !== marker + after || await snapshot() !== after)
        throw Error(blocked);
      const live = JSON.parse(await read(url));
      verify(live, next, after !== raw);
      file(after, live);
      current = live;
      previous = origins ? raw || '[]' : null;
      raw = after;
      blocked = null;
      return live;
    } catch (error) {
      if (!blocked) throw error;
      throw Error(blocked);
    }
  };
}
