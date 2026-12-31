import { meterSettings, resetMeters } from './meter-settings.mjs';
import { busSettings, resetBuses } from './bus-settings.mjs';
import { heatingSettings, resetHeating } from './heating-settings.mjs';
import { modbusSettings, resetModbus } from './modbus-settings.mjs';
// Стенд хранит значения в текущей вкладке. Команды не покидают браузер.
const prefix = 'my-home.dev.settings.';
const number = (name, title, min, max, step = 1) => ({ type: 'input', name, title, number: { min, max, step } });
const select = (name, title, variant) => ({ type: 'select', name, title, variant });
const display = (name, title) => ({ type:'text', name, title });
const entry = (name, title) => ({ type:'input', name, title });
const sourceField = (name, title) => ({ type:'signal', name, title, preserve:true,
  kinds:['numeric','temperature','event','text'], empty:'Use default' });
const interval = number('interval', 'Polling interval, s', 3, 86400);
const devices = new Map();

function register(id, title, fields, defaults, types = {}) {
  const page = { type:'form', title, url:'/' + id, ports:true, types,
    data:[{ type:'hidden', name:'ports_revision', title:false }, ...fields] };
  devices.set(id, { page, fields, defaults:{ ...defaults, ports_revision:1 } });
}

for (const [id, title, reading] of [
  ['analog-33', 'Analog input 33 · TDS на входе', '0,314 V'],
  ['analog-34', 'Analog input 34 · Температура', '3,090 V'],
  ['analog-35', 'Analog input 35 · TDS на выходе', '0,100 V'],
  ['bh1750-23', 'BH1750 · Illuminance', '0 lx'],
  ['ds1820-1', 'DS18B20 · Пол кухни', '26,2 °C'],
  ['ds1820-2', 'DS18B20 · Улица', '0 °C']
]) {
  const code = id.startsWith('ds1820-') ? 'ds1820.' + id.slice(7) + '.temp' : id;
  const measurement = id.startsWith('analog-') ? 'Input voltage' : id.startsWith('ds1820-') ? 'Temperature' : 'Illuminance';
  const analog = id.startsWith('analog-');
  const ds = id.startsWith('ds1820-');
  register(id, title, [
    ...(analog ? [display('resolution','ADC resolution, bits'),display('max','Maximum ADC code'),display('adc','Raw ADC code')] : []),
    ...(ds ? [display('code','1-Wire ROM code')] : []),
    display(ds ? 'temper' : 'val', measurement),
    display(ds ? 'local_name' : 'code','Signal address'), interval
  ], { val:reading, temper:reading, code:ds ? '28FF00000000000' + id.slice(-1) : code, local_name:code,
    resolution:12, max:4095, adc:({33:283,34:3950,35:0})[id.slice(-2)], interval:5 });
}

for (const pin of [18,23]) {
  const id = 'counter-' + pin;
  const count = pin === 18 ? 2549 : 7600;
  register(id, 'Pulse counter · GPIO ' + pin, [
    display('count','Pulses since startup'), display('reacalc','Saved total'),
    { ...number('reculc_set','Set saved total',0,Number.MAX_SAFE_INTEGER,'any'), optional:true },
    number('interval','Sampling interval, s',3,86400),
    number('division','Pulses per total unit',0.001,1000000,'any'),
    number('rate_division','Pulses per minute per rate unit',0.001,1000000,'any'),
    number('average_samples','Rate averaging window (samples)',1,30),
    display('rate_raw','Current rate, CPM'), display('rate_average','Average rate, CPM'),
    display('rejected_pulses','Rejected short pulses'),
    number('min_delta','Minimum pulses per sample',0,4294967295),
    number('max_delta','Maximum pulses per sample',0,4294967295),
    display('addr_counter','Pulse count address'), display('addr_reacalc','Saved total address'),
    number('min_delta_to_save','Save after pulse change',0,4294967295),
    number('min_time_to_save','Save idle timeout, s',0,4294967295),
    number('save_min_s','Minimum save interval, s',0,2147483),
    number('save_max_s','Maximum unsaved time, s',0,2147483),
    number('save_max_pulses','Maximum unsaved pulses',0,2147483647)
  ], { count, reacalc:pin===18 ? 203.3141632 : 281.427124, reculc_set:'', interval:3, division:1, rate_division:1, average_samples:1,
    rate_raw:20, rate_average:20, rejected_pulses:0, min_delta:0, max_delta:1000,
    addr_counter:'l'+id+'.counter', addr_reacalc:'l'+id+'.reacalc', min_delta_to_save:1000,
    min_time_to_save:10, save_min_s:0, save_max_s:0, save_max_pulses:0 });
}

register('clock','Clock',[
  display('time','Time'), display('date','Date'), display('datetime','Date and time'),
  display('timestamp','Unix timestamp'), entry('set','Set date and time (YYYY-MM-DD HH:mm:ss)'),
  sourceField('set_addr','Time source'), select('summer_time','Daylight saving time',{0:'Disabled',1:'Enabled'}),
  number('time_zone','UTC offset, min',-720,840), entry('server','NTP server'),
  number('updateInterval','Sync interval',1,2147483647), display('temp_val','RTC temperature, °C'),
  ...['time','time_short','date','datetime','timestamp','temp'].map((key,i)=>display(key+'_addr',
    ['Time','Short time','Date','Date and time','Timestamp','Temperature'][i]+' output address'))
], { time_zone:120, summer_time:0, set:'', set_addr:'', server:'ntp.example.invalid', updateInterval:60000,
  temp_val:23, time_addr:'lclock.time', time_short_addr:'lclock.time_sh', date_addr:'lclock.date',
  datetime_addr:'lclock.datetime', timestamp_addr:'lclock.timestamp', temp_addr:'lclock.temp' });

register('logs','Logs',[
  sourceField('time_addr','Timestamp source'),
  { type:'multiinput', title:'Log channels', name:'out', subtype:'log_param', maxLine:16 },
  entry('apps_script','Apps Script ID (simulation)'),sourceField('send_addr','Export trigger')
], { time_addr:'lclock.datetime', out:['lanalog-34'], out_val:[''], out_time_type:[0], out_save_type:[1],
  out_file_name:['temperature.log'], out_type:[0], out_gs:[0], apps_script:'', send_addr:'llogs.send' },
{ log_param:[sourceField('@parent','Signal'), entry('val','Value filter'),
  select('time_type','Timestamp',{0:'Clock',1:'Uptime, ms',2:'Both'}),
  select('save_type','Record',{0:'All values',1:'Changes only'}), entry('file_name','File name'),
  select('type','Format',{0:'Address and value',1:'Value',2:'Address'}),
  select('gs','Export',{0:'No',1:'Yes'})] });

register('ads1115-48','ADS1115 · Voltage inputs',[
  display('address','Output address'),number('interval','Polling interval, s',1,86400),
  select('spike_channel','Voltage spike input',{'-1':'Disabled',0:'AIN0',1:'AIN1',2:'AIN2',3:'AIN3'}),
  number('spike_threshold_mv','Voltage spike threshold, mV',1,6144)
],{address:'lads1115-48',interval:5,spike_channel:2,spike_threshold_mv:250});

function logRows(params, settings, types, allowed) {
  const columns = types.log_param.map(f => f.name === '@parent' ? 'out' : 'out_'+f.name);
  const rows = columns.map(key => {
    const param = params.has(key+'[]') ? key+'[]' : key;
    allowed.add(param);
    return params.getAll(param);
  });
  if (rows.some(vals=>vals.length!==rows[0].length) || rows[0].length>16) throw Error('Check log columns.');
  columns.forEach(key=>{ settings[key]=[]; });
  for (let i=0;i<rows[0].length;i++) {
    if (!rows[0][i] && !rows[1][i] && !rows[4][i]) continue;
    if (!rows[0][i] || !rows[4][i]) throw Error('Select a signal and enter a file name.');
    columns.forEach((key,j)=>{
      const variants=types.log_param[j].variant;
      if (variants && !Object.hasOwn(variants,rows[j][i])) throw Error('Check log options.');
      settings[key].push(rows[j][i]);
    });
  }
}

function readClock(settings) {
  const stamp = settings.set || '2026-12-24 12:00:00';
  const date = new Date(stamp.replace(' ','T')+'Z');
  if (!Number.isFinite(+date) || date.toISOString().slice(0,19).replace('T',' ')!==stamp)
    throw Error('Use YYYY-MM-DD HH:mm:ss.');
  settings.datetime=stamp;
  [settings.date,settings.time]=stamp.split(' ');
  settings.timestamp=+date/1000-60*settings.time_zone-3600*settings.summer_time;
}

export function resetSettings() {
  resetMeters();
  resetBuses();
  resetHeating();
  resetModbus();
  for (const id of devices.keys()) sessionStorage.removeItem(prefix+id);
}

export function deviceSettings(path,body,search='') {
  const custom = modbusSettings(path,body,search) || meterSettings(path,body) || busSettings(path,body,search) || heatingSettings(path,body,search);
  if (custom) return custom;
  const schema = path.startsWith('/pages/') && path.endsWith('.json');
  const id = schema ? path.slice(7,-5) : path.slice(1);
  const device = devices.get(id);
  if (!device) return null;
  if (schema) return body ? {err:'Read-only schema.'} : device.page;
  try {
    const settings = { ...device.defaults, ...JSON.parse(sessionStorage.getItem(prefix+id)) };
    if (id==='clock') readClock(settings);
    if (!body) return settings;
    const params = new URLSearchParams(body);
    if (params.getAll('ports_revision').length!==1 || params.get('ports_revision')!==String(settings.ports_revision))
      return {err:'Settings changed. Reload the page.'};
    const allowed = new Set(['ports_revision']);
    for (const field of device.fields) {
      if (field.type==='text') continue;
      if (field.type==='multiinput') {
        logRows(params,settings,device.page.types,allowed);
        continue;
      }
      const {name,number:range,variant,title}=field;
      allowed.add(name);
      const raw=params.get(name);
      if (params.getAll(name).length!==1) throw Error('Missing or duplicate field: '+title);
      if (field.optional && !raw.trim()) continue;
      const value=Number(raw);
      if ((variant && !Object.hasOwn(variant,raw)) || (range && (!raw.trim() || !Number.isFinite(value) ||
          value<range.min || value>range.max || (range.step===1 && !Number.isInteger(value)))))
        throw Error('Check '+title);
      if (name==='reculc_set') settings.reacalc=value;
      else settings[name]=range || variant ? value : raw;
    }
    for (const key of params.keys()) if (!allowed.has(key)) throw Error('Unexpected field.');
    if (id.startsWith('counter-')) {
      if (settings.min_delta>settings.max_delta) throw Error('Check pulse limits.');
      if (!!settings.save_max_s!==!!settings.save_max_pulses) throw Error('Set both save limits or clear both.');
    }
    if (id==='clock') readClock(settings);
    settings.ports_revision++;
    sessionStorage.setItem(prefix+id,JSON.stringify(settings));
    return {ports_revision:settings.ports_revision,msg:'Saved in this tab.',refresh:id==='clock'||id.startsWith('counter-')};
  } catch(error) {
    return {err:error.message};
  }
}
