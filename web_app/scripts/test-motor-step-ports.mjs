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

const schema={...page('motor_step'),url:'/motor-step-0'};
const ports=[
  {key:'lvalue',name:'Value',direction:'in',kind:'numeric'},
  {key:'levent',name:'Event',direction:'in',kind:'event'},
  {key:'lrelay',name:'Relay',direction:'out',kind:'command'}
];
const data={addr_pos:'m/legacy/pos',addr_status:'m/legacy/status',addr_gcode:'m/legacy/gcode',
  addr_setpos:'m/legacy/setpos',addr_move_to:'lvalue',addr_param:'m/legacy/params',
  addr_move:'levent',addr_stop:'m/legacy/stop',addr_brake:'m/legacy/brake',
  max_speed:1000,speed:300,axel:100,step_per_unit:450,reverse:0,mode:1,mode_en:1,ports};
assert.ok(prepareSignals(schema,data));
const form=api.render_form('motor_step',schema,data,schema.url);
for(const key of ['addr_setpos','addr_move_to']) {
  const control=form.elements.namedItem(key);
  assert.equal(control.value,data[key]);
  assert.ok(control.querySelector('option[value=lvalue]'));
  assert.ok(control.querySelector('option[value=lrelay]'));
}
for(const key of ['addr_move','addr_stop','addr_brake']) {
  const control=form.elements.namedItem(key);
  assert.equal(control.value,data[key]);
  assert.ok(control.querySelector('option[value=levent]'));
  assert.equal(control.querySelector('option[value=lrelay]'),null);
}
const body=new URLSearchParams(api.serialize_form(form));
for(const key of ['addr_pos','addr_status','addr_gcode','en_mode']) assert.equal(body.has(key),false);
for(const key of ['addr_setpos','addr_move_to','addr_param','addr_move','addr_stop','addr_brake','max_speed','speed','axel','step_per_unit','reverse','mode','mode_en'])
  assert.equal(body.get(key),String(data[key]),key);
assert.ok(form.elements.namedItem('addr_param').tagName==='INPUT');
console.log('Motor Step ports: PASS');
