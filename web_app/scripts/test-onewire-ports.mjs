// Проверка рабочих шаблонов. Устройства и сеть не используются.
import assert from 'node:assert/strict';
import { readFileSync } from 'node:fs';
import { createRequire } from 'node:module';
import { prepareSignals } from '../src/form-ports.mjs';
import {portCatalog} from '../src/port-catalog.mjs';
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

// Keep raw value codes/routes; unsupported outputs cannot be selected.
const values=[
  {title:'DS18B20',code:'ds1820-ab',type:'in.analog',val:21.5,mqtt:'m/old/temp',port:{direction:'in',kind:'temperature'}},
  {title:'DS2450',code:'ds2450-ab.0',type:'in.analog',val:12,mqtt:'m/old/adc.0',port:{direction:'in',kind:'numeric'}},
  {title:'DS2408',code:'ds2408-ab.1',type:'in.didgi',val:255,port:{direction:'in',kind:'event'}},
  {title:'DS2408',code:'ds2408-ab.2',type:'out.didgi',val:0,port:{direction:'out',kind:'command',available:false}},
  {title:'DS2413',code:'ds2413-ab.4',type:'in.didgi',val:0,port:{available:false}},
  {title:'DS2406',code:'ds2406-ab',type:'out.didgi',val:0,port:{available:false}}
];
const ports=portCatalog(values,[]);
assert.deepEqual(ports.map(p=>p.code),values.slice(0,3).map(v=>v.code));
assert.deepEqual(ports.map(p=>p.kind),['temperature','numeric','event']);
assert.deepEqual(ports.map(p=>p.direction),['in','in','in']);
const id='28-00-00-00-00-00-00-00'; // UI does not validate device CRC; HTTP does.
for (const module of ['ds1820','ds2450']) {
  const schema={...page(module),url:'/'+module};
  const data={id:1,code:id,pin:4,interval:30,val:21.5,local_name:'l'+module+'-ab',mqtt:'m/legacy/value'};
  const form=api.render_form(module,schema,data,schema.url);
  const body=new URLSearchParams(api.serialize_form(form));
  for (const key of ['code','pin','id','interval']) assert.equal(body.get(key),String(data[key]),module+' '+key);
  assert.equal(body.has('mqtt'),false);
  assert.ok(form.textContent.includes(data.mqtt));
  if(module==='ds1820') {
    assert.ok(form.textContent.includes('21.5'));
    assert.equal(body.has('val'),false);
  }
}
const io={...page('ds2408'),url:'/ds2408'};
const data={id:1,code:'29-00-00-00-00-00-00-00',pin:4,mask_form:1,mqtt:'m/legacy/io',local_name:'lds2408-ab',
  val:[],role:[1,128],invert_:[2],start:[4],mode:[8,128]};
const form=api.render_form('ds2408',io,data,io.url);
const body=()=>new URLSearchParams(api.serialize_form(form));
assert.equal(body().get('mask_form'),'1');
assert.equal(body().has('mqtt'),false);
for (const [key,expected] of Object.entries({role:['1','128'],invert_:['2'],start:['4'],mode:['8','128']})) {
  const selected=[...form.querySelectorAll('input[name="'+key+'"]:checked')].map(e=>e.value);
  assert.deepEqual(selected,expected);
  const actual=expected.length===1?[body().get(key)]:body().getAll(key+'[]');
  assert.deepEqual(actual,expected);
}
for (const e of form.querySelectorAll('input[type=checkbox]')) e.checked=false;
assert.equal(body().get('mask_form'),'1');
for(const key of ['role','invert_','start','mode']) assert.equal(body().has(key)||body().has(key+'[]'),false);
for(const module of ['ds2406','ds2413']) {
  const schema={...page(module),url:'/'+module};
  const row={...data,role:129,invert_:2,start:4,mode:8,val:0};
  const form=api.render_form(module,schema,row,schema.url);
  const saved=new URLSearchParams(api.serialize_form(form));
  assert.equal(saved.has('mqtt'),false);
  assert.equal(saved.has('mask_form'),false);
  assert.equal(saved.get('id'),'1');
  assert.equal(saved.get('pin'),'4');
}
console.log('OneWire ports: PASS');
