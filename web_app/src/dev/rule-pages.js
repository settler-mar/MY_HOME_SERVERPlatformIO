// Порядок соответствует ReSenderModConfig в src/module/reSender/base.h.
const ruleNames = require('../../../data/pages_base/rewriter.json').types.mode[0].variant;
const common = require('../../../data/pages_base/rw/data.json');
const empty = require('../../../data/pages_base/rw/empty.json');
const pages = [
  null,
  empty,
  empty,
  require('../../../data/pages_base/rw/min_max.json'),
  empty,
  require('../../../data/pages_base/rw/fade.json'),
  require('../../../data/pages_base/rw/formula.json'),
  require('../../../data/pages_base/rw/case.json'),
  require('../../../data/pages_base/rw/morze.json'),
  require('../../../data/pages_base/rw/interrupts.json'),
  require('../../../data/pages_base/rw/diferent.json'),
  require('../../../data/pages_base/rw/ntc.json'),
  require('../../../data/pages_base/rw/tds.json'),
  require('../../../data/pages_base/rw/average.json'),
  require('../../../data/pages_base/rw/trim_mean.json'),
  require('../../../data/pages_base/rw/event.json'),
  require('../../../data/pages_base/rw/logic.json')
];

const sources = ['temperature', 'numeric', 'event', 'command'];
const titles = {
  addr_out: 'Output destination', publish_value: 'Publish result',
  check: 'Required input value', val: 'Input override',
  delay: 'Send delay (ms)', unit: 'Output unit',
  is_or: 'Run when', if: 'Conditions',
  temp_addr: 'Water temperature signal (°C)', out_left: 'Left operand destination',
  out_right: 'Right operand destination', in_min: 'Input minimum', in_max: 'Input maximum',
  out_min: 'Output minimum', out_max: 'Output maximum', interval: 'Inactivity threshold',
  mehod: 'Output value', values: 'Additional channels', depth: 'Window size (1–30 samples)',
  trim_lo: 'Lowest samples to discard', trim_hi: 'Highest samples to discard',
  preset: 'NTC coefficient preset', connect: 'NTC connection', vcc: 'Supply voltage (V)',
  r_bals: 'Fixed divider resistor (Ω)', codes: 'Pulse sequences',
  def: 'Default output value', case: 'Value mapping', param: 'Fade duration (s) or step size',
  tact: 'Base pulse width (ticks, min 2)', pause: 'Gap between pulses (ticks, min 3)',
  var_a: 'Coefficient a', var_b: 'Coefficient b', var_c: 'Coefficient c', var_d: 'Coefficient d',
  val_a: 'Coefficient A × 10³', val_b: 'Coefficient B × 10⁴', val_c: 'Coefficient C × 10⁷',
  interval_ms: 'Event interval (ms)', low: 'Hysteresis off threshold', high: 'Hysteresis on threshold'
};

const transitions = { title: 'Send when', variant: ['Changes stop', 'Changes start', 'Changes start or stop'] };
const operands = { variant: ['A', 'B', 'A − B', 'B − A', 'A + B'] };
const byRule = {
  5: { mode: { title: 'Fade mode', variant: ['Fixed duration', 'Fixed step size'] } },
  6: { mode: { title: 'Formula for input x' } },
  7: { mode: { title: 'Match mode', variant: [
    'Exact match or skip', 'Exact match or use default',
    'Nearest lower value', 'Nearest higher value'
  ] } },
  9: { mode: transitions },
  10: { input2: { title: 'Input signal B' }, mode: { title: 'Formula' } },
  11: {
    connect: { variant: ['NTC to VCC', 'NTC to GND'] },
    preset: { variant: ['Custom coefficients', '50 kΩ', '10 kΩ'] }
  },
  15: { operation: { title: 'Event type', variant: [
    'Hysteresis', 'On delay (TON)', 'Off delay (TOF)', 'Pulse', 'Rising edge',
    'Falling edge', 'Data timeout', 'Debounce', 'Rate limit'
  ] } },
  16: { input2: { title: 'Input signal B (reset for RS and SR)' }, operation: { title: 'Logic operation', variant: [
    'AND', 'OR', 'XOR', 'RS · reset priority', 'SR · set priority', 'A > B', 'A < B', 'A = B'
  ] } }
};
const columns = {
  case: [{ title: 'Input value' }, { title: 'Output value' }],
  codes: [{ title: 'Input value' }, { title: 'Pulse code' },
    { title: 'Sequence count (0 = continuous)' }, { title: 'Gap between sequences (ticks)' }],
  diff: [{ ...operands, title: 'Left operand' }, { title: 'Operation', variant: ['Subtract', 'Divide'] },
    { ...operands, title: 'Right operand' }],
  test_values: [{ title: 'Threshold' }, { title: 'Unit', variant: ['Seconds', 'Unchanged readings'] }],
  output_values: [{ title: 'Output mode', variant: ['Do not send', 'Signal value', 'Change in value', 'Fixed value'] },
    { title: 'Fixed value' }],
  interrupts_vals: [{ title: 'Trigger input' }, transitions, { title: 'Output destination' }, { title: 'Output value' }]
};

function field(item, labels = {}) {
  const title = labels.title || titles[item.name] || item.title;
  if (item.type === 'addr_out')
    return { type: 'signal', name: item.name, title, kinds: ['command'], autoOutput: true, empty: 'Create local address', preserve: true };
  if (item.type === 'addr_in') {
    const kinds = item.name === 'temp_addr' ? ['temperature'] : sources;
    const result = { type: 'signal', name: item.name, title, kinds, preserve: true };
    if (item.name !== 'mode_source' && item.name !== 'input2') result.empty = 'Not selected';
    return result;
  }
  const result = { ...item, title: item.type === 'hidden' ? false : title };
  if (labels.variant) result.variant = { ...labels.variant };
  if (item.name === 'publish_value') result.variant = { 0: 'No', 1: '/values and WebSocket' };
  if (item.name === 'is_or') {
    // В ReSenderMod режим 1 блокирует правило при первом совпадении.
    result.variant = { 0: 'All conditions match', 1: 'No conditions match' };
  }
  if (item.name === 'codes') delete result.info;
  return result;
}

export function rulePage(type) {
  if (!/^(?:[1-9]|1[0-6])$/.test(String(type))) return null;
  const template = pages[type];
  const title = ruleNames[type];
  const types = {
    if_input: [
      { ...field({ type: 'addr_in', name: 'v1', title: 'Left operand' }), operand: true },
      { type: 'select', name: 'mode', title: 'Operator',
        variant: { '=': '=', '!=': '≠', '>': '>', '>=': '≥', '<=': '≤', '<': '<' } },
      { ...field({ type: 'addr_in', name: 'v2', title: 'Right operand' }), operand: true }
    ]
  };
  for (const [name, items] of Object.entries(template.types || {}))
    types[name] = items.map((item, i) => field(item, columns[name]?.[i]));
  const data = common.map(item => field(item));
  // Источник настраивается в строке общей таблицы. Стенд сохраняет привязку при правке параметров.
  data.splice(data.findIndex(item => item.name === 'addr_out'), 0,
    { type: 'hidden', name: 'mode_source', title: false });

  // В прошивке setMaxListLen меняет только шаблон конкретного типа.
  for (const item of template.data) {
    const control = field(item, byRule[type]?.[item.name]);
    if ('maxLine' in control) control.maxLine = 30;
    data.push(control);
  }
  data.push({ type: 'hidden', name: 'rs_revision', title: false });
  const sections = [
    ...(Number(type) === 11 ? [
      { title: 'NTC sensor', fields: ['connect','vcc','r_bals','preset'] },
      { title: 'Custom coefficients', fields: ['val_a','val_b','val_c'], collapsed: true }
    ] : [{ title: 'Rule settings', fields: template.data.map(item => item.name) }]),
    { title: 'Output', fields: ['addr_out'] },
    { title: 'Input filter and override', fields: ['check','val'], collapsed: true },
    { title: 'Delay and publication', fields: ['delay','publish_value','unit'], collapsed: true },
    { title: 'Conditions', fields: ['is_or','if'], collapsed: true }
  ];
  return { type: 'form', title, url: '/rewriter-0-' + type, ports: true, types, data, sections };
}
