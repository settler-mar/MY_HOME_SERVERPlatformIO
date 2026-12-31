// The same declarative renderer works for any form and for the actual scanner.
import assert from 'node:assert/strict';
import {readFileSync} from 'node:fs';
import {createRequire} from 'node:module';
const {JSDOM} = createRequire(import.meta.url)('jsdom');
const {window} = new JSDOM('<main></main>', {
  url:'http://localhost/', runScripts:'outside-only'
});
window.process = {env:{NODE_ENV:'production'}};
const source = ['utils.js','randers/form.js','randers/actions.js'].map(file =>
  readFileSync(new URL('../src/'+file,import.meta.url),'utf8')
    .replace(/^import .*$/gm,'').replace(/^export /gm,'')).join('\n');
const api = window.eval(source + `
  const spa_page={base_types:{}};
  function require(){return {groupActions}}
  function getPost(url,body,done){window.lastPost={url,body};done("{}")}
  ;({render_form,serialize_form})
`);
const mount = (schema, values, url) => {
  const form = api.render_form('test',schema,values,url);
  window.document.querySelector('main').replaceChildren(form);
  return form;
};
const ctrl = (form,name) => form.elements.namedItem(name);
const row = (form,name) => ctrl(form,name).closest('label');
const choose = (form,name,value) => {
  const field = ctrl(form,name);
  field.value = String(value);
  field.dispatchEvent(new window.Event('change',{bubbles:true}));
};
const settings = {type:'form',data:[
  {type:'select',name:'mode',variant:{0:'Auto',1:'Manual',2:'Timed'}},
  {type:'select',name:'enabled',variant:{0:'No',1:'Yes'}},
  {type:'input',name:'period',number:{min:1,required:true},visibleWhen:{mode:[1,2],enabled:1}},
  {type:'input',name:'unrelated'}
],sections:[{title:'Settings',fields:['mode','enabled','period'],compact:true}]};
let form = mount(settings,{mode:0,enabled:1,period:'',unrelated:'keep'},'/other');
assert.equal(row(form,'period').hidden,true);
assert.equal(ctrl(form,'period').disabled,true);
assert.equal(form.checkValidity(),true);
choose(form,'mode',1);
assert.equal(row(form,'period').hidden,false);
assert.equal(form.checkValidity(),false);
ctrl(form,'period').value='42';
assert.equal(form.checkValidity(),true);
choose(form,'enabled',0);
assert.equal(row(form,'period').hidden,true);
assert.equal(ctrl(form,'period').value,'42');
assert.equal(new URLSearchParams(api.serialize_form(form,{})).get('period'),'42');
choose(form,'enabled',1);
choose(form,'mode',2);
assert.equal(row(form,'period').hidden,false);
assert.equal(ctrl(form,'period').disabled,false);
assert.equal(ctrl(form,'period').value,'42');
assert.equal(row(form,'unrelated').hidden,false);
console.log('PASS generic equality, multiple conditions, alternatives, validation and hidden value serialization');
const page=JSON.parse(readFileSync(new URL('../../data/pages_base/my_485_custom_scan.json',import.meta.url),'utf8'));
form=mount(page.data[0],{addressMode:0,firstAddress:11,lastAddress:20,registerAddress:42,
  scanBaud:0,scanFormat:0,serviceConfirmed:0,scanPage:1,scanTemplateId:0,fc:3,firstReg:0,lastReg:10,timeoutMs:250},page.url);
assert.equal(row(form,'firstAddress').hidden,false);
assert.equal(row(form,'lastAddress').hidden,false);
choose(form,'addressMode',1);
assert.equal(row(form,'firstAddress').hidden,true);
assert.equal(row(form,'lastAddress').hidden,true);
assert.equal(row(form,'registerAddress').hidden,false);
const post=new URLSearchParams(api.serialize_form(form,{}));
assert.equal(post.get('addressMode'),'1');
assert.equal(post.get('firstAddress'),'11');
assert.equal(post.get('lastAddress'),'20');
assert.equal(post.get('registerAddress'),'42');
const click = name => {
  const button = [...form.querySelectorAll('input[type=button]')].find(item => item.value===name);
  assert.ok(button,name);
  button.click();
  return new URLSearchParams(window.lastPost.body);
};
const scan = click('Scan devices');
assert.equal(scan.get('command'),'scan_devices');
assert.equal(scan.get('addressMode'),'1');
const registers = click('Scan registers');
assert.equal(registers.get('command'),'scan_registers');
assert.equal(registers.get('registerAddress'),'42');

choose(form,'addressMode',0);
assert.equal(row(form,'firstAddress').hidden,false);
assert.equal(ctrl(form,'firstAddress').value,'11');
assert.equal(ctrl(form,'lastAddress').value,'20');
console.log('PASS production scanner JSON, full/custom address range and independent register address');
