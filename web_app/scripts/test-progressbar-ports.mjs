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

const schema={...page('progressbar'),url:'/progressbar'};
const ports=[
  {key:'ltemperature',name:'Temperature',direction:'in',kind:'temperature'},
  {key:'lvalue',name:'Value',direction:'in',kind:'numeric'},
  {key:'lrelay',name:'Relay',direction:'out',kind:'command'}
];
const columns={mode:['lvalue','m/legacy/value'],mode_mode:[1,2],mode_min:[0,1],
  mode_max:[100,200],mode_cmin:['ff',''],mode_cmax:['ffff','abcdef'],mode_cval:['','123456']};
const data={id:'progressbar',...columns,mqtt_status:'m/legacy/mode',br:120,led_cnt:20,
  addr_out:'m/legacy/out/',addr_br:'m/legacy/brightness/',ports};
assert.ok(prepareSignals(schema,data));
const form=api.render_form('progressbar',schema,data,schema.url);
const mode=form.elements.namedItem('mqtt_status');
assert.equal(mode.value,data.mqtt_status);
assert.ok(mode.querySelector('option[value=lvalue]'));
assert.equal(mode.querySelector('option[value=lrelay]'),null);
const inputs=[...form.querySelectorAll('select[data-port="mode"]')];
assert.ok(inputs[0].querySelector('option[value=ltemperature]'));
assert.equal(inputs[0].querySelector('option[value=lrelay]'),null);
assert.equal(inputs[1].value,columns.mode[1]);
const body=()=>new URLSearchParams(api.serialize_form(form));
for(const [key,values] of Object.entries(columns))
  assert.deepEqual(body().getAll(key+'[]'),values.map(String),key);
for (const key of ['addr_out','addr_br','led_d']) assert.equal(body().has(key),false);
assert.equal(body().has('clear_progress_modes'),false);
const table=form.querySelector('table#mode');
table.tBodies[0].rows[0].classList.add('anim_hide');
for(const [key,values] of Object.entries(columns))
  assert.deepEqual(body().getAll(key+'[]'),values.slice(1).map(String),key);
for(const row of table.tBodies[0].rows) row.classList.add('anim_hide');
assert.equal(body().get('clear_progress_modes'),'1');
for(const key of Object.keys(columns)) assert.equal(body().has(key+'[]'),false);
const empty=api.render_form('progressbar',schema,{...data,...Object.fromEntries(Object.keys(columns).map(key=>[key,[]]))},schema.url);
assert.equal(new URLSearchParams(api.serialize_form(empty)).get('clear_progress_modes'),'1');
console.log('Progressbar ports: PASS');
