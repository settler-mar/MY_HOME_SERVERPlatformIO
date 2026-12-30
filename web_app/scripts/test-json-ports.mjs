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

const schema={...page('json'),url:'/json0'};
const ports=[
  {key:'lprobe',name:'Probe',direction:'in',kind:'numeric'},
  {key:'ltext',name:'Text',direction:'in',kind:'text'},
  {key:'lrelay',name:'Relay',direction:'out',kind:'command'}
];
const data={id:'json0',addr_in:'m/legacy/json',vars:['a','b'],vars_type:[2,1],
  vars_addr:['lprobe','m/legacy/data'],vars_val:[0,'hello'],ports};
assert.ok(prepareSignals(schema,data));
const form=api.render_form('json',schema,data,schema.url);
const jsonRoute=form.elements.namedItem('addr_in');
assert.equal(jsonRoute.value,data.addr_in);
assert.ok(jsonRoute.querySelector('option[value=lprobe]'));
assert.ok(jsonRoute.querySelector('option[value=lrelay]'));
const sources=[...form.querySelectorAll('select[data-port="vars_addr"]')];
assert.ok(sources[0].querySelector('option[value=lprobe]'));
assert.ok(sources[0].querySelector('option[value=ltext]'));
assert.equal(sources[0].querySelector('option[value=lrelay]'),null);
assert.equal(sources[1].value,data.vars_addr[1]);
const body=()=>new URLSearchParams(api.serialize_form(form));
assert.deepEqual(body().getAll('vars[]'),data.vars);
assert.deepEqual(body().getAll('vars_type[]'),['2','1']);
assert.deepEqual(body().getAll('vars_addr[]'),data.vars_addr);
assert.equal(body().has('clear_vars'),false);
const table=form.querySelector('table#vars');
table.tBodies[0].rows[0].classList.add('anim_hide');
assert.deepEqual(body().getAll('vars[]'),['b']);
for(const row of table.tBodies[0].rows) row.classList.add('anim_hide');
assert.equal(body().get('clear_vars'),'1');
assert.equal(body().has('vars[]'),false);
assert.equal(body().has('vars_type[]'),false);
assert.equal(body().has('vars_addr[]'),false);
const empty=api.render_form('json',schema,{...data,vars:[],vars_type:[],vars_addr:[],vars_val:[]},schema.url);
assert.equal(new URLSearchParams(api.serialize_form(empty)).get('clear_vars'),'1');
console.log('JSON ports: PASS');
