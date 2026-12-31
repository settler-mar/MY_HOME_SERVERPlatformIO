// Common MY_HOME JSON renderer and isolated Modbus dev model. No network or UART.
import assert from 'node:assert/strict';
import {createRequire} from 'node:module';
import {readFileSync} from 'node:fs';
import {deviceSettings, resetSettings} from '../src/dev/device-settings.mjs';
const {JSDOM} = createRequire(import.meta.url)('jsdom');
const {window} = new JSDOM('<main></main>', {url:'http://localhost/',runScripts:'outside-only'});
globalThis.sessionStorage = window.sessionStorage;
window.process = {env:{NODE_ENV:'development'}};
window.spa_page = {base_types:{}, onhashchange() {}};
let alertMessage;
window.showAlert = message => {alertMessage=message;};
const source = ['utils.js','randers/form.js','randers/port-fields.js','randers/actions.js','randers/table.js','randers/index.js','randers/sub_menu.js'].map(file =>
  readFileSync(new URL('../src/'+file, import.meta.url), 'utf8').replace(/^import .*$/gm,'').replace(/^export /gm,'').replace(/\blinkAlert\b/g, file === 'randers/table.js' ? 'tableAlert' : 'linkAlert')).join('\n');
let response;
window.submitModel = (url,body,done) => {
  const target = new URL(url,window.location.origin);
  response = deviceSettings(target.pathname,body,target.search);
  done(JSON.stringify(response));
};
const api = window.eval(source + `
  function require(){return {configurePorts,groupActions}}
  function getPost(url,body,done){window.submitModel(url,body,done)}
  function burnerStats() {return null}
  function render_grid() {throw Error('Unexpected grid')}
  ;({render_blk, serialize_form, render_sub})
`);
const root = 'my_485_custom';
const path = name => '/'+root+(name?'_'+name:'');
const values = (name='',search='') => deviceSettings(path(name),undefined,search);
function render(name='',search='') {
  const url=path(name), page=deviceSettings('/pages'+url+'.json'), data=values(name,search);
  assert.equal(page.type,'group');
  assert.ok(!data.err,data.err);
  let nodes;
  try { nodes=api.render_blk(root,page,data,url+search); } catch(error) { console.error('Rendering', name, error.message, error.stack); throw error; }
  const main=window.document.querySelector('main');
  main.replaceChildren();
  const content=window.document.createElement('div');content.className='content';content.append(...nodes);main.append(content);
  assert.ok(page['sub-menu']);
  api.render_sub(main,deviceSettings(page['sub-menu']));
  assert.equal(main.querySelectorAll('ul.sub-menu li').length,4);
  return main;
}
function submit(main, command, fields={}) {
  const button=[...main.querySelectorAll('input[type=button],input[type=submit]')].find(b=>b.value===command);
  assert.ok(button,command);
  for(const [name,value] of Object.entries(fields)) {
    const field=button.form.elements.namedItem(name);
    assert.ok(field,name);
    field.value=String(value);
  }
  response=undefined; button.click(); assert.ok(response,command); return response;
}
const good = result => assert.ok(!result.err,result.err);
const nav = JSON.parse(readFileSync(new URL('../public/nav.json',import.meta.url),'utf8'));
assert.ok(nav.find(item=>item.url==='/#my_485').items.some(item=>item.url==='/#'+root));
assert.equal(deviceSettings('/my_485').custom_href,'#'+root);
assert.equal(render().querySelectorAll('table#devices tbody tr').length,3);
console.log('PASS common navigation and registry');
let main = render('scan');
good(submit(main,'Scan devices',{first:1,last:10}));
assert.match(values('scan').summary,/responses|exceptions/);
main=render('scan');
assert.ok(main.querySelectorAll('table#found tbody tr').length>=2);
const found=()=>[...main.querySelectorAll('table#found tbody tr')].find(row=>row.cells[0].textContent==='2');
assert.equal(found().querySelector('button.add').disabled,true,'already configured device');
const duplicate=[...main.querySelectorAll('[name=scan_device]')][0];
duplicate.value='2';
duplicate.closest('tr').querySelector('[name=scan_device_name]').value='Duplicate';
assert.ok(submit(main,'Save devices').err,'backend rejects already configured device');
main=render('device','?id=2');good(submit(main,'Delete device'));
assert.equal(values().devices.length,2);
main=render('scan');found().querySelector('button.add').click();
assert.equal(values().devices.length,2,'Add only prepares draft');
found().querySelector('button.add').click();
assert.equal([...main.querySelectorAll('[name=scan_device]')].filter(field=>field.value==='2').length,1,'duplicate draft blocked');
assert.equal(alertMessage,'Already selected.');
const scanButton=[...main.querySelectorAll('input[type=button]')].find(b=>b.value==='Scan registers');
response=undefined;scanButton.click();
assert.equal(response,undefined,'rescan blocked with pending draft');
assert.match(alertMessage,/Save or remove/);
main.querySelector('table#found button.refresh').click();
assert.ok([...main.querySelectorAll('[name=scan_device]')].some(field=>field.value==='2'),'refresh preserves draft');
good(submit(main,'Save devices'));
assert.equal(values().devices.length,3);
assert.equal(values('device','?id=2').templateId,'demo-relay');
main=render('scan');
good(submit(main,'Scan registers',{address:1,fc:3,regFirst:'0x0',regLast:'0x4'}));
main=render('scan');
assert.match(main.querySelector('table#registers').textContent,/2304/);
console.log('PASS device and register scan via normal forms');
main=render('templates');
good(submit(main,'Create template',{newId:'test-map',newName:'Test model'}));
main=render('scan');
const registerRow=[...main.querySelectorAll('#registers tbody tr')].find(row=>row.cells[0].textContent==='0');
registerRow.querySelector('button.add').click();
const candidate=[...main.querySelectorAll('[name=scan_parameter]')].find(field=>field.value==='0').closest('tr');
candidate.querySelector('[name=scan_parameter_id]').value='voltage';
candidate.querySelector('[name=scan_parameter_name]').value='Voltage';
const nextRegister=[...main.querySelectorAll('#registers tbody tr')].find(row=>row.cells[0].textContent==='1');
nextRegister.querySelector('button.add').click();
assert.ok([...main.querySelectorAll('[name=scan_parameter]')].some(field=>field.value==='1'));
assert.equal(values('template','?id=test-map').param.length,0,'Add does not write template');
main.querySelector('table#registers button.refresh').click();
assert.equal(candidate.querySelector('[name=scan_parameter_id]').value,'voltage');
// At the limit the existing renderer must not modify earlier rows.
const spare=[...main.querySelectorAll('#scan_parameter tbody tr')].filter(row=>!row.querySelector('[name=scan_parameter]').value);
for(const row of spare) row.querySelector('[name=scan_parameter_name]').value='Unsaved draft';
const beforeFull=[...main.querySelectorAll('#scan_parameter input')].map(field=>field.value);
const thirdRegister=[...main.querySelectorAll('#registers tbody tr')].find(row=>row.cells[0].textContent==='2');
thirdRegister.querySelector('button.add').click();
assert.equal(alertMessage,'Selection is full. Save or remove a row.');
assert.deepEqual([...main.querySelectorAll('#scan_parameter input')].map(field=>field.value),beforeFull);
for(const row of spare) row.querySelector('[name=scan_parameter_name]').value='';

good(submit(main,'Save parameters',{templateId:'test-map'}));
assert.deepEqual(values('template','?id=test-map').param_readReg,[0,1]);
main=render('template','?id=test-map');
const form=[...main.querySelectorAll('form')].find(f=>f.querySelector('table#param'));
assert.ok(form);
assert.equal(form.querySelector('[name=param]').value,'voltage');
assert.equal(form.querySelector('[name=param_readReg]').value,'0');
form.querySelector('[name=param_scale]').value='0.1';
good(submit(main,'Save template'));
assert.equal(values('template','?id=test-map').param_scale[0],0.1);
main=render('template','?id=test-map');
main.querySelector('[name=param_scale]').value='0';
assert.ok(submit(main,'Save template').err);
assert.equal(values('template','?id=test-map').param_scale[0],0.1);
console.log('PASS reusable multiinput, save and validation');
main=render('device','?id=new');
assert.ok(main.querySelector('details.form-section'));
good(submit(main,'Save device',{address:6,name:'Test device',templateId:'test-map',pollMs:1234,pauseMs:0,retries:0}));
assert.ok(values().devices.some(d=>d.address===6));
console.log('PASS device settings and collapsed sections');
main=render('device','?id=2');
assert.ok(submit(main,'Write parameter',{parameterId:'relay_1',value:1,confirmWrite:1}).err);
good(submit(main,'Save device',{writeEnabled:1}));
main=render('device','?id=2');
assert.ok(submit(main,'Write parameter',{parameterId:'relay_1',value:1,confirmWrite:0}).err);
good(submit(main,'Write parameter',{parameterId:'relay_1',value:1,confirmWrite:1}));
assert.equal(values('device','?id=2').readings.find(p=>p.id==='relay_1').value,'1');
main=render('device','?id=2');
good(submit(main,'Write parameter',{parameterId:'relay_1',value:0,confirmWrite:1}));
main=render('template','?id=demo-relay');
good(submit(main,'Save template'));
assert.equal(values('device','?id=2').writeEnabled,0);
console.log('PASS write grant, confirmation, readback, disarm on map change');
main=render('template','?id=test-map');
const json=main.querySelector('input[name=templateJson]').value;
const imported=JSON.parse(json);
assert.equal(imported.parameters[0].scale,0.1);
imported.id='test-copy'; imported.name='<img src=x onerror=alert(1)>';
main=render('templates');
good(submit(main,'Import template',{templateJson:JSON.stringify(imported)}));
main=render('templates');
assert.ok(main.textContent.includes('<img src=x onerror=alert(1)>'));
assert.equal(main.querySelectorAll('img').length,0);
assert.ok(submit(main,'Delete unused template',{sourceId:'demo-meter'}).err);
console.log('PASS JSON copy/import, XSS escaping and used-template protection');
const before=values('template','?id=test-map');
const revision=before.ports_revision;
const base=new URLSearchParams({ports_revision:String(revision),command:'save_template',name:'Renamed',baudrate:'9600',parity:'N',stopBits:'1'});
good(deviceSettings(path('template'),base.toString(),'?id=test-map'));
assert.deepEqual(values('template','?id=test-map').param,before.param);
const current=values('template','?id=test-map');
assert.ok(deviceSettings(path('template'),base.toString(),'?id=test-map').err,'stale revision');
base.set('ports_revision',String(current.ports_revision));
assert.ok(deviceSettings(path('template'),base.toString()+'&param=voltage','?id=test-map').err,'partial columns');
assert.ok(deviceSettings(path('template'),base.toString()+'&param=voltage&param%5B%5D=voltage','?id=test-map').err,'mixed column encodings');
assert.deepEqual(values('template','?id=test-map').param,before.param);
main=render('template','?id=test-copy');
good(submit(main,'Clear all parameters'));
assert.equal(values('template','?id=test-copy').param.length,0);
console.log('PASS partial save preserves parameters, stale revision and mixed columns rejected, explicit clear');
resetSettings();
assert.equal(values().devices.length,3);
console.log('PASS reset');
// Existing Wi-Fi schema uses the same btn_action without the optional key.
const wifiPage=JSON.parse(readFileSync(new URL('../public/pages/config-wifi.json',import.meta.url),'utf8'));
const submitModel=window.submitModel;
window.submitModel=(url,body,done)=>url==='/wifi.json'?done(JSON.stringify([{ssid:'Test network',pass:'',dbm:-50,channel:1,enc:'WPA2'}])):submitModel(url,body,done);
const wifi=api.render_blk('config-wifi',wifiPage,{network:['Existing network'],network_pass:['']},'/config');
main.replaceChildren(...wifi);
main.querySelector('#networks button.add').click();
assert.ok([...main.querySelectorAll('[name=network]')].some(field=>field.value==='Test network'));
assert.ok([...main.querySelectorAll('[name=network]')].some(field=>field.value==='Existing network'));
console.log('PASS existing Wi-Fi Add contract');
window.close();
