// Проверяем адресные виджеты в рабочих шаблонах после prepareSignals.
import assert from 'node:assert/strict';
import { readdirSync, readFileSync } from 'node:fs';
import { prepareSignals } from '../src/form-ports.mjs';

const directory = new URL('../../data/pages_base/', import.meta.url);
const read = name => JSON.parse(readFileSync(new URL(name + '.json', directory),'utf8'));
const fields = page => [...(page.data || []), ...Object.values(page.types || {}).flat()];
const legacy = page => fields(page).filter(f => /^addr_(in|out|all)$/.test(f.type)).map(f => f.name);

// These devices still require firmware migration of their address prefixes.
const exceptions = {
  ds2438:['mqtt_t','mqtt_v'],
  ws_indicator:['color_addr','addr_br']
};
// Fixed publication aliases are removed from the Clock form by render_form.
const clockOutputs = ['time_addr','time_short_addr','date_addr','datetime_addr','timestamp_addr','temp_addr'];
assert.ok(!fields(read('ws_didgi')).some(f => f.name === 'addr_color_mode'));

for (const file of readdirSync(directory).filter(name => name.endsWith('.json'))) {
  const name = file.slice(0,-5);
  const page = read(name);
  if (page.type !== 'form') continue;
  page.url = '/' + (name === 'time' ? 'clock' : name === 'rewriter' ? 'rewriter-0' : name);
  const values = name === 'rewriter' ? {id:'rewriter-0',mode:[]} : {};
  if (page.ports || name === 'time' || name === 'rewriter') prepareSignals(page, values);
  assert.deepEqual(legacy(page), name === 'time' ? clockOutputs : (exceptions[name] || []), name);
}

const types = ['empty','empty','min_max','empty','fade','formula','case','morze','interrupts',
  'diferent','ntc','tds','average','trim_mean','event','logic'];
for (const [index,name] of types.entries()) {
  const schema = read('rw/' + name);
  const type = index + 1;
  const page = {...schema,url:'/rewriter-0-' + type,data:[...read('rw/data'), ...(schema.data || [])]};
  prepareSignals(page,{id:0,type},{if_input:[{type:'addr_in',name:'v1'},
    {type:'select',name:'mode'},{type:'input',name:'v2'}]});
  assert.deepEqual(legacy(page),[],page.url);
}

console.log('Address form contract: PASS');
