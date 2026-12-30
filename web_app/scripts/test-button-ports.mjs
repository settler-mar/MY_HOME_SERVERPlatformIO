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

const ports = [
  {key:'lbutton.0',name:'Button zero',direction:'in',kind:'event'},
  {key:'lbutton.1',name:'Button one',direction:'in',kind:'event'},
  {key:'lprobe',name:'Probe',direction:'in',kind:'numeric'},
  {key:'lrelay',name:'Relay',direction:'out',kind:'command'}
];
for (const [module,url] of [['buttons','/button0'],['buttons_long','/btn-lg0']]) {
  const schema={...page(module),url};
  const values={id:url.slice(1),addr_out:'m/legacy/prefix',method_send:0,method_long:0,
    start_send:1,long_after:10,long_period:0,max_pause:5,input:['m/old/button','lbutton.0','lbutton.1'],
    input_off_st:['0','','OFF'],ports};
  assert.ok(prepareSignals(schema,values));
  const form=api.render_form(module,schema,values,url);
  const selectors=[...form.querySelectorAll('select[data-port="input"]')];
  assert.equal(selectors.length,3);
  assert.equal(selectors[0].value,values.input[0]);
  assert.ok(selectors[0].querySelector('option[value="lbutton.0"]'));
  assert.equal(selectors[0].querySelector('option[value=lrelay]'),null);
  const body=()=>new URLSearchParams(api.serialize_form(form));
  assert.deepEqual(body().getAll('input[]'),values.input);
  assert.deepEqual(body().getAll('input_off_st[]'),values.input_off_st);
  assert.equal(body().get('long_period'),'0');
  assert.equal(body().has('addr_out'),false);
  selectors[1].value='';
  assert.deepEqual(body().getAll('input[]'),['m/old/button','','lbutton.1']);
  assert.deepEqual(body().getAll('input_off_st[]'),values.input_off_st);
  const rows=[...form.querySelectorAll('table#input tbody tr')];
  rows[1].classList.add('anim_hide');
  assert.deepEqual(body().getAll('input[]'),['m/old/button','lbutton.1']);
  assert.deepEqual(body().getAll('input_off_st[]'),['0','OFF']);
  for(const row of rows) row.classList.add('anim_hide');
  assert.deepEqual(body().getAll('input[]'),['']);
  assert.deepEqual(body().getAll('input_off_st[]'),['']);
  const empty=api.render_form(module,schema,{...values,input:[],input_off_st:[]},url);
  const clear=new URLSearchParams(api.serialize_form(empty));
  assert.deepEqual(clear.getAll('input[]'),['']);
  assert.deepEqual(clear.getAll('input_off_st[]'),['']);
}
console.log('Button ports: PASS');
