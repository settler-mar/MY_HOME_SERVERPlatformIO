// Проверка рабочих шаблонов. Устройства и сеть не используются.
import assert from 'node:assert/strict';
import { readFileSync } from 'node:fs';
import { createRequire } from 'node:module';
import { prepareSignals } from '../src/form-ports.mjs';
const { JSDOM } = createRequire(import.meta.url)('jsdom');
const { window } = new JSDOM('<main></main>', {url:'http://localhost/',runScripts:'outside-only'});
window.process = {env:{NODE_ENV:'production'}};
window.spa_page = {base_types:{}};
const read = path => readFileSync(new URL(path,import.meta.url),'utf8');
const page = name => JSON.parse(read('../../data/pages_base/'+name+'.json'));
const source = ['utils.js','randers/form.js','randers/fpm.js','randers/actions.js',
  'randers/port-fields.js','randers/custom_elements/color_check.js'].map(file =>
  read('../src/'+file).replace(/^import .*$/gm,'').replace(/^export /gm,'')).join('\n');
window.posts = [];
const api = window.eval(source + `
  function require(){return {signalSelect,layoutFpm,groupActions}}
  function getPost(url,body){window.posts.push([url,new URLSearchParams(body)])}
  ;({render_form,render_command_form,serialize_form})
`);

const schema={...page('pid'),url:'/PID-0'};
const ports=[
  {key:'ltemperature',name:'Temperature',direction:'in',kind:'temperature'},
  {key:'lfeedback',name:'Feedback',direction:'in',kind:'numeric'},
  {key:'lrelay',name:'Relay',direction:'out',kind:'command'}
];
const data={id:'PID-0',pid_temp_in_mqtt:['ltemperature','m/legacy/probe'],
  pid_temp_in_v:'m/legacy/average',pid_z_mqtt:'m/legacy/setpoint',pid_z:20,
  pid_out_mqtt:'lfeedback',pid_out_mqtt_z:'m/legacy/medium',
  pid_out_relay_mqtt:'lrelay',pid_out_d:1,pid_out_max:80,pid_p:2,pid_i:5,pid_d:1,pid_t:30,ports};
assert.ok(prepareSignals(schema,data));
const form=api.render_form('pid',schema,data,schema.url);
const setpoint=form.elements.namedItem('pid_z_mqtt');
assert.equal(setpoint.value,data.pid_z_mqtt);
assert.ok(setpoint.querySelector('option[value=ltemperature]'));
assert.ok(setpoint.querySelector('option[value=lrelay]'));
const feedback=form.elements.namedItem('pid_out_mqtt');
assert.ok(feedback.querySelector('option[value=ltemperature]'));
assert.equal(feedback.querySelector('option[value=lrelay]'),null);
const relay=form.elements.namedItem('pid_out_relay_mqtt');
assert.ok(relay.querySelector('option[value=lrelay]'));
assert.equal(relay.querySelector('option[value=lfeedback]'),null);
const probes=[...form.querySelectorAll('select[data-port="pid_temp_in_mqtt"]')];
assert.ok(probes[0].querySelector('option[value=ltemperature]'));
assert.equal(probes[0].querySelector('option[value=lrelay]'),null);
assert.equal(probes[1].value,data.pid_temp_in_mqtt[1]);
const body=()=>new URLSearchParams(api.serialize_form(form));
assert.deepEqual(body().getAll('pid_temp_in_mqtt[]'),data.pid_temp_in_mqtt);
for (const key of ['pid_temp_in_v','pid_out_mqtt_z']) assert.equal(body().has(key),false);
assert.equal(body().has('clear_pid_inputs'),false);
const table=form.querySelector('table#pid_temp_in_mqtt');
table.tBodies[0].rows[0].classList.add('anim_hide');
assert.deepEqual(body().getAll('pid_temp_in_mqtt[]'),['m/legacy/probe']);
for(const row of table.tBodies[0].rows) row.classList.add('anim_hide');
assert.equal(body().get('clear_pid_inputs'),'1');
assert.equal(body().has('pid_temp_in_mqtt[]'),false);
const empty=api.render_form('pid',schema,{...data,pid_temp_in_mqtt:[]},schema.url);
assert.equal(new URLSearchParams(api.serialize_form(empty)).get('clear_pid_inputs'),'1');
console.log('PID ports: PASS');
