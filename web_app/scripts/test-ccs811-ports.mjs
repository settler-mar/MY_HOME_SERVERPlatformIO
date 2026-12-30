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

const schema={...page('ccs811'),url:'/ccs811-5a'};
const ports=[
  {key:'ltemperature',name:'Temperature',direction:'in',kind:'temperature'},
  {key:'lhumidity',name:'Humidity',direction:'in',kind:'numeric'},
  {key:'ltext',name:'Numeric text',direction:'in',kind:'text'},
  {key:'lrelay',name:'Relay',direction:'out',kind:'command'}
];
const data={id:'ccs811-5a',addr_temp:'m/legacy/temp',addr_hum:'lhumidity',
  mqtt_eco2:'m/legacy/eco2',mqtt_tvoc:'m/legacy/tvoc',interval:3,local_name_eco2:'ccs811-5a.eco2',
  local_name_tvoc:'ccs811-5a.tvoc',val_eco2:0,val_tvoc:0,ports};
assert.ok(prepareSignals(schema,data));
const form=api.render_form('ccs811',schema,data,schema.url);
const temp=form.elements.namedItem('addr_temp');
const hum=form.elements.namedItem('addr_hum');
assert.equal(temp.value,data.addr_temp);
assert.equal(hum.value,data.addr_hum);
assert.ok(temp.querySelector('option[value=ltemperature]'));
assert.ok(hum.querySelector('option[value=lhumidity]'));
assert.equal(temp.querySelector('option[value=lrelay]'),null);
assert.equal(hum.querySelector('option[value=lrelay]'),null);
assert.equal(hum.querySelector('option[value=ltemperature]'),null);
const body=()=>new URLSearchParams(api.serialize_form(form));
assert.equal(body().get('addr_temp'),data.addr_temp);
assert.equal(body().get('addr_hum'),data.addr_hum);
assert.equal(body().get('interval'),'3');
for(const key of ['mqtt_eco2','mqtt_tvoc','local_name_eco2','local_name_tvoc'])
  assert.equal(body().has(key),false);
temp.value='';
assert.equal(body().get('addr_temp'),'');
assert.equal(body().get('addr_hum'),data.addr_hum);
console.log('CCS811 ports: PASS');
