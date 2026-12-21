import { checkRewrite } from './rule-json.mjs'
import { buildCatalog } from './signals.mjs'
import { buildDiagrams } from './diagrams.mjs'

const json = JSON.stringify;
const copy = value => JSON.parse(json(value));
const input = /^[lm][^\s\x00-\x1f]+$/;
const output = /^[lmne][^\s\x00-\x1f]+$/;

function read(raw) {
  const value = typeof raw === 'string' ? JSON.parse(raw || '{}') : raw;
  if (!value || Array.isArray(value) || typeof value !== 'object') throw Error('Повреждены параметры');
  return value;
}

function references(item) {
  return json({ ...item, mode_param: item.mode_param.map(read) });
}

export function checkGroup(group) {
  if (!/^rewriter-\d+$/.test(group?.id) || !Array.isArray(group.mode) ||
      ['mode_type', 'mode_param', 'mode_href', 'mode_name'].some(key =>
        (key in group || key === 'mode_type' || key === 'mode_param') &&
        (!Array.isArray(group[key]) || group[key].length !== group.mode.length)))
    throw Error('Неполная группа правил');
  group.mode.forEach((value, i) => {
    const type = group.mode_type[i];
    if (typeof value !== 'string' || !['number','string'].includes(typeof type) || !/^\d+$/.test(type) ||
        (group.mode_href && group.mode_href[i].replace(/^\/?#/, '') !== group.id + '-' + type + ':id=' + i))
      throw Error('Неверный номер или адрес правила ' + i);
    read(group.mode_param[i]);
  });
}

export function addressOK(name, value) {
  return typeof value === 'string' && (['mode', 'input2', 'temp_addr', 'values'].includes(name) ? input : output).test(value);
}

export function project(profile, group) {
  checkGroup(group);
  // The ESP compares only the file being saved. Other groups may have new references.
  const multiple = profile.rules.length !== 1 || profile.rules[0].id !== group.id;
  let base = copy(group);
  const indices = group => group.mode.map((_, i) => i);
  let state = { group: base, positions: {}, origins: indices(base) };
  let basePositions = {};
  const undo = [], redo = [];
  function change(next) {
    if (json(next) === json(state)) return;
    if (!dirty()) basePositions = state.positions;
    undo.push(state);
    if (undo.length > 40) undo.shift();
    redo.length = 0;
    state = next;
  }
  // Values belong to the rule numbers at the time of the last /values read.
  let staleFrom = Infinity;
  function firstShift() {
    const index = state.origins.findIndex((original, i) => original !== i);
    return Math.min(staleFrom, index >= 0 ? index :
      state.origins.length < base.mode.length ? state.origins.length : Infinity);
  }
  function graph() {
    const start = firstShift();
    let values = profile.values;
    if (values && Number.isFinite(start)) {
      const keep = field => {
        const code = String(field?.code || '');
        return !code.startsWith(group.id + '-') || !(Number(/:id=(\d+)/.exec(code)?.[1]) >= start);
      };
      values = values.filter(keep).map(item => Array.isArray(item?.data) ?
        { ...item, data: item.data.filter(keep) } : item);
    }
    const catalog = buildCatalog({ ...profile, values, rules: profile.rules.map(item =>
      item.id === group.id ? state.group : item) });
    const diagrams = buildDiagrams(catalog);
    const positions = state.positions;
    const order = new Map(diagrams.map((rule, i) => [rule.id, positions[rule.id]?.row ?? i]));
    diagrams.sort((a, b) => order.get(a.id) - order.get(b.id));
    return { catalog, diagrams };
  }
  function move(ids, id, row, x) {
    const positions = { ...state.positions };
    const order = ids.filter(key => key !== id);
    order.splice(row, 0, id);
    order.forEach((key, index) => {
      positions[key] = { row: index, x: key === id ? Math.max(0, Math.min(1200, Math.round(x))) : positions[key]?.x || 0 };
    });
    change({ ...state, positions });
  }
  function create(type, operation = 0) {
    if (![1,2,15,16].includes(type) || !Number.isInteger(operation) || operation < 0 ||
        operation > (type === 15 ? 8 : 7)) throw Error('Неизвестная операция');
    const next = copy(state.group);
    const i = next.mode.length;
    if (i >= 255) throw Error('Нет свободных номеров');
    const params = { addr_out: '' };
    if (type === 15) Object.assign(params, { operation, interval_ms: 1000, low: 0, high: 1 });
    if (type === 16) Object.assign(params, { operation, input2: '' });
    const id = next.id + '-' + type + ':id=' + i;
    next.mode.push('');
    next.mode_type.push(type);
    next.mode_param.push(json(params));
    next.mode_href?.push('#' + id);
    next.mode_name?.push('config');
    change({ ...state, group: next, origins: [...state.origins, null] });
    return id;
  }
  function update(i, address, changes) {
    const next = copy(state.group);
    const type = Number(next.mode_type[i]);
    if (!(type >= 1 && type <= 16)) throw Error('Неизвестный блок доступен для чтения');
    const raw = next.mode_param[i];
    const params = read(raw);
    const before = json(params);
    if (address && address !== next.mode[i] && !addressOK('mode', address))
      throw Error('Для входа нужен адрес l или m с именем');
    next.mode[i] = address;
    for (const [key, value] of Object.entries(changes)) {
      if (!['addr_out','out_left','out_right','input2','temp_addr','check','val','delay',
        'low','high','interval_ms','operation','values_out','values'].includes(key)) throw Error('Неизвестное поле');
      if (json(params[key]) === json(value)) continue;
      if (['addr_out','out_left','out_right','input2','temp_addr','values_out','values'].includes(key)) {
        const list = Array.isArray(value) ? value : [value];
        list.forEach((item, j) => {
          if (Array.isArray(value) && item === params[key]?.[j]) return;
          if (item && !addressOK(key, item)) throw Error('Неверный адрес ' + key);
        });
      }
      if (['interval_ms','delay','operation'].includes(key) &&
          (!Number.isInteger(value) || value < 0 || value > (key === 'operation' ? (type === 15 ? 8 : 7) : 2147483647)))
        throw Error('Недопустимое значение ' + key);
      if (type === 9 && key === 'values_out' && Array.isArray(value)) {
        const old = params.values_out || [];
        let channel = 0;
        for (let j = 0; j < Math.max(old.length, value.length); j++) {
          if (!!old[j] !== !!value[j]) {
            const prefix = 'l' + next.id + '-9:id=' + i + '.ch_';
            for (const item of profile.rules) {
              const data = references(item.id === next.id ? next : item);
              for (const suffix of data.split(prefix).slice(1)) {
                if (parseInt(suffix, 10) >= channel)
                  throw Error('Сначала измените ссылку на канал ' + prefix + parseInt(suffix, 10));
              }
            }
            break;
          }
          if (old[j]) channel++;
        }
      }
      params[key] = value;
    }
    if (type === 15 && (![params.low, params.high].every(v => v === undefined || (Number.isFinite(v) && Number.isFinite(Math.fround(v)))) ||
        !(Math.fround(params.low ?? 0) < Math.fround(params.high ?? 1)))) throw Error('Нижний порог должен быть меньше верхнего');
    if (json(params) !== before) {
      // Keep the original JSON string when a future field cannot be represented safely.
      if (typeof raw === 'string' && raw) checkRewrite(raw, before);
      next.mode_param[i] = typeof raw === 'string' ? json(params) : params;
    }
    change({ ...state, group: next });
  }
  function remove(i) {
    const next = copy(state.group);
    const type = Number(next.mode_type[i]);
    if (!Number.isInteger(i) || !(type >= 1 && type <= 16)) throw Error('Блок доступен только для чтения');
    const id = j => next.id + '-' + next.mode_type[j] + ':id=' + j;
    const positions = { ...state.positions };
    const shifted = new Map();
    for (let j = i; j < next.mode.length; j++) {
      const old = id(j);
      const replacement = j === i ? '' : old.replace(/=\d+$/, '=' + (j - 1));
      shifted.set('l' + old, replacement && 'l' + replacement);
      if (positions[old] && replacement) positions[replacement] = positions[old];
      delete positions[old];
      if (replacement && next.mode_href) next.mode_href[j] = next.mode_href[j].replace(old, replacement);
    }
    function remap(value) {
      if (typeof value !== 'string') return value;
      const key = value.split('.')[0];
      if (!shifted.has(key)) return value;
      return shifted.get(key) && shifted.get(key) + value.slice(key.length);
    }
    for (const other of profile.rules) {
      if (other.id === next.id) continue;
      for (const ref of references(other).match(/lrewriter-\d+-\d+:id=\d+/g) || [])
        if (shifted.has(ref)) throw Error('Сначала измените ссылку ' + ref + ' в группе ' + other.id);
    }
    const origins = state.origins.slice();
    for (const column of [next.mode, next.mode_type, next.mode_param, next.mode_name, next.mode_href, origins])
      column?.splice(i, 1);
    next.mode.forEach((address, j) => {
      const raw = next.mode_param[j];
      const params = read(raw);
      const before = json(params);
      next.mode[j] = remap(address);
      const kind = Number(next.mode_type[j]);
      if (!(kind >= 1 && kind <= 16)) {
        for (const ref of before.match(/lrewriter-\d+-\d+:id=\d+/g) || [])
          if (shifted.has(ref)) throw Error('Неизвестный блок содержит ссылку ' + ref);
        return;
      }
      const keys = ['addr_out','if_v1','if_v2'];
      if (kind === 10) keys.push('input2','out_left','out_right');
      if (kind === 16) keys.push('input2');
      if (kind === 12) keys.push('temp_addr');
      if (kind === 9) keys.push('values','values_out');
      for (const key of keys) {
        if (!(key in params)) continue;
        const replace = (value, channel) => {
          if (key === 'values' && ![1,2].includes(Number(params.values_method?.[channel]))) return value;
          const result = remap(value);
          if (result !== value && !result && key === 'values_out')
            throw Error('Сначала отключите выход канала ' + value);
          if (result !== value && !result && key.startsWith('if_'))
            throw Error('Сначала измените условие со ссылкой ' + value);
          return result;
        };
        params[key] = Array.isArray(params[key]) ? params[key].map(replace) : replace(params[key]);
      }
      if (json(params) === before) return;
      if (typeof raw === 'string') checkRewrite(raw, before);
      next.mode_param[j] = typeof raw === 'string' ? json(params) : params;
    });
    change({ group: next, positions, origins });
  }
  function disconnect(i, edge) {
    const current = state.group;
    const type = Number(current.mode_type[i]);
    const id = 'r:' + current.id + '-' + current.mode_type[i] + ':id=' + i;
    const incoming = edge.to === id;
    const signal = incoming ? edge.from : edge.to;
    if ((!incoming && edge.from !== id) || !signal.startsWith('s:')) throw Error('Связь не найдена');
    const address = signal.slice(2);
    const params = read(current.mode_param[i]);
    const changes = {};
    let source = current.mode[i];
    let count = 0;
    if (incoming && source === address) {
      count++;
      source = '';
    }
    const keys = incoming ? (type === 12 ? ['temp_addr'] : [10,16].includes(type) ? ['input2'] : []) :
      (type === 10 ? ['addr_out','out_left','out_right'] : ['addr_out']);
    for (const key of keys) if (params[key] === address) { count++; changes[key] = ''; }
    const key = incoming ? 'values' : 'values_out';
    if (type === 9 && Array.isArray(params[key])) {
      const list = params[key].slice();
      list.forEach((value, j) => {
        if (value !== address || (incoming && (!params.values_out?.[j] ||
            ![1,2].includes(Number(params.values_method?.[j]))))) return;
        count++;
        list[j] = '';
        changes[key] = list;
      });
    }
    if (count > 1) throw Error('Адрес используется несколько раз. Выберите поле в параметрах');
    if (source === current.mode[i] && !Object.keys(changes).length)
      throw Error(incoming ? 'Измените условие в обычной форме' : 'Встроенный выход. Выберите связь со стороны получателя');
    update(i, source, changes);
  }
  function preview() {
    const { diagrams } = graph();
    const errors = [], changes = [], warnings = [], chains = [];
    const rules = new Map(diagrams.map(rule => [rule.id, rule]));
    function chain(rule) {
      return [rule.inputs.join(', ') || 'Нет входа', rule.title.replace(/ · \d+$/, ''),
        rule.outputs.join(', ') || 'Нет выхода'].join(' → ');
    }
    const next = state.group;
    if (multiple && base.mode.some((_, i) => state.origins[i] !== i))
      errors.push('Нельзя удалить или заменить номера блоков. ESP не проверяет ссылки других групп при записи');
    else if (multiple && next.mode.length > base.mode.length)
      warnings.push('После добавления блока откат недоступен. Другие группы могут ссылаться на новый номер');
    const kept = new Set(state.origins);
    let previousRules;
    base.mode.forEach((value, i) => {
      if (kept.has(i)) return;
      previousRules ??= buildDiagrams(buildCatalog({ rules: [base] }));
      chains.push('Удалён #' + i + ' · ' + chain(previousRules[i]));
      changes.push('Удалён блок #' + i + ' · ' + value);
    });
    if (kept.size && changes.length) warnings.push('Проверьте адреса перенумерованных блоков во внешних автоматизациях');
    next.mode.forEach((address, i) => {
      const original = state.origins[i];
      const old = [base.mode[original], base.mode_type[original], base.mode_param[original]];
      const row = [address, next.mode_type[i], next.mode_param[i]];
      const same = json(old) === json(row);
      if (same && original === i) return;
      const id = next.mode_href?.[i]?.replace(/^\/?#/, '') || next.id + '-' + Number(row[1]) + ':id=' + i;
      const prefix = original === null ? 'Добавлен ' : original === i ? '' : '#' + original + ' → ';
      chains.push(prefix + '#' + i + ' · ' + chain(rules.get(id)));
      if (same) {
        changes.push('Новый номер #' + original + ' → #' + i);
        return;
      }
      changes.push('#' + i + '   ' + json(old) + ' → ' + json(row));
      if (!input.test(address)) errors.push('Вход #' + i + ' не подключён');
      const params = read(row[2]);
      const type = Number(row[1]);
      const validInt = (value, max) => value === undefined || (Number.isInteger(value) && value >= 0 && value <= max);
      if ((type === 15 || type === 16) && !validInt(params.operation, type === 15 ? 8 : 7))
        errors.push('Неверная операция #' + i);
      if (type === 15 && !validInt(params.interval_ms, 2147483647))
        errors.push('Неверный интервал #' + i);
      if (type === 12 && !params.temp_addr && read(old[2]).temp_addr)
        warnings.push('Блок #' + i + ' использует температуру по умолчанию 19 °C');
      const inputs = [address, params.input2, params.temp_addr];
      const outputs = [params.addr_out, params.out_left, params.out_right];
      if (type === 9 && Array.isArray(params.values_out)) params.values_out.forEach((out, j) => {
        outputs.push(out);
        if (out && [1,2].includes(Number(params.values_method?.[j]))) inputs.push(params.values?.[j]);
        if (out && [1,2].includes(Number(params.values_method?.[j])) && !addressOK('values', params.values?.[j]))
          errors.push('Не задан вход #' + i + ' канала ' + j);
      });
      if ([10,16].includes(Number(row[1])) && !addressOK('input2', params.input2)) errors.push('Нет второго входа #' + i);
      for (const port of new Set(inputs)) {
        if (typeof port !== 'string' || !port.startsWith('m')) continue;
        if (new TextEncoder().encode(port.slice(1)).length < 4)
          errors.push('Правило #' + i + ' · тема MQTT короче 4 байт');
        if (profile.mqtt !== 'connected') warnings.push('Правило #' + i + ' · нет связи MQTT');
      }
      if (outputs.some(port => port?.[0] === 'm') && profile.mqtt !== 'connected')
        warnings.push('Правило #' + i + ' · выход MQTT недоступен');
      if ([1,2,15,16].includes(Number(row[1])) && !addressOK('addr_out', params.addr_out) && !Number(params.publish_value))
        errors.push('Нет выхода #' + i);
    });
    for (const rule of diagrams) if (rule.feedback.length) errors.push('Цикл · ' + rule.id + ' → ' + rule.feedback.join(', '));
    return { changes, errors, warnings, chains };
  }
  let previous, busy = false;
  async function save(write, rollback = false) {
    if (busy || (rollback ? !previous || dirty() : !dirty() || preview().errors.length))
      throw Error('Запись недоступна');
    const next = rollback ? previous.group : state.group;
    busy = true;
    try {
      const live = await write(copy(base), copy(next), rollback ? null : state.origins.slice());
      const positions = rollback ? previous.positions : state.positions;
      previous = rollback || (multiple && next.mode.length > base.mode.length) ?
        null : { group: base, positions: basePositions };
      staleFrom = firstShift();
      base = live || next;
      basePositions = positions;
      state = { group: base, positions, origins: indices(base) };
      undo.length = redo.length = 0;
    } finally { busy = false; }
  }
  const dirty = () => json(base) !== json(state.group);
  return {
    graph, create, update, remove, disconnect, move, preview, save, dirty,
    snapshot: () => copy(state.group),
    positions: () => copy(state.positions),
    restore: positions => { basePositions = positions; state = { ...state, positions }; },
    arrange: () => change({ ...state, positions: {} }),
    get canUndo() { return !!undo.length; },
    get canRedo() { return !!redo.length; },
    get canRestore() { return !!previous && !dirty(); },
    undo() { if (undo.length) { redo.push(state); state = undo.pop(); } },
    redo() { if (redo.length) { undo.push(state); state = redo.pop(); } }
  };
}
