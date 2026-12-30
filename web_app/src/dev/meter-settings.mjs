// Порядок параметров соответствует TAC11xx_data_params и KWS306L_data_params.
const tacParams = [
  'Voltage', 'Current', 'Active Power', 'Reactive Power', 'Apparent Power', 'Frequency',
  'Active Power Demand', 'Reactive Power Demand', 'Apparent Power Demand', 'Current Demand',
  'Import Active Power Demand', 'Export Active Power Demand', 'Total Import Active Energy',
  'Total Export Active Energy', 'Total Active Energy', 'Total Import Reactive Energy',
  'Total Export Reactive Energy', 'Total Reactive Energy', 'Relay', 'Power Factor',
  'Temperature', 'Runtime', 'Alarm Status'
];
const kwsParams = [
  'Voltage A', 'Voltage B', 'Voltage C', 'Current A', 'Current B', 'Current C',
  ...['Active Power', 'Reactive Power', 'Apparent Power', 'Power Factor']
    .flatMap(name => ['Total', 'A', 'B', 'C'].map(phase => name + ' ' + phase)),
  'Frequency', 'Energy Total', 'Energy A', 'Energy B', 'Energy C', 'Temperature',
  'Runtime', 'Alarm Status', 'Relay Status', 'Overvoltage Limit', 'Undervoltage Limit',
  'Overcurrent Limit', 'Overpower Limit', 'Voltage Imbalance Limit', 'Current Imbalance Limit',
  'Countdown', 'Screensaver', 'Over Temperature Limit', 'Over Electricity Limit', 'Clear Energy', 'Clear Timer'
];
const meterModes = { 0: 'OFF', 1: 'Real time', 2: 'Only local', 3: 'By command' };
const pollModes = { ...meterModes, 4: 'Real time / 20 cycles', 5: 'Real time / 60 cycles' };
const meterKey = id => 'my-home.dev.meters.' + id;

function meterPage(id, url) {
  const tac = id === 'tac';
  const names = tac ? tacParams : kwsParams;
  const input = (name, title, min, max) => ({ name, title, type:'input', number:{ min, max, step:1 } });
  const text = (name, title) => ({ name, title, type:'text', readonly:true });
  const select = (name, title, variant) => ({ name, title, type:'select', variant });
  const columns = [input('addr', 'RS-485 address', 1, 247)];
  if (tac) columns.push(
    select('device_type', 'Device type', { 0:'TAC11xx', 1:'KWS-303L' }),
    select('group', 'Polling group', { 0:'No group', 1:'1', 2:'2', 3:'3' })
  );
  const checks = { 255:'OFF' };
  names.forEach((title, i) => {
    const name = 'param_' + i;
    if (!tac && i >= 41) {
      columns.push({ type:'button', name, title, vars:{ meter_command:i } });
      return;
    }
    checks[i] = title;
    const column = select(name, title, tac || i < 30 ? pollModes : meterModes);
    if (tac) {
      const kws303 = [0,1,2,5,14,18,19,20,21,22].includes(i);
      column.device_mask = (i < 18 ? 1 : 0) | (kws303 ? 2 : 0);
    }
    columns.push(column);
  });
  const data = [
    { type:'hidden', name:'ports_revision', title:false },
    { type:'hidden', name:'url', title:false }
  ];
  if (tac) data.push(text('group_help', 'Group polling'));
  data.push(
    { type:'multiinput', name:id, subtype:id, title:'Meter parameters', class_name:'vertical',
      minLine:1, maxLine:tac ? 15 : 1 },
    text('out_addr', 'Output address prefix'),
    text('addr_send', 'Publish trigger address'),
    input('read_period', 'Polling interval (100 ms ticks)', 10, tac ? 21474836 : 255),
    select('chech_offline_by_param', 'Connection check parameter', checks),
    input('chech_offline_period', 'Connection check interval (100 ms ticks, 0 = off)', 0, 255),
    input('try_offline_check', 'Failed checks before marking offline', 2, 255)
  );
  if (tac) data.push(
    input('retry_first_s', 'RS-485 first retry (s)', 1, 3600),
    input('retry_next_s', 'RS-485 second retry (s)', 1, 3600),
    input('retry_max_s', 'RS-485 later retries (s)', 1, 3600)
  );
  data.push(text('bus_requests', 'Read requests since boot'), text('bus_timeouts', 'Reads without response'),
    text('bus_wait_ms', 'Total read wait (ms)'));
  const types = { [id]:columns };
  return { type:'group', title:tac ? 'TAC11xx' : 'KWS-306L', url, types, data:[{ type:'form', ports:true, types, data }] };
}

function meterValues(id) {
  const tac = id === 'tac';
  const saved = JSON.parse(sessionStorage.getItem(meterKey(id)));
  if (saved) return saved;
  // Адреса устройств тестовые. Маски параметров заданы в профиле industrial_panel_eth01.
  const masks = tac ? [16399,16399,16389,16384] : [1199587327];
  const values = { ports_revision:1, read_period:100, chech_offline_by_param:0, chech_offline_period:5,
    try_offline_check:3, [id + '_addr']:tac ? [1,2,3,4] : [5] };
  if (tac) Object.assign(values, { tac_group:[1,1,1,0], tac_device_type:[0,0,0,0],
    retry_first_s:3, retry_next_s:15, retry_max_s:60 });
  for (let i = 0; i < (tac ? tacParams.length : 41); i++)
    values[id + '_param_' + i] = masks.map(mask => Math.floor(mask / 2 ** i) % 2);
  return values;
}

function saveMeter(id, page, current, body) {
  const params = new URLSearchParams(body);
  const rev = String(current.ports_revision);
  if (params.get('ports_revision') !== rev || (params.has('bus_revision') && params.get('bus_revision') !== rev))
    return { err:'Settings changed. Reload the page.' };
  const readNumber = (field, raw) => {
    const n = Number(raw);
    if (!/^\d+$/.test(raw) || (field.variant && !Object.hasOwn(field.variant, raw)) ||
        (field.number && (n < field.number.min || n > field.number.max)))
      throw Error('Check ' + field.title + '.');
    return n;
  };
  const next = { ports_revision:current.ports_revision + 1 };
  const fields = page.data[0].data;
  for (const name of ['ports_revision','bus_revision','url','meter_command'])
    if (params.getAll(name).length > 1) return { err:'Duplicate field.' };
  if (params.get('url') !== page.url) return { err:'Invalid form.' };
  if (id === 'kws' && ['41','42'].includes(params.get('meter_command')))
    return { msg:kwsParams[params.get('meter_command')] + ' simulated. No settings saved.' };
  for (const name of ['ports_revision','bus_revision','url']) params.delete(name);
  for (const f of fields) {
    if (f.type !== 'input' && f.type !== 'select') continue;
    if (params.getAll(f.name).length !== 1) return { err:'Check ' + f.title + '.' };
    next[f.name] = readNumber(f, params.get(f.name));
    params.delete(f.name);
  }
  if (next.retry_first_s > next.retry_next_s || next.retry_next_s > next.retry_max_s)
    return { err:'Retry intervals must be in ascending order.' };
  if (next.chech_offline_period > 0 && next.chech_offline_period < 5) next.chech_offline_period = 5;
  const columns = page.types[id].filter(c => c.type !== 'button');
  const names = columns.map(c => id + '_' + c.name);
  const entries = names.map(name => {
    const key = params.has(name + '[]') ? name + '[]' : name;
    const list = params.getAll(key);
    params.delete(key);
    next[name] = [];
    return list;
  });
  const count = entries[0].length;
  if ([...params].length || !count || count > fields.find(f => f.type === 'multiinput').maxLine ||
      entries.some(list => list.length !== count)) return { err:'Invalid meter table.' };
  const other = id === 'tac' ? 'kws' : 'tac';
  const used = new Set(meterValues(other)[other + '_addr']);
  for (let i = 0; i < count; i++) {
    if (entries[0][i] === '') {
      if (entries.some(list => Number(list[i]) !== 0)) return { err:'Enter an RS-485 address.' };
      continue;
    }
    const address = readNumber(columns[0], entries[0][i]);
    if (used.has(address)) return { err:'RS-485 address ' + address + ' is already in use.' };
    used.add(address);
    for (const [j,col] of columns.entries()) {
      let value = readNumber(col, entries[j][i]);
      if (col.device_mask && !(col.device_mask & (1 << Number(entries[1][i])))) value = 0;
      if (col.name === (id === 'tac' ? 'param_14' : 'param_23')) value = 1;
      next[names[j]].push(value);
    }
  }
  if (!next[names[0]].length) return { err:'Enter an RS-485 address.' };
  sessionStorage.setItem(meterKey(id), JSON.stringify(next));
  return { msg:'Meter settings saved in this tab.', ports_revision:next.ports_revision,
    bus_revision:String(next.ports_revision), refresh:true };
}

export function meterSettings(path, body) {
  const schema = /^\/pages\/(tac|tac11xx|kws|kws306l)\.json$/.exec(path);
  const route = schema || /^\/(tac|tac11xx|kws|kws306l)$/.exec(path);
  if (!route) return null;
  const id = route[1].slice(0,3);
  const page = meterPage(id, '/' + route[1]);
  if (schema) return body ? { err:'Read-only schema.' } : page;
  try {
    const current = meterValues(id);
    if (body) return saveMeter(id, page, current, body);
    const tac = id === 'tac';
    const values = { ...current, bus_revision:String(current.ports_revision), url:page.url,
      [id]:current[id + '_addr'].map((_,i) => i),
      out_addr:'', addr_send:tac ? 'ltac11xx.send' : 'lkws306l.send',
      bus_requests:tac ? 12840 : 6270, bus_timeouts:tac ? 3 : 0, bus_wait_ms:tac ? 380662 : 176480 };
    if (tac) values.group_help = 'Meters in the same group share voltage, frequency and temperature readings.';
    return values;
  } catch (error) {
    return { err:error instanceof SyntaxError ? 'Reset the simulated meters.' : error.message };
  }
}

export function resetMeters() {
  for (const id of ['tac','kws']) sessionStorage.removeItem(meterKey(id));
}
