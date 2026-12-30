export const operations = ['Гистерезис', 'TON · задержка включения', 'TOF · задержка выключения',
  'Импульс', 'Передний фронт', 'Задний фронт', 'Тайм-аут данных', 'Подавление дребезга', 'Ограничение частоты'];
export const logic = ['AND', 'OR', 'XOR', 'RS · сброс', 'SR · установка', 'A > B', 'A < B', 'A = B'];
export const handlers = [
  '', 'Передача', 'Инверсия', 'Диапазон', 'Триггер', 'Плавное изменение', 'Формула',
  'Выбор значения', 'Морзе', 'Прерывания', 'Два входа', 'NTC', 'TDS', 'Среднее', 'Усечённое среднее', 'Событие', 'Логика'
];

function describe(rule, type, params, address, localOutputs) {
  const { conditions, transforms, delays } = rule;
  const list = key => Array.isArray(params[key]) ? params[key] : [];
  const present = value => value != null && value !== '';
  if (params.fresh_ms) conditions.push('Срок действия входов ' + params.fresh_ms + ' мс');
  if (params.feedback) conditions.push(params.feedback + ' = ' + params.expected);
  if (params.starts_hour) conditions.push('Пусков за час ≤ ' + params.starts_hour);
  for (const [key, label] of [['min_on_ms','Минимум работы'], ['min_off_ms','Минимум простоя'],
    ['max_on_ms','Максимум работы'], ['wait_ms','Пауза'], ['timeout_ms','Срок подтверждения']])
    if (params[key]) delays.push(label + ' ' + params[key] + ' мс');
  if (present(params.check)) conditions.push('Вход = ' + params.check);
  const count = Math.min(list('if_mode').length, list('if_v1').length, list('if_v2').length);
  // Keep the stored flag. The name alone does not establish the runtime logic.
  if (count) conditions.push('is_or = ' + (params.is_or ?? 0));
  for (let i = 0; i < count; i++)
    conditions.push(params.if_v1[i] + ' ' + params.if_mode[i] + ' ' + params.if_v2[i]);
  if (present(params.val)) transforms.push('Подстановка ' + params.val);
  // Fade and Morze publish directly, bypassing ReSenderMod::send.
  if (params.delay > 0 && type !== 5 && type !== 8) delays.push('Отправка через ' + params.delay + ' мс');

  function settings(...keys) {
    const entries = keys.filter(key => present(params[key])).map(key => key + ' = ' + params[key]);
    if (entries.length) transforms.push(entries.join(' · '));
  }

  switch (type) {
    case 1: transforms.push('Без изменения'); break;
    case 2: transforms.push('255 → 0, иначе 255'); break;
    case 3: settings('in_min', 'in_max', 'out_min', 'out_max'); break;
    case 4: transforms.push('0 ↔ 255'); break;
    case 5: settings('mode', 'param'); break;
    case 6:
      transforms.push(['ax³ + bx² + cx + d', 'a / (bx + c) + d'][params.mode ?? 0] || 'Неизвестная формула');
      settings('var_a', 'var_b', 'var_c', 'var_d');
      break;
    case 7:
      settings('mode', 'def');
      list('case').forEach((value, i) => transforms.push(value + ' → ' + (params.case_out?.[i] ?? '?')));
      break;
    case 8:
      delays.push('Такт ' + (params.tact ?? 10) + ', пауза ' + (params.pause ?? 5) + ' (циклы)');
      list('codes').forEach((code, i) => {
        const repeats = params.codes_count?.[i];
        const pause = params.codes_pause?.[i];
        let line = (params.codes_in?.[i] ?? '?') + ' → ' + code;
        if (present(repeats)) line += Number(repeats) === 0 ? ' · без ограничения' : ' · повторов ' + repeats;
        if (present(pause)) line += ' · пауза ' + pause + ' (циклы)';
        transforms.push(line);
      });
      break;
    case 9: {
      delays.push('Интервал ' + (params.interval ?? 100) + (Number(params.interval_type) === 1 ? ' событий' : ' с'));
      const method = (value, code, fixed) => ['Последнее значение', value, 'Δ ' + value,
        'Константа ' + (fixed ?? 0)][code ?? 0] ?? 'Неизвестный метод ' + code;
      if (Number(params.mehod))
        transforms.push(method((address || '?'), params.mehod, params.mehod_fix_value ?? 255) + ' → ' +
          (rule.outputs.includes(params.addr_out) ? params.addr_out : '.val') + ' · mode = ' + (params.mode ?? 0));
      list('values').forEach((value, i) => {
        const out = list('values_out')[i];
        if (!out) return;
        const data = method(value, params.values_method?.[i], params.values_method_fix_value?.[i]);
        const channel = localOutputs?.values_out[i]?.split('.').pop() || 'ch_?';
        transforms.push(channel + ' · ' + data + ' → ' + out + ' · mode = ' + (params.values_mode?.[i] ?? 0));
      });
      break;
    }
    case 10: {
      const expressions = ['A', 'B', 'A − B', 'B − A', 'A + B'];
      transforms.push('A = ' + (address || '?') + ', B = ' + (params.input2 || '?'));
      transforms.push('L = ' + (expressions[params.mode_v1 ?? 0] ?? '?') + ', R = ' + (expressions[params.mode_v2 ?? 0] ?? '?'));
      transforms.push(['L − R', 'L / R'][params.mode ?? 0] ?? 'Неизвестная операция');
      if (rule.outputs.includes(params.out_left)) transforms.push('L → ' + params.out_left);
      if (rule.outputs.includes(params.out_right)) transforms.push('R → ' + params.out_right);
      break;
    }
    case 11: settings('preset', 'vcc', 'val_a', 'val_b', 'val_c', 'r_bals', 'connect'); break;
    case 12: settings('temp_addr'); break;
    case 13: settings('depth'); break;
    case 16: settings('input2'); break;
    case 15: settings('interval_ms', 'low', 'high'); break;
    case 14: settings('depth', 'trim_lo', 'trim_hi'); break;
  }
}

// Two cyclic signals can belong to separate cycles. Check the reverse path of this edge.
function returnsTo(nodes, start, end) {
  if (!nodes.get(start)?.cycle || !nodes.get(end)?.cycle) return false;
  const pending = [start];
  const seen = new Set();
  while (pending.length) {
    const address = pending.pop();
    if (address === end) return true;
    if (seen.has(address)) continue;
    seen.add(address);
    for (const edge of nodes.get(address).outputs)
      if (nodes.get(edge.address)?.cycle) pending.push(edge.address);
  }
  return false;
}

export function buildDiagrams({ routes, nodes }) {
  const byAddress = new Map(nodes.map(node => [node.address, node]));
  return routes.map(({ id, type, params, address, inputs, outputs, edges, localOutputs }) => {
    const feedback = new Set();
    for (const [from, to] of edges) {
      if (!feedback.has(to) && returnsTo(byAddress, to, from)) feedback.add(to);
    }
    const rule = {
      id, title: (params.disabled ? 'Отключено · ' : '') + ((type === 15 && operations[params.operation ?? 0]) ||
        (type === 16 && logic[params.operation ?? 0]) || handlers[type] || 'Неизвестный обработчик') + ' · ' + type,
      unknown: !handlers[type], inputs: [...inputs], outputs: [...outputs],
      conditions: [], transforms: [], delays: [], feedback: [...feedback]
    };
    describe(rule, type, params, address, localOutputs);
    return rule;
  });
}
