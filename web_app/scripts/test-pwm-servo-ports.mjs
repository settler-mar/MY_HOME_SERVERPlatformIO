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

const ports=[
  {key:'lvalue',name:'Value',direction:'in',kind:'numeric'},
  {key:'ltext',name:'Text',direction:'in',kind:'text'},
  {key:'lrelay',name:'Relay',direction:'out',kind:'command'}
];
const pca={...page('pca9685'),url:'/pca9685-40'};
const pcaData={id:'pca9685-40',addr_analog:'lpca9685-40.analog',addr_d:'lpca9685-40.d',
  mqtt_analog:'/legacy/analog',mqtt_d:'m/legacy/digital',type_type:Array(16).fill(0),mode:32769,ports};
prepareSignals(pca,pcaData);
const pwm=api.render_form('pca9685',pca,pcaData,pca.url);
const body=()=>new URLSearchParams(api.serialize_form(pwm));
assert.equal(body().get('mqtt_analog'),pcaData.mqtt_analog);
assert.equal(body().get('mqtt_d'),pcaData.mqtt_d);
assert.deepEqual(body().getAll('type_type[]'),Array(16).fill('0'));
assert.equal(body().get('mode'),'32769');
const bits=[...pwm.querySelectorAll('.bits_checkbox input[type=checkbox]')];
assert.equal(bits.length,16);
assert.equal(bits[0].checked,true); assert.equal(bits[15].checked,true);
for (const i of [0,15]) {bits[i].checked=false;bits[i].dispatchEvent(new window.Event('change'));}
assert.equal(body().get('mode'),'0');
const types=[...pwm.querySelectorAll('select[name=type_type]')];
assert.equal(types.length,16);
types[15].value='7';
assert.deepEqual(body().getAll('type_type[]'),[...Array(15).fill('0'),'7']);
for (const key of ['addr_analog','addr_d']) assert.equal(body().has(key),false);
const servo={...page('servo'),url:'/servo-0'};
const servoData={id:'servo-0',addr_analog:'lservo-0.analog',addr_d:'lservo-0.d',mqtt_analog:'/legacy/analog',mqtt_d:'lvalue',mode:1,invert:0,min_val:0,max_val:180,ports};
assert.ok(prepareSignals(servo,servoData));
const form=api.render_form('servo',servo,servoData,servo.url);
for (const key of ['mqtt_analog','mqtt_d']) {
  const control=form.elements.namedItem(key);
  assert.equal(control.value,servoData[key]);
  assert.ok(control.querySelector('option[value=lvalue]'));
  assert.equal(control.querySelector('option[value=lrelay]'),null);
}
const saved=new URLSearchParams(api.serialize_form(form));
assert.equal(saved.get('mqtt_analog'),servoData.mqtt_analog);
assert.equal(saved.get('mqtt_d'),servoData.mqtt_d);
assert.equal(saved.get('mode'),'1');assert.equal(saved.get('invert'),'0');
assert.equal(saved.get('min_val'),'0');assert.equal(saved.get('max_val'),'180');
for(const key of ['addr_analog','addr_d']) assert.equal(saved.has(key),false);
console.log('PWM/Servo ports: PASS');
