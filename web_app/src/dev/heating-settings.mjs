import { groupPorts } from '../group-ports.mjs';
import templates from './templates.cjs';
// Вкладка хранит только тестовые настройки. Команды не выходят из модели.
const heatingKey = 'my-home.dev.heating';
const sourceFields = ['source', 'source_enabled', 'source_enable_addr', 'source_supply_addr',
  'source_load_addr', 'source_relative_addr', 'source_turbo_addr', 'source_quality_addr', 'source_stale_s'];

function heatingPage(id) {
  const template = {
    boiler_ctrl: () => templates.boiler_ctrl,
    floor_heating: () => templates.floor_heating,
    floor_heating_zone: () => templates.floor_heating_zone,
    opentherm: () => templates.opentherm
  };
  const page = structuredClone(template[id]());
  delete page.info;
  page.ports = id !== 'opentherm';
  const titles = {
    floor_heating: ['Floor heating', 'Current state', 'Floor settings', 'Zones', 'Add a zone', 'Valve service'],
    floor_heating_zone: ['Heating zone', 'Zone settings', 'Air sensors', 'Floor or radiator sensors',
      'Valve and turbo mode', 'Sensor failure response', false],
    opentherm: ['OpenTherm', 'Boiler state', 'Hot water and modulation', 'Heating request', 'Parameter scan']
  }[id];
  if (titles) page.title = titles[0];
  const fallback = ['Close valve', 'Keep last state', 'Limited heat', 'Cyclic heat', 'Frost protection'];
  const variants = {
    summer_mode: ['Winter', 'Summer'], zone_enabled: ['Disabled', 'Enabled'],
    heating_control: { manual: 'Independent', maintenance: 'Maintenance', with_master: 'Master',
      'with_master+maintenance': 'Master and maintenance' },
    cmd: { auto: 'Automatic', open: 'Open', close: 'Close', reset_fault: 'Reset fault', exercise: 'Exercise' },
    air_aggregate: ['Average', 'Highest'], floor_aggregate: ['Average', 'Highest', 'Lowest'],
    valve_type: ['Normally closed', 'Normally open'], turbo_allowed: ['No', 'Yes'],
    fallback_air_lost: fallback, fallback_floor_lost: fallback, fallback_both_lost: fallback,
    dhw_enable: ['Off', 'On']
  };
  const labels = {
    config_ok: 'Configuration valid', save_pending: 'Save pending', save_error: 'Save error',
    zone_count: 'Zone count', heating_control: 'Heating control', maintenance_status: 'Maintenance mode',
    pump_state: 'Pump state', pump_cmd: 'Pump command', pump_left_s: 'Remaining run or delay (s)',
    floor_name: 'Floor name', pump_addr: 'Pump command address', boiler_feedback_addr: 'Boiler feedback input',
    boiler_feedback_stale_s: 'Feedback timeout (s)', summer_mode: 'Season', master_result_addr: 'Master result input',
    maintenance_delay_s: 'Maintenance start delay (s)', supply_min_c: 'Minimum supply temperature (°C)',
    supply_max_c: 'Maximum supply temperature (°C)', supply_max_turbo_c: 'Maximum turbo temperature (°C)',
    supply_max_rate_c_per_min: 'Maximum supply temperature increase (°C/min)', pump_postrun_s: 'Pump overrun (s)',
    pump_startup_delay_s: 'Pump start delay (s)', pump_exercise_period_s: 'Pump exercise interval (s, 0 = off)',
    pump_exercise_duration_s: 'Pump exercise duration (s)', pump_min_run_s: 'Minimum pump run time (s)',
    pump_min_idle_s: 'Minimum pump idle time (s)', zone: 'Zone index (from 0)', cmd: 'Command', dur: 'Duration (s)',
    zone_number: 'Zone number', zone_name: 'Zone name', zone_enabled: 'Zone operation',
    setpoint_c: 'Air or radiator setpoint (°C)', load_coefficient: 'Circuit load factor (100 m = 1)',
    supply_error_span_c: 'Temperature deficit for maximum supply (°C)', hyst_on_c: 'Switch-on hysteresis (°C)',
    hyst_off_c: 'Switch-off hysteresis (°C)', air_aggregate: 'Air sensor aggregation',
    floor_aggregate: 'Floor sensor aggregation', floor_max_c: 'Floor operating limit (°C)',
    floor_emergency_c: 'Floor emergency limit (°C)', valve_addr: 'Valve command address', valve_type: 'Valve type',
    valve_min_open_s: 'Minimum open time (s)', valve_min_close_s: 'Minimum closed time (s)',
    valve_actuator_open_s: 'Actuator travel time (s)', turbo_allowed: 'Allow turbo mode',
    exercise_interval_days: 'Valve exercise interval (days, 0 = off)', exercise_duration_s: 'Exercise duration (s)',
    fallback_air_lost: 'Air sensor failure', fallback_floor_lost: 'Floor sensor failure',
    fallback_both_lost: 'All sensors failed', fallback_max_s: 'Maximum fallback duration (s)',
    backup_air_zone: 'Backup air zone index (−1 = none)', backup_floor_zone: 'Backup floor zone index (−1 = none)',
    backup_setpoint_offset_c: 'Backup setpoint offset (°C)', backup_floor_margin_c: 'Floor safety margin (°C)',
    connected: 'Boiler connection', rx_pin: 'Receive GPIO', tx_pin: 'Transmit GPIO', heating_state: 'Heating',
    flame_state: 'Flame', fault_state: 'Boiler fault', dhw_temperature: 'Hot water temperature',
    exhaust_temperature: 'Exhaust gas temperature', dhw_enable: 'Domestic hot water',
    dhw_set: 'Hot water setpoint (30–60 °C)', max_modulation: 'Modulation limit (0–100%)',
    supply_set: 'Supply setpoint (20–80 °C)', scan_progress: 'Scan progress', scan_ids: 'Supported IDs',
    scan_results: 'Boiler responses', telemetry: 'Latest readings',
    publish_heartbeat_s: 'Heartbeat interval (10–120 s)'
  };
  const actions = {
    save_general: 'Save floor settings', add_zone: 'Add zone', save_zone: 'Save zone settings',
    reset_boiler_feedback: 'Reset boiler feedback', on: 'Request heating for 120 s', off: 'Cancel heating request',
    start: 'Start scan', refresh: 'Refresh results'
  };
  const ranges = {
    setpoint_c:[5,45], hyst_on_c:[0.05,5], hyst_off_c:[0.05,5], floor_max_c:[10,70],
    floor_emergency_c:[10,80], supply_error_span_c:[0.1,50], backup_setpoint_offset_c:[0,5],
    backup_floor_margin_c:[0,10], backup_air_zone:[-1,11,1], backup_floor_zone:[-1,11,1],
    supply_delta_c:[0.1,10], relative_delta_percent:[0.1,100], boiler_feedback_stale_s:[1,7200,1],
    pump_exercise_period_s:[0,2592000,1], publish_heartbeat_s:[10,120,1], turbo_cooldown_s:[0,21600,1],
    publish_min_interval_s:[1,3600,1], turbo_max_s:[1,7200,1], dur:[0,3600,1], zone:[0,11,1]
  };
  groupPorts(page);
  for (const [i,block] of page.data.entries()) {
    if (titles) block.title = titles[i+1];
    for (const f of block.data) {
      const key = f.name;
      if (block.name === 'zones') {
        f.title = { zone:'#', name:'Name', mode:'Sensors', air:'Air (°C)', floor:'Floor (°C)',
          valve_state:'Valve', href:'Settings' }[key] || 'Remove';
        if (f.type === 'button') f.value = 'Delete';
        if (f.type === 'status') for (const [state,pair] of Object.entries(f.variant))
          pair[1] = state.replaceAll('_',' ');
        continue;
      }
      if (f.type === 'button') f.title = actions[Object.values(f.vars)[0]];
      if (f.type === 'submit' && id !== 'boiler_ctrl') f.value = actions[Object.keys(f.vars || {})[0]] || 'Run';
      if (!key) continue;
      if (labels[key]) f.title = labels[key];
      if (variants[key]) f.variant = { ...variants[key] };
      if (f.placeholder) f.placeholder = id === 'opentherm' ? 'Leave blank to skip' : '';
      if (/^(air|floor)_addr_/.test(key))
        f.title = (key.startsWith('air') ? 'Air sensor ' : 'Floor or radiator sensor ') + key.at(-1);
      if (f.type !== 'input') continue;
      if (!f.number && !['floor_name','zone_name','enable_on_value','enable_off_value'].includes(key)) {
        const timeout = /^(air|floor)_(stale|degraded|offline)_s$/.exec(key);
        if (timeout) f.title = {stale:'Data expires after',degraded:'Limit heating after',offline:'Sensor offline after'}[timeout[2]]+' (s)';
        const [min,max,step='any'] = ranges[key] || (key.endsWith('_s') ? [0,key.startsWith('pump_') ? 3600 : 7200,1] : []);
        f.number = { min, max, step };
      }
    }
  }
  return page;
}

function heatingZone(slot) {
  return {
    zone_name:'Zone '+(slot+1), zone_enabled:0, setpoint_c:22, load_coefficient:1, supply_error_span_c:2,
    hyst_on_c:0.3, hyst_off_c:0.3, air_addr_1:'', air_addr_2:'', air_addr_3:'', air_aggregate:0,
    air_stale_s:120, air_degraded_s:300, air_offline_s:600, floor_addr_1:'', floor_addr_2:'', floor_addr_3:'',
    floor_aggregate:1, floor_max_c:32, floor_emergency_c:40, floor_stale_s:120, floor_degraded_s:300, floor_offline_s:600,
    valve_addr:'lfloor_heating.valve.'+slot, valve_type:0, valve_min_open_s:120, valve_min_close_s:120,
    valve_actuator_open_s:120, turbo_allowed:0, exercise_interval_days:0, exercise_duration_s:60,
    fallback_air_lost:2, fallback_floor_lost:1, fallback_both_lost:0, fallback_max_s:1800,
    backup_air_zone:-1, backup_floor_zone:-1, backup_setpoint_offset_c:1, backup_floor_margin_c:3
  };
}

function heatingState() {
  const saved = sessionStorage.getItem(heatingKey);
  if (saved) return JSON.parse(saved);
  return {
    floor_heating: {
      floor_name:'Ground floor', pump_addr:'lfloor_heating.pump', boiler_feedback_enabled:1,
      boiler_feedback_addr:'lboiler_ctrl.enable', boiler_feedback_stale_s:120, summer_mode:0, heating_control:'with_master',
      master_result_addr:'lboiler_ctrl.result', maintenance_delay_s:180, supply_min_c:25, supply_max_c:45,
      supply_max_turbo_c:50, supply_max_rate_c_per_min:2, pump_postrun_s:180, pump_startup_delay_s:180,
      pump_exercise_period_s:0, pump_exercise_duration_s:60, pump_min_run_s:60, pump_min_idle_s:120
    },
    zones:[
      { ...heatingZone(0), zone_name:'Kitchen', zone_enabled:1, air_addr_1:'lbme280.temp', floor_addr_1:'lds1820.1.temp' },
      { ...heatingZone(1), zone_name:'Living room', zone_enabled:1, air_addr_1:'lfloor_heating.remote.room_temperature' }
    ],
    boiler_ctrl: {
      summer_mode:0, enabled:1, enable_on_value:'255', enable_off_value:'0', out_enable_addr:'lboiler_transport.enable',
      out_supply_addr:'lboiler_transport.temperature', out_relative_addr:'lboiler_transport.relative',
      state_enable_addr:'lboiler_ctrl.enable', state_supply_addr:'lboiler_ctrl.temperature',
      state_relative_addr:'lboiler_ctrl.relative', state_turbo_addr:'lboiler_ctrl.turbo',
      state_mode_addr:'lboiler_ctrl.mode', state_quality_addr:'lboiler_ctrl.quality',
      feedback_enable_addr:'eboiler_ctrl.enable', feedback_supply_addr:'eboiler_ctrl.temperature',
      feedback_mode_addr:'eboiler_ctrl.mode', feedback_turbo_addr:'eboiler_ctrl.turbo',
      supply_min_c:25, supply_max_c:45, supply_turbo_c:50, supply_degraded_cap_c:32, supply_delta_c:0.5,
      load_capacity:10, relative_delta_percent:2, min_on_s:180, min_off_s:180, small_demand_delay_s:180,
      lower_hold_s:300, turbo_max_s:1800, turbo_cooldown_s:1800, publish_min_interval_s:30, publish_heartbeat_s:60,
      source:['Ground floor'], source_enabled:['1'], source_enable_addr:['lfloor_heating.boiler_enable'],
      source_supply_addr:['lfloor_heating.boiler_temperature'], source_load_addr:['lfloor_heating.heat_load'],
      source_relative_addr:['lfloor_heating.demand_percent'], source_turbo_addr:['lfloor_heating.turbo'],
      source_quality_addr:['lfloor_heating.quality'], source_stale_s:['120']
    },
    opentherm:{ dhw_enable:1, dhw_set:48, max_modulation:65, supply_set:40, until:0, scanned:false }
  };
}

function heatDemand(state) {
  return !state.floor_heating.summer_mode && state.zones.some(z => z.zone_enabled && z.setpoint_c > 21);
}

export function heatingSignals() {
  const state = heatingState();
  const demand = heatDemand(state);
  const enabled = demand && state.boiler_ctrl.enabled && state.boiler_ctrl.source_enabled.some((v,i) => v === '1' && state.boiler_ctrl.source_enable_addr[i]);
  return [
    ['floor_heating.boiler_enable','Heat request','event',Number(demand)],
    ['floor_heating.boiler_temperature','Requested supply','temperature',demand ? 35 : 0,'°C'],
    ['floor_heating.heat_load','Heat load','numeric',demand ? 1 : 0],
    ['floor_heating.demand_percent','Relative demand','numeric',demand ? 10 : 0,'%'],
    ['floor_heating.turbo','Turbo request','event',0],
    ['floor_heating.quality','Request quality','numeric',1],
    ['boiler_ctrl.enable','Boiler enabled','event',Number(enabled)],
    ['boiler_ctrl.result','Boiler control result','numeric',Number(enabled)]
  ].map(([code,name,kind,val,unit='']) => ({ key:'l'+code, code, name, kind, val, unit, route:'Heating' }));
}

function zoneSensors(z,type) {
  return [1,2,3].map(i => z[type+'_addr_'+i]).filter(Boolean);
}

function heatingValues(state,id,index) {
  const cfg = state[id];
  if (id === 'floor_heating_zone')
    return { ...state.zones[index], zone_index:index, zone_number:index+1, back_href:'#floor_heating', back_name:'Back to zones' };
  const demand = heatDemand(state);
  if (id === 'floor_heating') {
    const zones = state.zones.map((z,i) => {
      const air = zoneSensors(z,'air'), floor = zoneSensors(z,'floor');
      const open = z.until > Date.now() ? z.open : z.zone_enabled && !cfg.summer_mode && z.setpoint_c > 21;
      return { zone_index:i, zone:i+1, name:z.zone_name, href:'#floor_heating_zone:id='+i, href_name:'Configure',
        mode:[air.length?'Air':'',floor.length?'Floor':''].filter(Boolean).join(' + ') || '—',
        air:air.length ? '21.0' : '—', floor:floor.length ? '26.2' : '—', valve_state:open?'open':'closed' };
    });
    return { ...cfg, zones, zone_count:zones.length, config_ok:'Yes', save_error:'No', save_pending:'No',
      maintenance_status:cfg.heating_control.includes('maintenance')?'Enabled':'Disabled', pump_state:demand?'On':'Off',
      pump_cmd:cfg.feedbackReset?'Waiting for boiler feedback':demand?'Start':'Stop', pump_left_s:0, zone:0, cmd:'auto', dur:60 };
  }
  if (id === 'boiler_ctrl') {
    const sources = cfg.source.map((name,i) => {
      const enabled = cfg.source_enabled[i] === '1';
      const active = enabled && demand && !!cfg.source_enable_addr[i];
      return { name, source_index:i+1, enabled:enabled?'Yes':'No', active:active?'Yes':'No', degraded:'No',
        supply:active?'35':'—', heat_load:active?'1':'0', relative:active?'10':'0', turbo:'No', quality:'Good' };
    });
    const on = cfg.enabled && sources.some(row => row.active === 'Yes');
    return { ...cfg, sources, config_ok:'Yes', boiler_on:on?'Yes':'No', mode:on?'Heating':'Idle',
      turbo:'Off', supply:on?35:0, heat_load:on?1:0, relative:on?10:0, hold_left_s:0,
      last_publish_age_s:12, cycle_count:3, cycle_on_s:on?245:0, cycle_off_s:on?0:30 };
  }
  const on = cfg.until > Date.now();
  return { ...cfg, connected:'Connected (simulation)', rx_pin:4, tx_pin:5, heating_state:on?'Active':'Idle',
    flame_state:on?'On':'Off', fault_state:'None', dhw_temperature:'45 °C', exhaust_temperature:'36 °C',
    dhw_state:cfg.dhw_enable?'Enabled':'Disabled', dhw_set_readback:cfg.dhw_set === ''?'—':cfg.dhw_set+' °C',
    modulation_readback:cfg.max_modulation === ''?'—':cfg.max_modulation+' %', supply_readback:cfg.supply_set+' °C',
    scan_progress:cfg.scanned?'Complete':'Ready', scan_ids:cfg.scanned?'17, 25, 26':'—',
    scan_results:cfg.scanned?'3 simulated responses':'—', telemetry:'Supply 35 °C · Domestic hot water 45 °C',
    burner_stats:{ status_fresh:1, observed_starts:3, observed_cycles:3, short_cycles:1, incomplete:0,
      observed_s:900, avg_s:300, last_s:360, current_s:on?Math.floor((Date.now()-cfg.until+120000)/1000):0,
      min_s:120, max_s:420, min_modulation:15, max_modulation:60, ch_cycles:2, dhw_cycles:1, mixed_cycles:0, unknown_cycles:0 } };
}

function validateHeating(state) {
  const b = state.boiler_ctrl, f = state.floor_heating;
  if (b.supply_min_c < 5 || b.supply_min_c >= b.supply_max_c || b.supply_max_c > b.supply_turbo_c ||
      b.supply_turbo_c > 90 || b.supply_degraded_cap_c < b.supply_min_c || b.supply_degraded_cap_c > b.supply_max_c ||
      f.supply_min_c >= f.supply_max_c || f.supply_max_c > f.supply_max_turbo_c)
    throw Error('Check supply temperature limits.');
  if (b.load_capacity <= 0 || b.load_capacity > 10000 || b.publish_min_interval_s > b.publish_heartbeat_s)
    throw Error('Check boiler capacity and publish intervals.');
  state.zones.forEach((z,i) => {
    if (z.load_coefficient <= 0 || z.load_coefficient > 100) throw Error('Check the circuit load factor.');
    if (!z.zone_enabled) return;
    if (z.floor_max_c >= z.floor_emergency_c) throw Error('The emergency limit must exceed the floor limit.');
    if (!zoneSensors(z,'air').length && !zoneSensors(z,'floor').length) throw Error('Select a temperature sensor first.');
    for (const type of ['air','floor']) {
      const sensors = zoneSensors(z,type);
      if (new Set(sensors).size !== sensors.length) throw Error('Duplicate sensor.');
      const backup = z['backup_'+type+'_zone'];
      if (backup >= state.zones.length || backup === i) throw Error('Select another backup zone.');
      if (!z[type+'_stale_s'] || z[type+'_stale_s'] > z[type+'_degraded_s'] || z[type+'_degraded_s'] > z[type+'_offline_s'])
        throw Error('Check sensor timeouts.');
    }
  });
}

function saveHeatSources(cfg,p) {
  const rows = sourceFields.map(key => p.getAll(key+'[]').concat(p.getAll(key)));
  const n = rows[0].length;
  if (n > 4 || rows.some(row => row.length !== n)) throw Error('Check all source columns.');
  const used = [];
  for (let i=0; i<n; i++) {
    if (!rows.some((row,k) => k !== 1 && row[i].trim())) continue;
    if (!rows[0][i].trim() || !['0','1'].includes(rows[1][i])) throw Error('Check the source name and state.');
    if (rows.slice(2,8).some(row => row[i] && !row[i].startsWith('l'))) throw Error('Select a local signal.');
    const stale = Number(rows[8][i] || 120);
    if (!Number.isInteger(stale) || stale < 1 || stale > 7200) throw Error('Source timeout must be 1–7200 s.');
    rows[8][i] = String(stale);
    used.push(i);
  }
  sourceFields.forEach((key,k) => { cfg[key] = used.map(i => rows[k][i]); });
}

function saveHeating(state,id,index,p) {
  const cfg = id === 'floor_heating_zone' ? state.zones[index] : state[id];
  if (id === 'boiler_ctrl' && p.has('save_sources')) {
    if (p.get('save_sources') === '1' && p.get('clear_sources') === '1' && p.size === 2)
      return saveHeatSources(cfg,p);
    if (!p.has('source[]') && !p.has('source')) throw Error('Incomplete sources.');
  }
  const page = heatingPage(id);
  const fields = page.data.filter(b => b.type === 'form').flatMap(b => b.data);
  const commands = new Set(fields.flatMap(f => Object.keys(f.vars || {})));
  if (id === 'floor_heating' && p.has('delete_zone')) {
    const pos = p.get('zone_index');
    if (!/^\d+$/.test(pos) || state.zones[pos]?.zone_name !== p.get('name')) throw Error('Refresh the zone list.');
    state.zones.splice(Number(pos),1);
    for (const z of state.zones) for (const k of ['backup_air_zone','backup_floor_zone']) {
      if (z[k] === Number(pos)) z[k] = -1;
      else if (z[k] > Number(pos)) z[k]--;
    }
    return;
  }
  for (const [key,value] of p) {
    if (/[<>]/.test(value)) throw Error('Invalid character.');
    if (id === 'boiler_ctrl' && p.has('save_sources') && sourceFields.includes(key.replace(/\[\]$/,''))) continue;
    if (p.getAll(key).length !== 1) throw Error('Duplicate field.');
    if (commands.has(key)) {
      if (!fields.some(f => f.vars && Object.hasOwn(f.vars,key) && String(f.vars[key]) === value)) throw Error('Invalid command.');
      continue;
    }
    if (id === 'floor_heating_zone' && key === 'zone_index' && value === String(index)) continue;
    const field = fields.find(f => f.name === key && ['signal','input','select'].includes(f.type));
    if (!field) throw Error('Unknown or read-only field.');
    if (field.variant && !Object.hasOwn(field.variant,value)) throw Error('Invalid option.');
    if (field.type === 'signal' && value && !value.startsWith('l')) throw Error('Select a local signal.');
    if (field.number) {
      if (value === '' && ['dhw_set','max_modulation'].includes(key)) { cfg[key] = ''; continue; }
      const num = Number(value);
      const { min,max,step } = field.number;
      if (!value.trim() || !Number.isFinite(num) || num < min || num > max || (step === 1 && !Number.isInteger(num)))
        throw Error('Check '+field.title+'.');
      cfg[key] = num;
    } else cfg[key] = field.variant && typeof cfg[key] === 'number' ? Number(value) : value;
  }
  if (id === 'boiler_ctrl' && p.has('save_sources')) saveHeatSources(cfg,p);
  if (id === 'opentherm') {
    if (p.get('heating_action') === 'on' && !p.has('supply_set')) throw Error('Enter a supply setpoint.');
    if (p.has('heating_action')) cfg.until = p.get('heating_action') === 'on' ? Date.now()+120000 : 0;
    if (p.get('scan_action') === 'start') cfg.scanned = true;
  }
  if (id === 'floor_heating') {
    if (p.has('reset_boiler_feedback')) cfg.feedbackReset = true;
    if (p.has('add_zone')) {
      if (state.zones.length >= 12) throw Error('Maximum zone count reached.');
      let slot = 0;
      while (state.zones.some(z => z.valve_addr === 'lfloor_heating.valve.' + slot)) slot++;
      const next = heatingZone(slot);
      state.zones.push(next);
    }
    if (p.has('cmd')) {
      const z = state.zones[cfg.zone];
      if (!z) throw Error('Unknown zone.');
      z.open = ['open','exercise'].includes(cfg.cmd);
      const seconds = cfg.cmd === 'exercise' ? z.exercise_duration_s : cfg.dur;
      z.until = ['auto','reset_fault'].includes(cfg.cmd) ? 0 : Date.now()+seconds*1000;
    }
  }
  if (p.has('summer_mode')) state.floor_heating.summer_mode = state.boiler_ctrl.summer_mode = cfg.summer_mode;
}

export function heatingSettings(path,body,search='') {
  const schema = /^\/pages\/(floor_heating(?:_zone)?|boiler_ctrl|opentherm)\.json$/.exec(path);
  if (schema) return body ? { err:'Read-only template.' } : heatingPage(schema[1]);
  if (!['/floor_heating','/boiler_ctrl','/opentherm'].includes(path)) return null;
  try {
    const state = heatingState();
    const p = new URLSearchParams(body || '');
    const raw = new URLSearchParams(search).get('id') ?? p.get('zone_index');
    const zone = path === '/floor_heating' && !p.has('delete_zone') && (raw !== null || p.has('save_zone'));
    const id = zone ? 'floor_heating_zone' : path.slice(1);
    if (zone && (!/^\d+$/.test(raw) || !state.zones[raw])) throw Error('Unknown zone.');
    const index = Number(raw);
    if (!body) return heatingValues(state,id,index);
    saveHeating(state,id,index,p);
    validateHeating(state);
    sessionStorage.setItem(heatingKey,JSON.stringify(state));
    return { ...heatingValues(state,id,index), refresh:true, msg:'Simulation updated in this tab.' };
  } catch (error) {
    return { err:error.message };
  }
}

export function resetHeating() {
  sessionStorage.removeItem(heatingKey);
}
