// Пустая строка отключает связь. При отсутствии ячейки не открываем редактор.
function checkColumns(values, count, limit, fields) {
  if (!Number.isInteger(count) || count < 0 || count > limit) throw Error('Incomplete row count');
  for (const [name,valid] of Object.entries(fields)) {
    const column = values[name];
    if (!Array.isArray(column) || column.length !== count) throw Error('Incomplete column ' + name);
    for (let i = 0; i < count; i++)
      if (!valid(column[i])) throw Error('Incomplete cell ' + name);
  }
}

function checkGroup(page, values) {
  const text = value => typeof value === 'string';
  const integer = Number.isInteger;
  if (page.url === '/boiler_ctrl') {
    checkColumns(values,values.source_count,4,{
      source:text, source_enabled:v => v === 0 || v === 1, source_stale_s:integer,
      source_enable_addr:text, source_supply_addr:text, source_load_addr:text,
      source_relative_addr:text, source_turbo_addr:text, source_quality_addr:text
    });
  }
  if (page.url === '/floor_heating') {
    if (page.data.some(block => block.data.some(f => f.vars?.save_zone))) {
      if (!integer(values.zone_count) || values.zone_count > 12 || !integer(values.zone_index) ||
          values.zone_index < 0 || values.zone_index >= values.zone_count || !text(values.valve_addr))
        throw Error('Incomplete zone');
      for (let i = 1; i <= 3; i++)
        if (!text(values['air_addr_'+i]) || !text(values['floor_addr_'+i])) throw Error('Incomplete sensors');
    } else if (!text(values.pump_addr) || !text(values.master_result_addr) || !text(values.boiler_feedback_addr))
      throw Error('Incomplete floor');
  }
  if (page.url === '/my_home_link') {
    const count = values.channels?.length;
    const fields = {channel_slot:v => integer(v) && v >= 0 && v < 24, channel:text,
      channel_channel_id:integer, channel_direction:integer, channel_value_type:integer,
      channel_address:v => text(v) && v.length > 0};
    if (page.types.channel.some(f => f.name === 'bridge_address')) {
      fields.channel_bridge_address = text;
      fields.channel_command_address = text;
    }
    checkColumns(values,count,24,fields);
    if (!values.link_revision || !Array.isArray(values.channels) || new Set(values.channel_slot).size !== count)
      throw Error('Incomplete channels');
    for (let i = 0; i < count; i++) {
      const row = values.channels[i];
      if (!row || row.peer_id !== values.channel[i] || row.channel_id !== values.channel_channel_id[i] ||
          row.direction !== values.channel_direction[i] || row.value_type !== values.channel_value_type[i] ||
          row.address !== values.channel_address[i]) throw Error('Incomplete channel');
    }
  }
}

// Групповые формы используют одну схему связей в модели и на плате.
export function groupPorts(page, values) {
  if (values !== undefined) checkGroup(page,values);
  if (page.url === '/my_home_link') {
    const field = page.types?.channel?.find(f => f.name === 'address');
    if (field) Object.assign(field,{ type:'signal', kinds:['temperature','numeric','event','text','command'],
      empty:'Create local address', preserve:true });
    return;
  }
  if (page.url !== '/floor_heating' && page.url !== '/boiler_ctrl') return;
  const signal = (f,kinds) => Object.assign(f,{ type:'signal', kinds, empty:'Not connected', preserve:true });
  for (const f of page.types?.source || []) {
    if (f.name?.endsWith('_addr')) signal(f, f.name === 'supply_addr' ? ['temperature','numeric'] : ['event','numeric','text']);
  }
  for (const block of page.data) {
    if (block.type !== 'form') continue;
    block.data = block.data.filter(f => f.name !== 'ha_mqtt_prefix' && f.value !== 'Save status addresses');
    if (block.data.some(f => f.vars?.save_zone) && !block.data.some(f => f.name === 'zone_index'))
      block.data.unshift({ type:'hidden', name:'zone_index', title:false });
    for (const f of block.data) {
      if (f.type !== 'input') continue;
      const key = f.name;
      if (/^(out_|state_|feedback_).*_addr$/.test(key) || ['pump_addr','valve_addr'].includes(key)) {
        f.type = 'text';
        if (values?.[key] === '' && !/^(state_|feedback_)/.test(key)) {
          const unit = {out_supply_addr:'°C',out_relative_addr:'%'}[key];
          signal(f, unit ? ['number'] : ['command']);
          f.direction = 'out';
          if (unit) f.unit = unit;
        }
      }
      else if (['master_result_addr','boiler_feedback_addr'].includes(key)) signal(f,['numeric','event']);
      else if (/^(air|floor)_addr_/.test(key)) signal(f,['temperature']);
    }
  }
}
