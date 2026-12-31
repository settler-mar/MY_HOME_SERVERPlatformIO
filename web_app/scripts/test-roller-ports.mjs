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
  function getPost(url,body,done){window.posts.push([url,new URLSearchParams(body)]);done('{}')}
  ;({render_form,render_command_form,serialize_form})
`);

const schema={...page('roller_binds'),url:'/roller-binds'};
const ports=[
  {key:'lposition',name:'Position',direction:'in',kind:'numeric'},
  {key:'ltext',name:'Text',direction:'in',kind:'text'},
  {key:'lrelay',name:'Relay',direction:'out',kind:'command'}
];
const data={max_pos:20000,addr_up:'m/legacy/up',addr_down:'lrelay',addr_pos:'lposition',pos:125,ports};
assert.ok(prepareSignals(schema,data));
const [settings,position,calibration]=schema.data.map(block=>api.render_form('roller',block,data,schema.url));
window.document.body.append(settings,position,calibration);
const up=settings.elements.namedItem('addr_up');
assert.equal(up.value,data.addr_up);
assert.ok(up.querySelector('option[value=lrelay]'));
assert.equal(up.querySelector('option[value=lposition]'),null);
const posSource=settings.elements.namedItem('addr_pos');
assert.ok(posSource.querySelector('option[value=lposition]'));
assert.equal(posSource.querySelector('option[value=lrelay]'),null);
settings.onsubmit({preventDefault(){}});
assert.deepEqual(Object.fromEntries(window.posts.pop()[1]),{max_pos:'20000',addr_up:data.addr_up,addr_down:data.addr_down,addr_pos:data.addr_pos});
for(const command of [position,calibration]) {
  assert.equal(command.querySelector('input[type=submit]'),null);
  command.dispatchEvent(new window.Event('submit',{cancelable:true}));
  assert.equal(window.posts.length,0);
}
const posInput=position.elements.namedItem('pos');
for(const invalid of ['','-1','256','2.5']) {
  posInput.value=invalid;
  position.querySelector('input[type=button]').click();
  assert.equal(window.posts.length,0,invalid);
}
for(const valid of ['0','125','255']) {
  posInput.value=valid;
  position.querySelector('input[type=button]').click();
  assert.deepEqual(Object.fromEntries(window.posts.pop()[1]),{pos:valid});
}
calibration.querySelector('input[type=button]').click();
assert.deepEqual(Object.fromEntries(window.posts.pop()[1]),{calibration:'1'});
console.log('Roller ports: PASS');
