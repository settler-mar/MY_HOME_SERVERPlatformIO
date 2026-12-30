export const gpioKey = 'my-home.dev.gpio';
const gpioPins = [0,1,4];
const gpioFields = { role:'role', invert_:'invert', mode:'pulse' };
export function gpioSettings() {
  const { publish, ...saved } = JSON.parse(sessionStorage.getItem(gpioKey)) || {};
  return { role0:0, role1:1, role4:0, invert0:0, invert1:0, invert4:0,
    pulse0:0, pulse1:0, pulse4:0, ...saved };
}

export function gpioFormValues(live = {}) {
  const settings = gpioSettings();
  const result = { id:'gpio', local_name:'gpio' };
  // Как в GPIO_EXP_Model, элементы массивов содержат маски выбранных каналов.
  const masks = test => gpioPins.filter(test).map(pin => 1 << pin);
  result.val = masks(pin => Number(live['gpio.' + pin] ?? (pin === 4 ? 0 : 255)) !== 0);
  for (const [name,prefix] of Object.entries(gpioFields))
    result[name] = masks(pin => settings[prefix + pin]);
  return result;
}

export function saveGpio(body, state, rules) {
  const params = new URLSearchParams(body);
  if (params.get('id') !== 'gpio' || params.getAll('id').length !== 1)
    return { err:'Проверьте идентификатор GPIO.' };
  const next = gpioSettings();
  for (const [name,prefix] of Object.entries(gpioFields)) {
    const selected = [...params.getAll(name), ...params.getAll(name + '[]')];
    if (new Set(selected).size !== selected.length ||
        selected.some(value => !gpioPins.some(pin => String(1 << pin) === value)))
      return { err:'Проверьте номера каналов GPIO.' };
    for (const pin of gpioPins) next[prefix + pin] = Number(selected.includes(String(1 << pin)));
  }
  for (const i of gpioPins) {
    const key = (29 << 26) | (i << 14) | 7;
    const address = 'lgpio.' + i;
    const used = rules.mode_param.some(raw => {
      const p = typeof raw === 'string' ? JSON.parse(raw || '{}') : raw;
      return [p.addr_out,p.out_left,p.out_right,...(p.values_out || [])].includes(address);
    });
    if (next['role' + i] && (used || state.termost.output === key))
      return { err:'GPIO ' + i + ' принимает команды. Сначала измените назначение.' };
    if (!next['role' + i] && state.termost.trigger === key)
      return { err:'GPIO ' + i + ' используется как вход термостата.' };
  }
  sessionStorage.setItem(gpioKey, JSON.stringify(next));
  return { msg:'Настройки GPIO сохранены в этой вкладке' };
}

const legacy = ['/config-ethernet','/config','/ws-didgi','/fpm','/ina3221','/ha_discovery'];
const storageKey = path => 'my-home.dev.forms' + path;
export function clearForms() {
  for (const path of legacy) sessionStorage.removeItem(storageKey(path));
}

export function legacySettings(path, body) {
  if (!legacy.includes(path)) return null;
  const saved = JSON.parse(sessionStorage.getItem(storageKey(path))) || {};
  delete saved.publish;
  if (path === '/config-ethernet') {
    const defaults = { eth_status:'Simulated',eth_ip_current:'192.0.2.25',eth_mac:'02:00:00:00:00:01',
      network_priority:'ALL',eth_timeout_no_cable:5,eth_timeout_no_ip:10,eth_ip:'',eth_gateway:'',eth_subnet:'',eth_dns:'',
      notice:'Changes affect this tab only.' };
    if (!body) return { ...defaults, ...saved };
    const p = new URLSearchParams(body);
    if (!['ALL','ETH','WIFI','ETH_ONLY','WIFI_ONLY'].includes(p.get('network_priority'))) return {err:'Check network priority.'};
    for (const key of ['eth_timeout_no_cable','eth_timeout_no_ip','eth_ip','eth_gateway','eth_subnet','eth_dns']) {
      const value=p.get(key);
      if (value == null || (key.startsWith('eth_timeout') ? !/^[0-9]{1,5}$/.test(value) :
        value && (value.split('.').length!==4 || value.split('.').some(v=>!/^[0-9]{1,3}$/.test(v)||Number(v)>255))))
        return {err:'Check '+key};
      saved[key]=value;
    }
    saved.network_priority=p.get('network_priority');
    sessionStorage.setItem(storageKey(path),JSON.stringify(saved));
    return {msg:'Ethernet settings saved in this tab.'};
  }
  if (path === '/fpm') {
    const slots=new Set(saved.slotIds || [1,2]);
    if (!body) return {...saved,slots:[...slots].join(', ') || 'None'};
    const p=new URLSearchParams(body);
    if (p.has('command')) {
      const command=p.get('command'), slot=Number(p.get('finger'));
      if (!['0','1','2','3'].includes(command)) return {err:'Unknown action.'};
      if (['0','1'].includes(command) && (!Number.isInteger(slot)||slot<1||slot>127)) return {err:'Select slot 1–127.'};
      if (command==='0') slots.delete(slot);
      if (command==='1') slots.add(slot);
      if (command==='2') slots.clear();
      saved.slotIds=[...slots].sort((a,b)=>a-b);
      sessionStorage.setItem(storageKey(path),JSON.stringify(saved));
      return {msg:'Simulation complete.', slots:saved.slotIds.join(', ') || 'None'};
    }
  }
  if (!body) return saved;
  const params = new URLSearchParams(body);
  if (params.has('command') || (path === '/config' && !params.has('name')))
    return { err:'Аппаратные команды и запись сети отключены на стенде.' };
  if (path === '/ha_discovery') {
    if (!params.has('save_settings')) return { err:'Публикация на стенде отключена.' };
    saved.publications = JSON.parse(params.get('publications'));
    saved.prefix = params.get('prefix');
    saved.enabled = params.get('enabled') === '1';
  } else {
    for (const key of new Set(params.keys())) {
      const name = key.replace(/\[\]$/, '');
      if (!/^[a-z][a-z_0-9]*$/.test(name) || ['constructor','mqtt','publish','ports','mode','url'].includes(name)) continue;
      if (path === '/config' && !['name','hostname','temp_interval','update_dir','update_file'].includes(name)) continue;
      saved[name] = name === key ? params.get(key) : params.getAll(key);
    }
  }
  sessionStorage.setItem(storageKey(path), JSON.stringify(saved));
  return { ...saved, msg:'Настройки сохранены в этой вкладке' };
}
