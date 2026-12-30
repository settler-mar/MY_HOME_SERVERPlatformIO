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
// The ESP generators keep the schema and set the real URL and row limit.
const schedulerPage = page('crone');
schedulerPage.url = '/crone';
schedulerPage.data.find(f => f.name === 'mode').maxLine = 30;
const schedule = {id:'crone', time_addr:'lclock.timestamp',
  mode:['1,3,8 * * * * *'], mode_addr_to:['m/legacy/command'], mode_val:['0'],
  ports:[{key:'lclock.timestamp',name:'Clock',direction:'in',kind:'text'},
    {key:'lgpio.0',name:'GPIO',direction:'out',kind:'command'},
    {key:'loutput.level',name:'Level',direction:'out',kind:'analog'},
    {key:'lprobe.1',name:'Probe',direction:'in',kind:'numeric'}]};
assert.ok(prepareSignals(schedulerPage,schedule));
const cronForm = api.render_form('crone',schedulerPage,schedule,'/crone');
const cronTime = cronForm.elements.namedItem('time_addr');
assert.equal(cronTime.value,schedule.time_addr);
assert.ok(!cronTime.querySelector('option[value="lgpio.0"]'));
const cronTarget = cronForm.querySelector('[data-port="mode_addr_to"]');
assert.equal(cronTarget.value,schedule.mode_addr_to[0]);
assert.ok(cronTarget.querySelector('option[value="lgpio.0"]'));
assert.ok(cronTarget.querySelector('option[value="loutput.level"]'));
assert.equal(cronTime.options[0].textContent,'Not selected');
assert.equal(cronTarget.options[0].textContent,'Not selected');
assert.ok(!cronTarget.querySelector('option[value="lprobe.1"]'));
const cronBody = new URLSearchParams(api.serialize_form(cronForm));
assert.deepEqual(cronBody.getAll('mode[]'),schedule.mode);
assert.deepEqual(cronBody.getAll('mode_addr_to[]'),schedule.mode_addr_to);
assert.deepEqual(cronBody.getAll('mode_val[]'),['0']);

const modesPage = page('modes');
modesPage.url = '/modes-0';
modesPage.data.find(f => f.name === 'mode').maxLine = 30;
const modesState = {id:'mode',mode_next:8,mode_slot:[7],mode_mode:[1],
  mode:['m/legacy/route'],mode_min:[0],mode_max:[10],mode_delta:[1],
  mqtt_status:'lprobe.1',mqtt_out:'lgpio.0',ports:schedule.ports};
assert.ok(prepareSignals(modesPage,modesState));
const modesForm = api.render_form('modes',modesPage,modesState,'/modes-0');
const modeTarget = modesForm.querySelector('[data-port="mode"]');
assert.ok(modeTarget.querySelector('option[value="lgpio.0"]'));
assert.equal(modeTarget.value,modesState.mode[0]);
const modeStatus = modesForm.elements.namedItem('mqtt_status');
assert.ok(modeStatus.querySelector('option[value="lprobe.1"]'));
assert.ok(modeStatus.querySelector('option[value="lgpio.0"]'));
const modeOutput = modesForm.elements.namedItem('mqtt_out');
assert.ok(modeOutput.querySelector('option[value="lgpio.0"]'));
assert.equal(modeOutput.querySelector('option[value="lprobe.1"]'),null);
assert.equal(modesForm.querySelector('.group-addr'),null);
const modesBody = new URLSearchParams(api.serialize_form(modesForm));
assert.deepEqual(modesBody.getAll('mode[]'),modesState.mode);
assert.deepEqual(modesBody.getAll('mode_slot[]'),['7']);
assert.deepEqual(modesBody.getAll('mode_min[]'),['0']);
assert.equal(modesBody.get('mode_next'),'8');
assert.equal(modesBody.get('mqtt_status'),modesState.mqtt_status);
assert.equal(modesBody.get('mqtt_out'),modesState.mqtt_out);
