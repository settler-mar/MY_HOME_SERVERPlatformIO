// Проверяем шаблоны и формы без подключения к сети.
import { readFileSync } from 'node:fs';
import { createRequire } from 'node:module';
import assert from 'node:assert/strict';
import { heatingSettings as request, resetHeating, heatingSignals } from '../src/dev/heating-settings.mjs';

const file = new URL('../src/dev/heating-settings.mjs',import.meta.url);
const load = createRequire(file);
const { JSDOM } = load('jsdom');
const {window} = new JSDOM('<main></main>', {url:'http://localhost/',runScripts:'outside-only'});
window.structuredClone = structuredClone;
window.process = {env:{NODE_ENV:'development'}};
window.spa_page = {base_types:{}};
Object.defineProperty(globalThis,'sessionStorage',{value:window.sessionStorage,configurable:true});
const read = path => readFileSync(new URL(path,file),'utf8').replace(/^import .*$/gm,'').replace(/^export /gm,'');
const api = window.eval(['../utils.js','../randers/form.js','../randers/port-fields.js','../randers/actions.js'].map(read).join('\n') + `
  function require() {return {signalSelect,configurePorts,groupActions}}
  ;({render_form,serialize_form})
`);

const floor = '/floor_heating', boiler = '/boiler_ctrl', ot = '/opentherm';
const template = JSON.parse(readFileSync(new URL('../../data/pages_base/floor_heating.json',import.meta.url),'utf8'));
assert.ok(!JSON.stringify(template).includes('ha_mqtt_prefix'));
assert.equal(request('/gpio'),null);
for (const id of ['floor_heating','floor_heating_zone','boiler_ctrl','opentherm']) {
  const page = request('/pages/'+id+'.json');
  const query = id.endsWith('_zone') ? '?id=1' : '';
  assert.doesNotMatch(JSON.stringify(page),/[а-яё]|ha_mqtt_prefix/i);
  const values = request(page.url,'',query);
  values.ports = heatingSignals();
  for (const block of page.data) {
    if (block.type !== 'form') continue;
    const form = api.render_form(id,{...block,types:page.types},values,page.url+query);
    assert.doesNotMatch(form.textContent,/undefined|multiinput: no types/);
    const submit = block.data.find(f => f.type === 'submit');
    const body = api.serialize_form(form,{...submit?.vars});
    assert.doesNotMatch(body,/(?:^|&)(?:pump_addr|valve_addr|out_\w+_addr|state_\w+_addr|feedback_\w+_addr)=/);
    if (submit && !submit.vars?.add_zone || !body.includes('supply_set') && block.submit !== false) {
      const result = request(page.url,body,query);
      assert.ok(!result.err,id+' '+body+' '+result.err);
    }
  }
}
assert.equal(request(boiler).source.length,1);
assert.equal(request(boiler).source_supply_addr[0],'lfloor_heating.boiler_temperature');
assert.ok(request(boiler,'save_settings=1&out_enable_addr=other').err);
assert.ok(request(floor,'save_zone=1&setpoint_c=46','?id=0').err);
assert.ok(request(floor,'save_zone=1&setpoint_c=45','?id=0').refresh);
assert.equal(request(floor,'','?id=0').setpoint_c,45);
assert.equal(request(floor,'','?id=1').setpoint_c,22);
assert.ok(request(floor,'save_zone=1&air_addr_2=lbme280.temp','?id=0').err);
assert.ok(request(floor,'save_zone=1&zone_index=1&zone_name=Test').refresh);
assert.equal(request(floor).zones[1].name,'Test');
assert.ok(request(floor,'delete_zone=1&zone_index=0&name=Kitchen').refresh);
assert.equal(request(floor).zone_count,1);
assert.equal(request(floor,'add_zone=1').zone_count,2);
assert.notEqual(request(floor,'','?id=0').valve_addr,request(floor,'','?id=1').valve_addr);
assert.ok(request(floor,'cmd=open&zone=1&dur=20').refresh);
assert.equal(request(floor).zones[1].valve_state,'open');
assert.equal(request(ot,'dhw_enable=0&dhw_set=&max_modulation=0').max_modulation,0);
assert.ok(request(ot,'dhw_set=61').err);
assert.equal(request(ot).dhw_set,'');
assert.equal(request(ot,'heating_action=on&supply_set=40').heating_state,'Active');
assert.equal(request(ot,'heating_action=off').heating_state,'Idle');
assert.equal(request(ot,'scan_action=start').scan_progress,'Complete');
assert.equal(request(boiler,'save_settings=1&summer_mode=1').mode,'Idle');
assert.equal(request(floor).summer_mode,1);
resetHeating();
assert.equal(request(floor).zones[0].name,'Kitchen');
console.log('Проверены четыре шаблона, сохранение, зоны, источники и имитация команд.');
