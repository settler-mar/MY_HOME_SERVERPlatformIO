import { groupPorts } from '../group-ports.mjs';
import templates from './templates.cjs';
// Модель RS-485 и Link. Команды изменяют только состояние текущей вкладки.
const busStorage = 'my-home.dev.buses.v1.';
const busTypes = ['air_control', 'curtain', 'device', 'nt38d01', 'relay'];
const busModels = ['Air Control', 'Curtain', 'NT18B07 (7-channel)', 'NT38D01 (1-channel)', 'Modbus Relay'];
const linkRoles = ['Standard', 'Floor controller', 'Heating arbiter', 'Room sensor'];
const linkDirections = ['Receive', 'Transmit'];
const linkFormats = ['Integer', 'Temperature / decimal', 'On / off'];
const busTemplates = ['my_485', 'my_home_link', ...busTypes.map(type => 'my_485_'+type)];

function busTemplate(id) {
  const page = structuredClone(templates[id]);
  if (id === 'my_home_link') {
    groupPorts(page);
    page.ports = true;
    page.title = 'MY_HOME Link';
    delete page.info;
    // Прямой обмен между узлами. Поля настройки тем MQTT не отправляем.
    const labels = {
      status_message:'Status', node_id:'Node ID', node_uid:'Hardware ID', local_ip:'Local IP',
      pairing_remaining:'Discovery time left (s)', node_name:'Node name', node_role:'Node role',
      udp_port:'UDP port', state_interval:'UDP state interval (s)', mqtt_interval:'MQTT backup interval (s)',
      udp_failover_timeout:'Failover delay (s)', offline_timeout:'Offline timeout (s)',
      discovered:'Discovered nodes', peers:'Paired nodes', channels:'Channel assignments', channel:'Channels',
      channel_id:'Channel', direction:'Direction', value_type:'Value type', address:'Local signal',
      direction_text:'Direction', mode_text:'Mode', purpose:'Purpose', source_text:'Source',
      current_value:'Value', quality:'Quality'
    };
    const actions = { 0:'Stop discovery', 1:'Discover nodes (90 s)', 7:'Save channels' };
    const variants = { node_role:linkRoles, direction:linkDirections, value_type:linkFormats };
    function adapt(items) {
      return items.filter(f => !['mqtt_backup','bridge_address','command_address'].includes(f.name)).map(f => {
        if (f.name && labels[f.name]) f.title = labels[f.name];
        if (variants[f.name]) f.variant = { ...variants[f.name] };
        if (f.vars?.save_settings) f.value = 'Save settings';
        if (actions[f.vars?.command]) f.value = actions[f.vars.command];
        return f;
      });
    }
    page.types.channel = adapt(page.types.channel);
    page.data = adapt(page.data);
    for (const group of page.data) {
      delete group.info;
      if (group.type === 'form' && group.title) group.title = 'Data channels';
      group.data = adapt(group.data);
    }
  } else {
    if (page.types?.rs485_device) {
      page.types.rs485_device = page.types.rs485_device.filter(f => f.name !== 'mqtt_prefix');
      const type = page.types.rs485_device.find(f => f.name === 'device_type');
      Object.assign(type,{ title:'Device type', variant:{ ...busModels } });
    }
    for (const group of page.data) {
      group.data = group.data.filter(f => f.name !== 'mqtt_prefix');
      for (const field of group.data) if (field.type === 'hidden') field.title = false;
    }
    if (id === 'my_485') page.data[0].data.push({type:'href', title:false, name:'custom_href', description:'custom_href_name'});
    if (id === 'my_485_device' || id === 'my_485_nt38d01') {
      // Скорость должна уйти вместе с именем при сохранении.
      const status = page.data[0].data;
      const [speed] = status.splice(status.findIndex(f => f.name === 'baudrate'), 1);
      page.data[1].data.splice(-1, 0, speed);
    }
  }
  return page;
}

function busCheck(condition, message = 'Check the form fields.') {
  if (!condition) throw Error(message);
}
function busInt(value, min, max) {
  busCheck(/^\d+$/.test(value) && Number(value) >= min && Number(value) <= max,
    'Enter a whole number from ' + min + ' to ' + max + '.');
  return Number(value);
}
function busName(value, max = 48) {
  const name = value?.trim();
  busCheck(name && !/[<>\u0000-\u001f]/.test(name) && encodeURIComponent(name).replace(/%../g,'x').length <= max,
    'Check the device name.');
  return name;
}

function busDevice(address, device_type, name) {
  const device = { address, device_type, name };
  if (device_type === 1) Object.assign(device,{ curtain_inverted:0, position:40, state:'Stopped' });
  if (device_type === 2 || device_type === 3) {
    const channel_count = device_type === 2 ? 7 : 1;
    Object.assign(device,{ channel_count, baudrate:9600, channel_mask:(1 << channel_count) - 1, poll_interval:5 });
  }
  if (device_type === 4) Object.assign(device,{ channel_count:2, outputs:Array(8).fill(0) });
  return device;
}

function initialBus() {
  return {
    bus_revision:1, mode:0, factory_address_mode:0, response_timeout:500, polling_interval:5,
    retry_first_s:10, retry_next_s:30, retry_max_s:60, discovered_devices:[],
    devices:[busDevice(1,1,'Window curtain'),busDevice(2,4,'Lights'),busDevice(3,2,'Floor probes'),
      busDevice(4,3,'Outdoor probe'),busDevice(5,0,'Ventilation')]
  };
}

function busList(s) {
  const devices = s.devices.map(d => ({
    address:d.address, device_type:d.device_type, device_type_text:busModels[d.device_type],
    name:d.name, online:'Yes', last_seen:'1 s', href:'#my_485_'+busTypes[d.device_type]+':id='+d.address,
    href_name:'Open', summary:d.device_type === 1 ? d.position+'%' : d.channel_count ? d.channel_count+' ch' : 'Active'
  }));
  return { ...s, devices, status_message:s.factory_address_mode ? 'Factory address assignment enabled' : 'Active',
    device_count:devices.length, mode_text:s.mode ? 'Discovery' : 'Normal', local_mode:'my_485.mode',
    custom_href:'#my_485_custom', custom_href_name:'Custom Modbus RTU (simulation)',
    bus_requests:1024, bus_timeouts:2, bus_wait_ms:30720, queue_depth:0, queue_full:0,
    serial_port:'UART2', baudrate:9600, device:devices.map(d => d.address),
    device_device_type:devices.map(d => d.device_type), device_name:devices.map(d => d.name),
    device_href:devices.map(d => d.href), device_href_name:devices.map(d => d.href_name) };
}

function editBus(s, p) {
  const command = p.get('command');
  if (p.has('save_settings')) {
    s.response_timeout = busInt(p.get('response_timeout'),100,10000);
    for (const key of ['polling_interval','retry_first_s','retry_next_s','retry_max_s'])
      s[key] = busInt(p.get(key),1,3600);
    busCheck(s.retry_first_s <= s.retry_next_s && s.retry_next_s <= s.retry_max_s,'Check the retry order.');
  } else if (p.has('save_devices')) {
    const column = name => p.getAll(name+'[]').concat(p.getAll(name));
    const addresses = column('device'), types = column('device_device_type'), names = column('device_name');
    busCheck(addresses.length > 0 && addresses.length <= 16 && addresses.length === types.length &&
      addresses.length === names.length,'Check the device list.');
    const seen = new Set();
    s.devices = addresses.map((addr,i) => {
      if (addr === '' && !names[i]) return null;
      const type = busInt(types[i],0,4);
      const address = busInt(addr,1,type === 4 ? 247 : 254);
      busCheck(!seen.has(address),'Duplicate RS-485 address.');
      seen.add(address);
      const current = s.devices.find(d => d.address === address);
      busCheck(!current || current.device_type === type,'Remove the previous device before changing its type.');
      const name = busName(names[i] || 'Device '+address);
      return current ? { ...current, name } : busDevice(address,type,name);
    }).filter(Boolean);
    busCheck(s.devices.length,'Register at least one device.');
  } else if (command === '9') s.factory_address_mode = busInt(p.get('factory_address_mode'),0,1);
  else if (['0','7','10'].includes(command)) {
    s.mode = command === '0' ? busInt(p.get('mode'),0,1) : 1;
    const type = command === '10' ? 4 : 0;
    s.discovered_devices = s.mode ? [{ uid:'SIM-'+type, device_type:busModels[type], firmware:'Mock', last_seen:'1 s',
      bus_revision:s.bus_revision+1 }] : [];
  } else if (command === '6') {
    busCheck(s.devices.length < 16 && s.discovered_devices.some(d => d.uid === p.get('uid')),'Device unavailable.');
    let address = 1;
    while (s.devices.some(d => d.address === address)) address++;
    s.devices.push(busDevice(address,p.get('uid') === 'SIM-4' ? 4 : 0,'Device '+address));
    s.discovered_devices = [];
  } else throw Error('Unknown bus command.');
}

function busDetail(s, d) {
  const result = { ...d, bus_revision:s.bus_revision, id:d.address, device_type_text:busModels[d.device_type],
    href:'#my_485', back:'RS-485 bus', online:'Yes', last_seen:1, new_address:'' };
  if (d.device_type === 1)
    Object.assign(result,{ set_position:d.position, target_position:d.position, error:'None' });
  if (d.device_type === 4) d.outputs.forEach((v,i) => {
    result['input'+(i+1)] = i < d.channel_count ? 'Off' : '—';
    result['output'+(i+1)] = i < d.channel_count ? (v ? 'On' : 'Off') : '—';
  });
  if (d.channel_mask) {
    result.temperature_channels = Array.from({length:d.channel_count},(_,i) => {
      const key = 'correction_'+(i+1), raw = 20 + i / 2;
      const active = d.channel_mask & (1 << i);
      result[key] = (d[key] || 0).toFixed(1);
      return { channel:i+1, enabled:active ? 'Yes' : 'No', correction:result[key],
        raw:active ? raw.toFixed(1) : '—', value:active ? (raw + (d[key] || 0)).toFixed(1) : '—' };
    });
  }
  return result;
}

function editBusDetail(s,d,p) {
  const command = p.get('command');
  if (command === '2') {
    s.devices = s.devices.filter(item => item !== d);
    return '#my_485';
  }
  if (command === '5') {
    d.name = busName(p.get('name'));
    if (d.device_type === 1) d.curtain_inverted = busInt(p.get('curtain_inverted'),0,1);
    if (d.device_type === 4) {
      d.channel_count = busInt(p.get('channel_count'),1,8);
      busCheck([1,2,4,8].includes(d.channel_count));
    }
    if (d.channel_mask) {
      d.baudrate = busInt(p.get('baudrate'),0,9600);
      busCheck([0,4800,9600].includes(d.baudrate));
    }
  } else if (command === '8' && d.channel_count) {
    const address = busInt(p.get('new_address'),1,d.device_type === 4 ? 247 : 254);
    busCheck(!s.devices.some(item => item.address === address),'Address is already in use.');
    d.address = address;
    return '#my_485';
  } else if (command === '4' && d.device_type === 1) {
    const action = p.get('action');
    busCheck(['SET_POS','OPEN','CLOSE','STOP'].includes(action));
    if (action !== 'STOP') d.position = action === 'SET_POS' ? busInt(p.get('set_position'),0,100) : action === 'OPEN' ? 100 : 0;
    d.state = action === 'STOP' ? 'Stopped' : d.position === 0 ? 'Closed' : d.position === 100 ? 'Open' : 'Stopped';
  } else if (command === '10' && d.device_type === 4) {
    d.outputs[busInt(p.get('channel'),1,d.channel_count)-1] = busInt(p.get('state'),0,1);
  } else if (p.has('save_temperature') && d.channel_mask) {
    d.channel_mask = busInt(p.get('channel_mask'),1,(1 << d.channel_count)-1);
    d.poll_interval = busInt(p.get('poll_interval'),1,3600);
    for (let i=1; i<=d.channel_count; i++) {
      const key = 'correction_'+i, value = p.get(key);
      busCheck(/^[+-]?\d+(\.\d)?$/.test(value) && Math.abs(Number(value)) <= 50,'Check channel correction '+i+'.');
      d[key] = Number(value);
    }
  } else throw Error('Unsupported device command.');
}

function initialLink() {
  return { link_revision:1, node_name:'Main board', node_role:0, state_interval:2, mqtt_interval:5,
    udp_failover_timeout:10, offline_timeout:20, until:0, peers:[243], channels:[
      { slot:0, peer:243, channel_id:1, direction:0, value_type:1, address:'lfloor_heating.remote.room_temperature' },
      { slot:1, peer:243, channel_id:3, direction:0, value_type:1, address:'lfloor_heating.remote.setpoint' },
      { slot:2, peer:243, channel_id:4, direction:1, value_type:2, address:'lfloor_heating.remote.relay' }
    ] };
}
function linkData(s) {
  const pairing_remaining = Math.max(0,Math.ceil((s.until-Date.now())/1000));
  const peer = node_id => ({ node_id, name:node_id === 243 ? 'Living room' : 'Room sensor',
    uid:'SIM-'+node_id, role:linkRoles[node_id === 243 ? 1 : 3], ip:'192.0.2.'+node_id, link_revision:s.link_revision });
  const values = { ...s, pairing_remaining, node_id:25, node_uid:'SIM-25', local_ip:'192.0.2.25', udp_port:19777,
    status_message:pairing_remaining ? 'Discovering nodes' : 'UDP active',
    discovered:pairing_remaining ? [243,49].filter(id => !s.peers.includes(id)).map(peer) : [],
    peers:s.peers.map(id => ({ ...peer(id), online:'Yes', degraded:'No', transport:'UDP', compatible:'Yes',
      authenticated:'Yes', last_seen:1, failovers:0 })),
    channel:s.channels.map(c => c.peer),
    channels:s.channels.map(c => ({ ...c, peer_text:peer(c.peer).name+' · '+c.peer,
      direction_text:linkDirections[c.direction], mode_text:'UDP', purpose:linkFormats[c.value_type],
      source_text:c.direction ? s.node_name : peer(c.peer).name, quality:'Simulated',
      current_value:({ 'lfloor_heating.remote.room_temperature':'22.3', 'lfloor_heating.remote.setpoint':'29', 'lfloor_heating.remote.relay':'Off' })[c.address] ?? '—' })) };
  for (const key of ['slot','channel_id','direction','value_type','address'])
    values['channel_'+key] = s.channels.map(c => c[key]);
  return values;
}

function saveLinkRows(s,p) {
  const count = busInt(p.get('row_count'),0,24);
  const deleted = busInt(p.get('deleted_mask'),0,0xffffff);
  busCheck(p.get('operation') === (count ? 'replace' : 'clear'));
  const fields = ['slot','action','peer','channel_id','direction','value_type','address'];
  const columns = {};
  for (const key of fields) {
    columns[key] = p.getAll(key === 'peer' ? 'channel' : 'channel_'+key);
    busCheck(columns[key].length === count,'Incomplete channel list.');
  }
  const occupied = s.channels.reduce((mask,c) => mask | (1 << c.slot),0);
  let seen = 0;
  const next = [];
  for (let i=0; i<count; i++) {
    const peer = busInt(columns.peer[i],1,4294967295);
    const channel_id = busInt(columns.channel_id[i],1,255);
    const direction = busInt(columns.direction[i],0,1);
    const value_type = busInt(columns.value_type[i],0,2);
    const address = columns.address[i] || 'llink.'+peer+'.'+channel_id+'.'+(direction ? 'tx' : 'rx');
    busCheck(s.peers.includes(peer),'Select a paired node.');
    busCheck(/^l[\w.:=-]{1,38}$/.test(address),'Select a local signal.');
    const action = columns.action[i];
    const slot = action === 'add' ? null : busInt(columns.slot[i],0,23);
    if (slot == null) busCheck(columns.slot[i] === 'new');
    else {
      const old = s.channels.find(c => c.slot === slot);
      busCheck(old && old.peer === peer && old.channel_id === channel_id && old.direction === direction &&
        !(seen & (1 << slot)) && !(deleted & (1 << slot)),'Channel list changed. Reload the page.');
      busCheck(action === 'edit' || (action === 'keep' && old.address === address && old.value_type === value_type));
      seen |= 1 << slot;
    }
    for (const other of next) {
      busCheck(other.peer !== peer || other.channel_id !== channel_id || other.direction !== direction,
        'Duplicate channel for this node and direction.');
      if (other.address === address)
        busCheck(other.value_type === value_type && (direction || other.direction),'Signal already assigned.');
    }
    next.push({ slot, peer, channel_id, direction, value_type, address });
  }
  busCheck((seen | deleted) === occupied,'Channel list incomplete.');
  for (const row of next) if (row.slot == null) {
    let slot = 0;
    while (seen & (1 << slot)) slot++;
    row.slot = slot;
    seen |= 1 << slot;
  }
  s.channels = next;
}

function editLink(s,p) {
  const cmd = p.get('command');
  if (cmd === '0' || cmd === '1') {
    s.until = cmd === '1' ? Date.now()+90000 : 0;
    return;
  }
  busCheck(p.get('link_revision') === String(s.link_revision),'Link settings changed. Reload the page.');
  if (p.has('save_settings')) {
    s.node_name = busName(p.get('node_name'),23);
    s.node_role = busInt(p.get('node_role'),0,3);
    s.state_interval = busInt(p.get('state_interval'),1,3600);
    s.mqtt_interval = busInt(p.get('mqtt_interval'),1,3600);
    s.udp_failover_timeout = busInt(p.get('udp_failover_timeout'),3,3600);
    s.offline_timeout = busInt(p.get('offline_timeout'),s.udp_failover_timeout,7200);
  } else if (cmd === '2' || cmd === '3') {
    const id = busInt(p.get('node_id'),1,4294967295);
    if (cmd === '2') {
      busCheck(linkData(s).discovered.some(d => d.node_id === id),'Discover the node first.');
      s.peers.push(id);
    } else {
      busCheck(s.peers.includes(id));
      busCheck(!s.channels.some(c => c.peer === id),'Remove linked channels first.');
      s.peers = s.peers.filter(peer => peer !== id);
    }
  } else if (cmd === '7') saveLinkRows(s,p);
  else throw Error('Unknown Link command.');
  s.link_revision++;
}

export function resetBuses() {
  sessionStorage.removeItem(busStorage+'rs485');
  sessionStorage.removeItem(busStorage+'link');
}

export function busSettings(path, body, search = '') {
  const schema = path.startsWith('/pages/') && path.endsWith('.json');
  const id = schema ? path.slice(7,-5) : path.slice(1);
  if (!busTemplates.includes(id)) return null;
  if (schema) return body ? { err:'Read-only schema.' } : busTemplate(id);
  try {
    const link = id === 'my_home_link';
    const key = busStorage + (link ? 'link' : 'rs485');
    const state = JSON.parse(sessionStorage.getItem(key)) || (link ? initialLink() : initialBus());
    const p = new URLSearchParams(body);
    const response = { refresh:true, msg:'Updated in this tab.' };
    if (body) {
      const operations = ['command','save_devices','save_settings','save_temperature'];
      busCheck(operations.reduce((n,k) => n+p.getAll(k).length,0) === 1);
      for (const name of operations.slice(1)) if (p.has(name)) busCheck(p.get(name) === '1');
      busCheck(![...p.keys()].some(k => /^(device_|channel_)?(mqtt_prefix|mqtt_backup|bridge_address|command_address)(\[\])?$/.test(k)));
    }
    if (link) {
      if (!body) return linkData(state);
      editLink(state,p);
      response.link_revision = state.link_revision;
    } else {
      if (body) busCheck(p.get('bus_revision') === String(state.bus_revision),'Bus settings changed. Reload the page.');
      if (id === 'my_485') {
        if (!body) return busList(state);
        editBus(state,p);
        response.discovered_devices = state.discovered_devices;
      } else {
        const query = new URLSearchParams(search);
        const address = busInt(query.get('id') ?? p.get('id'),1,254);
        const device = state.devices.find(d => d.address === address && id === 'my_485_'+busTypes[d.device_type]);
        busCheck(device,'Open a registered device from the bus page.');
        if (!body) return busDetail(state,device);
        busCheck(p.get('id') === String(address) || (query.has('id') && !p.has('id')));
        response.openBus = editBusDetail(state,device,p);
        if (response.openBus) response.refresh = false;
      }
      response.bus_revision = ++state.bus_revision;
      for (const d of state.discovered_devices) d.bus_revision = state.bus_revision;
    }
    sessionStorage.setItem(key,JSON.stringify(state));
    return response;
  } catch (error) {
    return { err:error.message };
  }
}
