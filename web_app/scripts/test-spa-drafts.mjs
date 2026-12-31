// Shared JSON form and SPA contract. No devices or network.
import assert from 'node:assert/strict';
import {readFileSync} from 'node:fs';
import {createRequire} from 'node:module';
const {JSDOM} = createRequire(import.meta.url)('jsdom');
const {window} = new JSDOM('<div class="wrapper"><section default id="main"><div class="content"></div></section></div>', {
  url:'http://localhost/#module:id=7',runScripts:'outside-only',pretendToBeVisual:true
});
const source = ['utils.js','randers/form.js','randers/actions.js','randers/table.js','spa.js'].map(file =>
  readFileSync(new URL('../src/'+file,import.meta.url),'utf8').replace(/^import .*$/gm,'').replace(/^export default .*$/gm,'').replace(/^export /gm,'').replace(/\blinkAlert\b/g,file==='randers/table.js'?'tableAlert':'linkAlert')).join('\n');
let posts=[],dialogs=[],decision=false;
window.process={env:{NODE_ENV:'production'}};
window.showAlert=()=>{};
window.confirm=message=>{dialogs.push(message);return decision;};
window.requestModel=(url,body,done,method,fail)=>{if(method==='POST')posts.push({body,done,fail});};
const api=window.eval(`const ws={start(){},unsubscribe(){}};
`+source+`
  function require(){return {groupActions}}
  function getPost(...args){window.requestModel(...args)}
  ;({render_form,render_table,formSnapshot,hasDraft,spa_page})
`);
const root=window.document.querySelector('.wrapper');
const spa=api.spa_page;
spa.wrapper=root; spa.def='#main'; spa.activeHash='#module:id=7';
const fields=[{type:'input',name:'alpha',title:'Name'},{type:'input',name:'rate',title:'Rate',number:{min:0,max:100}},
  {type:'hidden',name:'ports_revision'},{type:'input',name:'live',title:'Live'},{type:'bites',name:'mask',title:'Mask',value:['A','B']}];
const schema={type:'form',data:fields,sections:[{title:'Compact',fields:['alpha','rate'],compact:true}]};
const form=api.render_form('module',schema,{alpha:'Initial',rate:10,ports_revision:1,live:5,mask:0},'/module');
root.querySelector('.content').append(form);
const ctrl=name=>form.elements.namedItem(name);
const dirty=()=>api.hasDraft(root);
assert.equal(form.querySelector('fieldset.compact-fields legend').textContent,'Compact');
assert.equal(form.querySelector('fieldset').nextElementSibling.querySelector('[name=ports_revision]').name,'ports_revision');
ctrl('live').setAttribute('update','test');
form.draftBaseline=api.formSnapshot(form);
ctrl('live').value='999';
assert.equal(dirty(),false);
ctrl('alpha').value='Edited'; assert.equal(dirty(),true);
ctrl('alpha').value='Initial'; assert.equal(dirty(),false);
ctrl('rate').value='0'; assert.equal(dirty(),true);
ctrl('rate').value='10'; assert.equal(dirty(),false);
ctrl('ports_revision').value='2'; assert.equal(dirty(),false);
form.querySelector('.bits_checkbox input').click(); assert.equal(dirty(),true);
form.querySelector('.bits_checkbox input').click(); assert.equal(dirty(),false);
console.log('PASS normal, zero, hidden widget, revision and compact section');
let calls=0;
spa.show=()=>{calls++;};
const move=hash=>{window.history.replaceState(null,'',hash);spa.onhashchange();};
ctrl('alpha').value='Edited'; move('#other:id=9');
assert.equal(window.location.hash,'#module:id=7'); assert.equal(calls,0); assert.equal(dirty(),true);
ctrl('alpha').value='Initial'; move('#other:id=9');
assert.equal(calls,1); assert.equal(dialogs.length,1);
spa.activeHash='#module:id=7'; window.history.replaceState(null,'',spa.activeHash);
ctrl('alpha').value='Saved'; form.requestSubmit();
const pending=posts.length;form.requestSubmit();assert.equal(posts.length,pending,'duplicate POST blocked');
posts.at(-1).done(JSON.stringify({msg:'OK',ports_revision:3})); assert.equal(dirty(),false);
ctrl('alpha').value='Rejected'; form.requestSubmit();
posts.at(-1).done(JSON.stringify({err:'Invalid'})); assert.equal(dirty(),true);
form.requestSubmit(); posts.at(-1).fail(0); assert.equal(dirty(),true);
form.requestSubmit(); ctrl('alpha').value='Later';
posts.at(-1).done(JSON.stringify({msg:'OK'})); assert.equal(dirty(),true);
ctrl('alpha').value='Rejected'; assert.equal(dirty(),false);
console.log('PASS navigation cancel, clean navigation and POST success/error/race');
const other=api.render_form('module',{data:[{type:'input',name:'other',title:'Other'}]},{other:'A'},'/module');
root.append(other);
other.elements.namedItem('other').value='B';
ctrl('rate').value='11'; form.requestSubmit(); posts.at(-1).done(JSON.stringify({msg:'OK',refresh:true}));
assert.equal(dirty(),true); assert.equal(calls,1,'refresh cancelled if another form has a draft');
other.elements.namedItem('other').value='A'; assert.equal(dirty(),false);
const transient=api.render_form('module',{draft:false,data:[{type:'input',name:'query'}]},{query:''},'/module');
root.append(transient);transient.elements.namedItem('query').value='temporary';assert.equal(dirty(),false);
console.log('PASS other-form draft retained and transient opt-out');
const commandForm=api.render_form('module',{type:'command_form',data:[{type:'input',name:'slot'}]},{slot:'1'},'/module');
root.append(commandForm);commandForm.elements.namedItem('slot').value='2';assert.equal(dirty(),false);
const mixed=api.render_form('module',{data:[{type:'input',name:'same'},{type:'input',name:'same'}]},{same:'V'},'/module');
root.append(mixed);const [editable,live]=mixed.querySelectorAll('[name=same]');live.setAttribute('update','v');
mixed.draftBaseline=api.formSnapshot(mixed);live.value='WS';assert.equal(dirty(),false);
editable.value='New';assert.equal(dirty(),true);mixed.remove();
const list=api.render_form('module',{data:[{type:'multiinput',name:'items',title:'Items',subtype:'item',maxLine:5}],
  types:{item:[{type:'parent',title:'ID'},{type:'input',name:'label',title:'Name'}]}},{items:['7'],items_label:['Test']},'/module');
root.append(list);assert.equal(dirty(),false);
list.querySelector('tbody .del').click();assert.equal(dirty(),true,'deletion detected before animation ends');
assert.ok(!api.formSnapshot(list).includes('items=7'));list.remove();
console.log('PASS command forms, mixed live fields and immediate multiinput deletion');

const colors=api.render_form('module',{submit:false,data:[
  {type:'button',value:'Delete',color:'red',vars:{command:'delete'}},
  {type:'button',value:'Legacy',vars:{command:'legacy'}},
  {type:'submit',value:'Invalid',color:'url(evil)'}
]},{},'/module');
assert.equal(colors.querySelector('[value=Delete]').dataset.buttonColor,'red');
assert.equal(colors.querySelector('[value=Legacy]').dataset.buttonColor,undefined);
assert.equal(colors.querySelector('[value=Invalid]').dataset.buttonColor,undefined);
const rows=api.render_table('module',{name:'rows',title:'Rows',data:[
  {type:'button',value:'Delete',color:'red'},
  {type:'btn_action',name:'Add',color:'blue'}
]}, {rows:[{}]}, '/module');
assert.equal(rows.querySelector('tbody button').dataset.buttonColor,'red');
assert.equal(rows.querySelector('button.add').dataset.buttonColor,'blue');
const head=api.render_table('module',{name:'results',url:'/scan',data:[{type:'btn_action',name:'Add',refreshColor:'gray'}]}, {}, '/module');
assert.equal(head.querySelector('button.refresh').dataset.buttonColor,'gray');
console.log('PASS palette for form, table, Add, Refresh, legacy and invalid color');
const old=root.querySelector('.content');
let y=200;
Object.defineProperty(window,'scrollY',{get:()=>y});
window.scrollTo=(_x,value)=>{y=value;};
form.getBoundingClientRect=()=>({top:100-y,bottom:400-y});
const restore=spa.keepScroll(old);
const next=window.document.createElement('div');
const block=window.document.createElement('form');
block.getBoundingClientRect=()=>({top:150-y,bottom:450-y});
next.append(block);
const table=window.document.createElement('table');table.innerHTML='<tbody class="loading"></tbody>';next.append(table);
root.append(next);
y=0;restore(next);
await new Promise(resolve=>window.requestAnimationFrame(()=>window.requestAnimationFrame(resolve)));
assert.equal(y,250);
block.getBoundingClientRect=()=>({top:250-y,bottom:550-y});
table.tBodies[0].classList.remove('loading');
await new Promise(resolve=>window.requestAnimationFrame(()=>window.requestAnimationFrame(resolve)));
assert.equal(y,350);
assert.equal(spa.cancelScroll,null);
console.log('PASS refresh scroll anchor and async table completion');
spa.onhashchange=()=>{};
spa.init();
const unload=()=>window.dispatchEvent(new window.Event('beforeunload',{cancelable:true}));
assert.equal(unload(),true,'clean page permits reload');
ctrl('alpha').value='Unsaved';
assert.equal(unload(),false,'dirty page blocks unload');
ctrl('alpha').value='Rejected';
assert.equal(unload(),true,'reverted page permits reload');
console.log('PASS browser beforeunload contract');
window.close();
