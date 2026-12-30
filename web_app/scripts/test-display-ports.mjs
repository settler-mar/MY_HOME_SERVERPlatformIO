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
  {key:'lprobe',name:'Probe',direction:'in',kind:'numeric'},
  {key:'lbutton',name:'Button',direction:'in',kind:'event'},
  {key:'lrelay',name:'Relay',direction:'out',kind:'command'},
  {key:'ltext',name:'Text',direction:'in',kind:'text'}
];
const screen = {...page('screen'),url:'/screen'};
const screenValues = {id:'screen',screens:['Main','Standby'],lastScreen:0,
  standby_screen:1,standby_time:0,btn:['m/legacy/button','lbutton','',''],ports};
assert.ok(prepareSignals(screen,screenValues));
const screenForm = api.render_form('screen',screen,screenValues,screen.url);
const buttons = [...screenForm.querySelectorAll('select[data-port]')];
assert.ok(buttons.length >= 2);
assert.equal(buttons[0].value,'m/legacy/button');
assert.equal(buttons[1].value,'lbutton');
assert.ok(buttons[0].querySelector('option[value=lbutton]'));
assert.equal(buttons[0].querySelector('option[value=lrelay]'),null);
const original = new URLSearchParams(api.serialize_form(screenForm));
assert.deepEqual(original.getAll('btn[]'),['m/legacy/button','lbutton']);
assert.equal(original.get('standby_time'),'0');
// Explicitly unassigning the final button must not become a partial POST.
for (const button of buttons) button.value = '';
const cleared = new URLSearchParams(api.serialize_form(screenForm));
assert.deepEqual(cleared.getAll('btn[]'),['']);
assert.equal(cleared.get('standby_time'),'0');
// A full table can have no visible rows during the remove animation.
for (const row of screenForm.querySelectorAll('table#btn tbody tr')) row.classList.add('anim_hide');
assert.deepEqual(new URLSearchParams(api.serialize_form(screenForm)).getAll('btn[]'),['']);

for (const [module,values] of [
  ['tm1637',{local_name:'ltm1637',br:0,val:0}],
  ['mcp4017',{min:0,max:127,val:0}]
]) {
  const schema = {...page(module),url:'/'+module};
  const data = {id:module,addr:'m/legacy/source',ports,...values};
  assert.ok(prepareSignals(schema,data));
  const form=api.render_form(module,schema,data,schema.url);
  const input=form.elements.namedItem('addr');
  assert.equal(input.value,data.addr);
  assert.ok(input.querySelector('option[value=lprobe]'));
  assert.equal(input.querySelector('option[value=lrelay]'),null);
  const body=new URLSearchParams(api.serialize_form(form));
  assert.equal(body.get('addr'),data.addr);
  if(module==='tm1637') {
    assert.equal(body.get('br'),'0');
    assert.equal(body.has('local_name'),false);
  } else {
    assert.equal(body.get('min'),'0');
    assert.equal(body.get('max'),'127');
  }
  input.value='';
  assert.equal(new URLSearchParams(api.serialize_form(form)).get('addr'),'');
}
console.log('Display ports: PASS');
