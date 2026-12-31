// Проверка рабочих шаблонов. Устройства и сеть не используются.
import assert from 'node:assert/strict';
import { readFileSync } from 'node:fs';
import { createRequire } from 'node:module';
import { portCatalog } from '../src/port-catalog.mjs';
import { formPorts, prepareSignals, resetPorts, ruleContext } from '../src/form-ports.mjs';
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
const group = {id:'rewriter-0',mode:[],mode_type:[],mode_param:[],mode_href:[],rs_revision:5};
const ws = {session:1,received:{},values:{}};
let calls = 0;
const load = async path => {
  if (path === '/nav.json') return [{url:'/#rewriter-0'}];
  if (path === '/rewriter-0') return group;
  assert.equal(path,'/values');
  calls++;
  return [{code:'a',type:'in.analog',val:0}];
};
const get = current => formPorts(load,'A',ws,current);
const [ports] = await Promise.all([get(), get(group)]);
assert.equal(calls,1);
assert.equal(ports[0].val,0);
ws.received.a = 1;
ws.values.a = 3;
assert.equal((await get())[0].val,3);
assert.equal(calls,1);
await get({...group,rs_revision:6});
ws.session++;
await get();
await formPorts(load,'B',ws);
assert.equal(calls,4);
resetPorts();
await assert.rejects(formPorts(async () => null,'A',ws));
await get();
assert.equal(calls,5);
for (const id of [undefined, 'bad', 0]) {
  await assert.rejects(formPorts(async () => { throw Error('Unexpected request'); },
    'C',ws,{...group,id}), /Invalid rule group/);
}
// У одиночной формы id обозначает номер правила, а ревизия относится к группе.
assert.equal(ruleContext('/clock', {mode:[]}),null);
assert.equal(ruleContext('/rewriter-0',group),group);
let revision = 'v1';
let reads = 0;
const loadRule = async path => {
  if (path === '/values' || path === '/nav.json') return [];
  assert.equal(path,'/rewriter-4');
  reads++;
  return {id:'rewriter-4',rs_revision:revision,mode:['lsrc'],mode_type:[1],
    mode_href:['#rewriter-4-1:id=0'],mode_param:[{addr_out:'lcustom.'+revision,publish_value:0}]};
};
const singleRule = async rs_revision => {
  const page = {url:'/rewriter-4-1',data:[{type:'addr_out',name:'addr_out'}]};
  const values = {id:0,type:1,addr_out:'lcustom.'+rs_revision,rs_revision};
  prepareSignals(page,values);
  values.ports = await formPorts(loadRule,'R',ws,ruleContext(page.url,values));
  assert.deepEqual(values.ports.map(p => p.key),['lrewriter-4-1:id=0']);
  const rule = api.render_form('rule',page,values,page.url+'?id=0');
  assert.equal(rule.elements.namedItem('addr_out').selectedOptions[0].textContent,'Saved · '+values.addr_out);
  assert.equal(new URLSearchParams(api.serialize_form(rule)).get('addr_out'),values.addr_out);
};
await singleRule('v1');
await singleRule('v1');
assert.equal(reads,1);
revision = 'v2';
await singleRule('v2');
assert.equal(reads,2);
await assert.rejects(singleRule('v3'),/Stale rule revision/);
assert.equal(reads,3);
await singleRule('v2');
assert.equal(reads,4);
// Сохранённый выход без собственного показания виден входам других модулей.
const chain = async path => path === '/nav.json' ? [{url:'#rewriter-4'}] : loadRule(path);
for (const url of ['/rewriter-4-1','/clock','/termost']) {
  const model = {id:1,type:1,input:'lcustom.v2'};
  model.ports = await formPorts(chain,'chain',ws,ruleContext(url,model),model);
  assert.deepEqual(model.ports.map(p => p.key),['lrewriter-4-1:id=0']);
  const section = {url,data:[{type:'signal',name:'input',direction:'in'}]};
  const row = api.render_form('module',section,model,url);
  assert.equal(row.elements.namedItem('input').selectedOptions[0].textContent,'Saved · lcustom.v2');
  assert.equal(new URLSearchParams(api.serialize_form(row)).get('input'),model.input);
}
for (const type of ['addr_in','addr_out','addr_all']) {
  const page = {data:[{type,name:'binding'}]};
  const raw = api.render_form('module',page,{binding:'mroom/a'},'/module');
  assert.equal(new URLSearchParams(api.serialize_form(raw)).get('binding'),'mroom/a');
  window.spa_page.base_types[type] = [{type:'select',variant:{l:'Local'}},{type:'parent'}];
  for (const binding of ['lprobe','mroom/a','nroom/b','eunit:target','/raw','off_btn',0]) {
    const row = api.render_form('module',page,{binding},'/module');
    const mode = row.querySelector('.group-addr select');
    const text = row.querySelector('.group-addr input:not([type=hidden])');
    assert.equal(mode.value+text.value,String(binding));
    assert.equal(new URLSearchParams(api.serialize_form(row)).get('binding'),String(binding));
    text.value += '2';
    text.oninput();
    assert.equal(new URLSearchParams(api.serialize_form(row)).get('binding'),binding+'2');
  }
  delete window.spa_page.base_types[type];
}
// Пустые строки для добавления не должны создавать записи в конфигурации.
for (const ready of [false,true]) {
  if (ready) for (const type of ['addr_in','addr_out'])
    window.spa_page.base_types[type] = [{type:'select',variant:{l:'Local'}},{type:'parent'}];
  for (const [module,columns] of [
    ['pid',{pid_temp_in_mqtt:['lprobe.0','mprobe/1']}],
    ['crone',{mode:['0 * * * * *','1 * * * * *'],mode_addr_to:['mcustom/a','lrelay.1'],mode_val:['','0']}]
  ]) {
    const schema = page(module);
    const values = {id:module,pid_z_mqtt:'lz',time_addr:'ltime',...columns};
    const row = api.render_form(module,schema,values,'/'+module);
    row.onsubmit({preventDefault(){}});
    const post = window.posts.pop()[1];
    for (const [key,items] of Object.entries(columns))
      assert.deepEqual(post.getAll(key+'[]'),items,module+' '+key+' base_types='+ready);
    const table = row.querySelector('tbody');
    table.rows[0].classList.add('anim_hide');
    const after = new URLSearchParams(api.serialize_form(row));
    for (const [key,items] of Object.entries(columns))
      assert.deepEqual(after.getAll(key+'[]'),items.slice(1));
    table.rows[1].classList.add('anim_hide');
    const cleared = new URLSearchParams(api.serialize_form(row));
    for (const key of Object.keys(columns)) assert.ok(!cleared.has(key+'[]') && !cleared.has(key));
    assert.equal(cleared.get('clear_pid_inputs'),module==='pid' ? '1' : null);
    assert.equal(cleared.get(module==='pid' ? 'pid_z_mqtt' : 'id'),module==='pid' ? 'lz' : module);
  }
  window.spa_page.base_types = {};
}
const groupPage = {...page('rewriter'),url:'/rewriter-0'};
assert.throws(() => prepareSignals(groupPage,{...group,id:'rewriter-1'}), /Invalid rule group/);
assert.throws(() => prepareSignals(groupPage,{...group,mode:null}), /Invalid rule group/);
assert.equal(prepareSignals(groupPage,group),true);
const display = page('ws_didgi');
const colors = Object.fromEntries(display.data.filter(f => f.type === 'color').map(f => [f.name,0]));
assert.equal(Object.keys(colors).length,7);
const values = {...colors,ports,color_addr:'m/old',addr_color_mode:'lmode',dot:0,pos:0};
prepareSignals(display,values);
const form = api.render_form('ws-didgi',display,values,'/ws-didgi');
const body = new URLSearchParams(api.serialize_form(form));
for (const key in colors) assert.equal(body.get(key),'0');
assert.equal(body.get('color_addr'),'m/old');
assert.equal(body.has('addr_color_mode'),false);
assert.equal(form.elements.namedItem('color_addr').selectedOptions[0].textContent,'Saved · m/old');
assert.equal(form.elements.namedItem('addr_color_mode'),null);
for (const [direction,key,status] of [['in','mroom/probe','Saved'],['in','lmissing','Unavailable'],
  ['out','lrelay.custom','Saved'],['out','nexternal','Saved'],['out','eunit:command','Saved'],
  ['out','lbusy','Unavailable'],['out','lprobe','Unavailable']]) {
  const settings = {data:[{type:'signal',direction,name:'binding'}]};
  const item = api.render_form('module',settings,{binding:key,ports:[
    {key:'lbusy',direction:'out',kind:'command',busy:true},{key:'lprobe',direction:'in',kind:'numeric'}
  ]},'/module');
  assert.equal(item.elements.namedItem('binding').selectedOptions[0].textContent,status + ' · ' + key);
  assert.equal(new URLSearchParams(api.serialize_form(item)).get('binding'),key);
}
const clock = {...page('time'),url:'/clock'};
const clockValues = {ports:[...ports,{key:'lrelay',direction:'out',kind:'command'}], time:'12:34', timestamp:0, set_addr:'lold', summer_time:0};
assert.ok(prepareSignals(clock,clockValues));
const clockForm = api.render_form('clock',clock,clockValues,clock.url);
const clockBody = new URLSearchParams(api.serialize_form(clockForm));
assert.equal(clockBody.get('set_addr'),'lold');
assert.ok(clockForm.querySelector('[data-port=set_addr]'));
assert.equal(clockForm.querySelector('option[value=lrelay]'),null);
for (const field of clock.data.filter(f => f.type === 'addr_out')) {
  assert.equal(clockBody.has(field.name),false);
  assert.equal(clockForm.querySelector('[text="'+field.title+'"] input'),null);
}
assert.equal(clockForm.querySelectorAll('label').length,clock.data.filter(f => f.type !== 'addr_out').length);
for (const [path,names] of [['/counter-35',['addr_counter','addr_reacalc']],['/tac11xx',['out_addr','addr_send']],
  ['/kws306l',['out_addr','addr_send']],['/ads1115-48',['address']],['/gpio-24',['local_name','local_name_1']],
  ['/boiler_ctrl',['out_enable_addr','feedback_load_addr','state_mode_addr']],['/floor_heating',['pump_addr','valve_addr']]]) {
  const data = names.map(name => ({type:'text',name,title:'Fixed'}));
  data.push({type:'input',name:'address',title:'Modbus ID'},{type:'text',name:'reading',title:'Reading'});
  const panel = api.render_form('settings',{data},{address:42,reading:0},path);
  assert.equal(panel.querySelector('[text=Fixed]'),null,path);
  assert.equal(panel.elements.namedItem('address').value,'42');
  assert.equal(panel.querySelector('[text=Reading]').textContent,'0');
}
const bus = page('my_485');
const mode = api.render_form('my_485',bus.data[0],{bus_revision:4},'/my_485');
assert.equal(mode.querySelectorAll('.action-row fieldset').length,3);
assert.equal(mode.querySelectorAll('.action-row input').length,6);
const legacy = {submit:false,data:[
  {type:'button',title:false,value:'Normal Operation',vars:{command:0,mode:0}},
  {type:'button',title:false,value:'Wait for New Devices',vars:{command:0,mode:1}}
]};
for (const section of [legacy,bus.data[0]]) {
  const panel = api.render_form('my_485',section,{bus_revision:4},'/my_485');
  assert.doesNotMatch(panel.outerHTML,/undefined/);
  const pair = panel.querySelector('fieldset[aria-label="Bus mode"]');
  assert.ok(pair);
  const buttons = [...pair.querySelectorAll('input')];
  assert.deepEqual(buttons.map(b => b.value),['Normal','Discovery']);
  for (const [index,button] of buttons.entries()) {
    button.click();
    const [,params] = window.posts.pop();
    assert.deepEqual(Object.fromEntries(params),{command:'0',mode:String(index),bus_revision:'4'});
  }
}
for (const [index,key] of [[1,'save_settings'],[2,'save_devices']]) {
  const save = bus.data[index].data.at(-1);
  for (const title of [save.title,undefined]) {
    const panel = api.render_form('my_485',{submit:false,data:[{...save,title}]},{bus_revision:4},'/my_485');
    assert.doesNotMatch(panel.outerHTML,/undefined/);
    const button = panel.querySelector('input[type=submit]');
    assert.equal(button.value,index === 1 ? 'Save Settings' : 'Save Devices');
    button.click();
    const [,params] = window.posts.pop();
    assert.deepEqual(Object.fromEntries(params),{[key]:'1',bus_revision:'4'});
  }
}
// Curtain actions use the same grouping as the bus commands.
const curtain = page('my_485_curtain');
const movement = api.render_form('curtain',curtain.data[2],{id:1,position:100},'/my_485_curtain');
const position = api.render_form('curtain',curtain.data[3],{id:1},'/my_485_curtain');
const movementButtons = [...movement.querySelectorAll('.action-row fieldset input[type=button]')];
assert.deepEqual(movementButtons.map(b=>b.value),['Open','Close','Stop']);
for (const [i,button] of movementButtons.entries()) {
  button.click();
  assert.deepEqual(Object.fromEntries(window.posts.pop()[1]), {id:'1',command:'4', action:['OPEN','CLOSE','STOP'][i]});
}
const positionRow = position.querySelector('.action-row fieldset');
assert.ok(positionRow.querySelector('label.action-field input[name=set_position]'));
position.elements.set_position.value = '65';
assert.equal(position.querySelector('input[type=submit]'),null);
const beforeEnter = window.posts.length;
position.dispatchEvent(new window.Event('submit',{cancelable:true}));
assert.equal(window.posts.length,beforeEnter);
positionRow.querySelector('input[type=button]').click();
assert.deepEqual(Object.fromEntries(window.posts.pop()[1]),{id:'1',set_position:'65',command:'4',action:'SET_POS'});
assert.equal(curtain.data[4].data[1].vars.command,2);
const fp = page('fpm');
const [commands,led] = fp.data.map(bl => ({...bl,types:fp.types}));
const slots = api.render_command_form('fpm',commands,{capacity:128},'/fpm');
window.document.body.append(slots);
for (const slot of ['','-1','128','0','127']) {
  slots.elements.finger.value = slot;
  slots.querySelector('[data-command="0"]').click();
}
assert.deepEqual(Array.from(window.posts, p => p[1].get('finger')),['0','127']);
const light = {mode:'live'};
for (const key of ['color_ok','color_err','color_info'])
  for (const suffix of ['','_code','_color','_time']) light[key+suffix] = 1;
const lights = api.render_form('fpm',led,light,'/fpm');
const ledBody = new URLSearchParams(api.serialize_form(lights));
assert.equal(ledBody.size,12);
assert.ok(!ledBody.has('command'));
delete light.color_ok;
assert.equal(api.render_form('fpm',led,light,'/fpm').elements.length,0);
const baseTypes = {if_input:[{type:'addr_in',name:'v1'},
  {type:'select',name:'mode',variant:{'=':'=','>':'>'}},{type:'input',name:'v2'}]};
const condition = {url:'/rewriter-0-3',data:page('rw/data')};
const rates = [{code:'counter-39.rate',type:'in.analog',val:0,mqtt:'lpanel.geiger.rate_sample'}];
const resultField = {code:'rewriter-0-3:id=2',type:'in.analog',val:2,mqtt:'lpanel.pressure_ch2'};
const localPorts = portCatalog([...rates,resultField],[{id:'rewriter-0',mode:['lpanel.geiger.rate_sample'],mode_type:[3],
  mode_href:['/#rewriter-0-3:id=2'],mode_param:[JSON.stringify({addr_out:'lpanel.pressure_ch2',publish_value:1})]}]);
assert.equal(localPorts.find(p=>p.key==='l'+rates[0].code)?.savedKey,rates[0].mqtt);
assert.equal(localPorts.find(p=>p.key==='lrewriter-0-3:id=2')?.savedKey,'lpanel.pressure_ch2');
assert.ok(!localPorts.some(p=>p.key.startsWith('lpanel.')));
assert.equal(portCatalog([...rates,{...rates[0],code:'other'}],[]).some(p=>p.key===rates[0].mqtt),false);
const state = {id:2,type:3,ports:[...ports,...localPorts],addr_out:'lpanel.pressure_ch2',if_v1:['la','0'],if_mode:['>','='],if_v2:['0','-1']};
assert.ok(prepareSignals(condition,state,baseTypes));
assert.equal(baseTypes.if_input[0].type,'addr_in');
const conditionForm = api.render_form('rule',condition,state,condition.url+'?id=2');
assert.ok(conditionForm.querySelector('select[data-port=if_v1]'));
assert.equal(conditionForm.querySelector('.group-addr'),null);
const conditionBody = new URLSearchParams(api.serialize_form(conditionForm));
for (const key of ['if_v1','if_mode','if_v2']) assert.deepEqual(conditionBody.getAll(key+'[]'),state[key]);
assert.equal(conditionBody.get('addr_out'),state.addr_out);
assert.doesNotMatch(conditionForm.elements.namedItem('addr_out').selectedOptions[0].textContent,/Unavailable/);
const panel = {id:'rewriter-0',mode:['lads1115-48.3'],mode_type:[3],mode_href:['#rewriter-0-3:id=0'],
  mode_param:[JSON.stringify({addr_out:'lpanel.pressure',publish_value:1,unit:'atm'})]};
const pressure = {code:'rewriter-0-3:id=0',type:'in.analog',val:0};
for (const [values,expected] of [[[],true],[[pressure],true],[[{...pressure,mqtt:'lother'}],false],
  [[{...pressure,mqtt:'lpanel.pressure'}],true],[[{code:'other',mqtt:'lpanel.pressure'}],false]]) {
  const model = {...state,id:0,addr_out:'lpanel.pressure',ports:portCatalog(values,[panel])};
  const template = {url:condition.url,data:page('rw/data')};
  prepareSignals(template,model,baseTypes);
  const form = api.render_form('rule',template,model,condition.url+'?id=0');
  assert.equal(form.elements.namedItem('addr_out').selectedOptions[0].textContent,
    (expected ? 'Saved · ' : 'Unavailable · ') + model.addr_out);
  assert.equal(new URLSearchParams(api.serialize_form(form)).get('addr_out'),model.addr_out);
}
// После миграции выход панели доступен и до первого кадра WS.
for (const values of [[],[pressure],[{...pressure,mqtt:'lrewriter-0-3:id=0'}]]) {
  const addr_out = 'lrewriter-0-3:id=0';
  const rules = {...panel,mode_param:[JSON.stringify({addr_out,publish_value:1,unit:'atm'})]};
  const model = {...state,id:0,addr_out,ports:portCatalog(values,[rules])};
  const template = {url:condition.url,data:page('rw/data')};
  prepareSignals(template,model,baseTypes);
  const form = api.render_form('rule',template,model,condition.url+'?id=0');
  const selected = form.elements.namedItem('addr_out').selectedOptions[0];
  assert.equal(selected.textContent,'None');
  assert.equal(form.querySelector('.fixed-output').textContent,addr_out);
  assert.ok(!form.textContent.includes('lpanel.pressure'));
  assert.deepEqual(new URLSearchParams(api.serialize_form(form)).getAll('addr_out'),[addr_out]);
}
// Изменение порядка и состава группы не меняет владельца. Удаление блокирует старую форму.
for (const slots of [[0],[2,0],[0,2],[2]]) {
  const block = {...panel,mode:slots.map(i=>'lsrc'+i),mode_type:slots.map(()=>3),rs_next:3,
    mode_param:slots.map(i=>({addr_out:'lrewriter-0-3:id='+i})),mode_href:slots.map(i=>'#rewriter-0-3:id='+i)};
  const page = {url:'/rewriter-0-3',data:[{name:'addr_out',type:'addr_out'}]};
  const model = {id:0,type:3,addr_out:'lrewriter-0-3:id=0'};
  prepareSignals(page,model);
  const result = formPorts(async path=>path==='/rewriter-0'?block:[],'slots'+slots,ws,ruleContext(page.url,model));
  if (!slots.includes(0)) {
    await assert.rejects(result,/Missing rule owner/);
    continue;
  }
  model.ports = await result;
  const form = api.render_form('rule',page,model,page.url+'?id=0');
  assert.equal(form.querySelector('.fixed-output').textContent,model.addr_out);
  assert.deepEqual(new URLSearchParams(api.serialize_form(form)).getAll('addr_out'),[model.addr_out]);
}
// Скрытие показания не отключает собственный выход.
for (let type = 1; type <= 16; type++) {
  const url = '/rewriter-0-'+type;
  const key = 'l'+url.slice(1)+':id=0';
  const params = {addr_out:type === 9 || type === 10 ? key+'.val' : key,publish_value:0};
  if (type === 9) Object.assign(params,{mehod:1,values:['lbutton'],values_out:[key+'.ch_0']});
  if (type === 10) Object.assign(params,{out_left:key+'.left',out_right:key+'.right'});
  const block = {...panel,mode_type:[type],mode_href:['#'+url.slice(1)+':id=0'],mode_param:[params]};
  const model = {id:0,type,...params};
  const template = {url,data:Object.keys(params).filter(k => typeof params[k] === 'string')
    .map(name => ({type:'addr_out',name}))};
  prepareSignals(template,model);
  model.ports = await formPorts(async path => path === '/rewriter-0' ? block : [],'test'+type,ws,ruleContext(url,model));
  const row = api.render_form('rule',template,model,url+'?id=0');
  for (const field of template.data) {
    const control = row.elements.namedItem(field.name);
    assert.equal(control.selectedOptions[0].textContent,'None');
    assert.equal(control.parentNode.querySelector('.fixed-output').textContent,params[field.name]);
    assert.equal(model.ports.filter(p => p.key === params[field.name]).length,1);
    assert.equal(control.value,params[field.name]);
    assert.equal(Array.from(control.options).filter(option=>option.value===control.value).length,1);
    assert.equal(new URLSearchParams(api.serialize_form(row)).get(field.name),control.value);
  }
}
for (const mode of [['lpanel.pressure'],['la','lb']]) {
  const block = {...panel,mode, mode_type:mode.map(()=>3),mode_param:mode.map(()=>panel.mode_param[0]),
    mode_href:mode.map((_,i)=>'#rewriter-0-3:id='+i)};
  const conflicting = portCatalog([], [block]);
  assert.ok(!conflicting.some(p=>p.savedKey === 'lpanel.pressure' || p.key === 'lpanel.pressure'));
}
for (const type of [9,10]) {
  const id = 'rewriter-0-'+type+':id=0';
  const cfg = {...panel,mode_type:[type],mode_href:['#'+id],
    mode_param:[{addr_out:'lresult',publish_value:1,mehod:1}]};
  const main = {code:id,type:'in.analog',mqtt:'lresult',val:7};
  const result = {...main,code:id+'.val',val:0};
  for (const values of [[main],[result],[main,result],[result,main]]) {
    const catalog = portCatalog(values,[cfg]);
    assert.equal(catalog.filter(p => p.key === 'l'+id+'.val').length,1);
    assert.equal(catalog.find(p => p.key === 'l'+id+'.val').savedKey,'lresult');
    assert.ok(!catalog.some(p => p.key === 'lresult'));
  }
  for (const values of [[main,{...result,mqtt:'lother'}],[result,{...main,mqtt:'lother'}],
    [main,{...result,code:'other'}]]) {
    const conflicts = portCatalog(values,[cfg]);
    assert.ok(!conflicts.some(p => p.key === 'lresult' || p.savedKey === 'lresult'));
  }
}
for (const addr_out of ['lrewriter-0-3:id=0','lgpio.12','mrelay/set','nexternal','eunit:cmd']) {
  const block = {...panel,mode_param:[{addr_out,publish_value:1}]};
  const catalog = portCatalog([{...pressure,mqtt:addr_out},{code:'gpio.12',type:'out.didgi'}],[block]);
  const model = {...state,id:0,addr_out,ports:catalog};
  const template = {url:condition.url,data:page('rw/data')};
  prepareSignals(template,model,baseTypes);
  const form = api.render_form('rule',template,model,template.url+'?id=0');
  const control = form.elements.namedItem('addr_out');
  assert.equal(Array.from(control.options).filter(o=>o.value===addr_out).length,1);
  assert.equal(form.querySelector('.fixed-output').textContent,'lrewriter-0-3:id=0');
  assert.match(form.querySelector('.port-choice').getAttribute('aria-label'),/^Additional route/);
  assert.ok(!form.textContent.includes('lpanel.pressure'));
  assert.equal(new URLSearchParams(api.serialize_form(form)).get('addr_out'),addr_out);
}
const lost = api.render_form('rule',condition,{...state,addr_out:'lmissing'},condition.url+'?id=2');
assert.match(lost.elements.namedItem('addr_out').selectedOptions[0].textContent,/Unavailable/);
for (const count of [0,1,4,10]) {
  const rows = {...state,if_v1:[],if_mode:[],if_v2:[]};
  for (let i=0;i<count;i++) {
    rows.if_v1.push(i===0 ? '0' : 'la'+i);
    rows.if_mode.push(i%2 ? '>' : '=');
    rows.if_v2.push(String(-i));
  }
  const schema = {url:condition.url,data:page('rw/data')};
  prepareSignals(schema,rows,baseTypes);
  const panel = api.render_form('rule',schema,rows,schema.url+'?id=2');
  const posted = new URLSearchParams(api.serialize_form(panel));
  for (const key of ['if_v1','if_mode','if_v2']) assert.deepEqual(posted.getAll(key+'[]'),rows[key]);
  panel.onsubmit({preventDefault(){}});
  assert.equal(window.posts.pop()[1].has('clear_conditions'),false);
  panel.querySelector('table#if tbody').replaceChildren();
  panel.onsubmit({preventDefault(){}});
  const cleared = window.posts.pop()[1];
  assert.deepEqual(cleared.getAll('clear_conditions'),count ? ['1'] : []);
  for (const key of ['if_v1','if_mode','if_v2']) assert.equal(cleared.has(key+'[]'),false);
}
for (const bad of [{if_mode:['>']},{if_v1:undefined},
  {if_mode:Array(11).fill('='),if_v1:Array(11).fill('lprobe'),if_v2:Array(11).fill('0')}]) {
  assert.throws(()=>prepareSignals({url:condition.url,data:page('rw/data')},{...state,...bad},baseTypes),/Incomplete/);
}
const rule = page('rw/interrupts');
rule.url = '/rewriter-0-9';
rule.data = [...page('rw/data').filter(f => f.name !== 'if'),...rule.data];
const instance = {id:6,type:9,values:['la','lb'],values_mode:[0,1],values_method:[1,3],
  values_method_fix_value:[15,22],values_out:['lx','ly'],ports};
prepareSignals(rule,instance);
const editor = api.render_form('rule',rule,instance,rule.url+'?id=6');
const data = new URLSearchParams(api.serialize_form(editor));
assert.equal(new URL(editor.action).search,'');
assert.equal(data.get('id'),'6');
assert.equal(data.get('addr_out'),'lrewriter-0-9:id=6.val');
assert.deepEqual(data.getAll('values_method[]').slice(0,2),['1','3']);
assert.deepEqual(data.getAll('values_method_fix_value[]').slice(0,2),['15','22']);
assert.equal(editor.querySelectorAll('details').length,3);
const channelKey = 'lrewriter-0-9:id=6';
const stable = {...instance,values:['la','','lb'],values_mode:[0,0,1],values_method:[1,0,3],
  values_method_fix_value:[15,0,22],values_out:[channelKey+'.ch_63','',channelKey+'.ch_0']};
const stableBlock = {id:'rewriter-0',mode:['lstart'],mode_type:[9],mode_href:['#'+channelKey.slice(1)],
  mode_param:[stable],rs_next:7,rs_channels:{6:[63,0]}};
stable.ports = portCatalog([], [stableBlock]);
const channelPanel = api.render_form('rule',rule,stable,rule.url+'?id=6');
const stableOutputs = channelPanel.querySelectorAll('[data-port=values_out]');
for (const index of [0,2]) {
  assert.equal(stableOutputs[index].value,stable.values_out[index]);
  assert.equal(stableOutputs[index].selectedOptions[0].textContent,'None');
  assert.equal(stableOutputs[index].parentNode.querySelector('.fixed-output').textContent,stable.values_out[index]);
  assert.equal(stableOutputs[index].options.length,1);
}
assert.deepEqual(new URLSearchParams(api.serialize_form(channelPanel)).getAll('values_out[]'),stable.values_out);
const interruptChannels = {...instance,values:['la','','lc',''],values_out:['lx','ly','lz',''],
  values_mode:[0,0,1,0],values_method:[1,3,2,0],values_method_fix_value:[0,22,0,0]};
const interruptForm = api.render_form('rule',rule,interruptChannels,rule.url+'?id=6');
const interruptBody = new URLSearchParams(api.serialize_form(interruptForm));
for (const key of ['values','values_out','values_mode','values_method','values_method_fix_value'])
  assert.deepEqual(interruptBody.getAll(key+'[]'),interruptChannels[key].slice(0,3).map(String));
for (const row of [...interruptForm.querySelectorAll('#values tbody tr')].slice(0,3))
  row.classList.add('anim_hide');
const removedChannels = new URLSearchParams(api.serialize_form(interruptForm));
for (const key of ['values','values_out']) assert.deepEqual(removedChannels.getAll(key+'[]'),['']);
for (const key of ['values_mode','values_method','values_method_fix_value'])
  assert.deepEqual(removedChannels.getAll(key+'[]'),['0']);

// Проверяем реальные группы и тело POST без отправки команд.
const targets = await formPorts(async path => path === '/nav.json' ? [] : [
  {code:'gpio.0',type:'out.didgi'}, {code:'probe.1',type:'in.analog',units:'°C'},
  {code:'opentherm.supply_set',type:'out.number'}, {code:'opentherm.max_modulation',type:'out.number'}
], 'Heat', ws);
function heatingForm(id,action,values) {
  const schema = page(id);
  assert.ok(prepareSignals(schema,values));
  const section = schema.data.find(s => s.data.some(f => f.vars?.[action]));
  return api.render_form(id,{...section,types:schema.types},{...values,ports:targets},schema.url);
}
function send(panel) {
  panel.querySelector('input[type=submit]').click();
  return window.posts.pop()[1];
}
for (const pump_addr of ['','lold']) {
  const floor = heatingForm('floor_heating','save_general',{pump_addr,master_result_addr:'lold',boiler_feedback_addr:''});
  const choice = floor.elements.namedItem('pump_addr');
  if (pump_addr) assert.equal(choice,null);
  else assert.deepEqual(Array.from(choice.options,o => o.value),['','lgpio.0']);
  const saved = send(floor);
  assert.equal(saved.get('pump_addr'),pump_addr ? null : '');
  assert.equal(saved.get('master_result_addr'),'lold');
}
const zone = page('floor_heating_zone');
const zoneState = {zone_count:1,zone_index:0,air_addr_1:'lold',air_addr_2:'',air_addr_3:'',
  floor_addr_1:'',floor_addr_2:'lprobe.1',floor_addr_3:'',valve_addr:'',ports:targets};
for (const key of Object.keys(zoneState).filter(k => k !== 'ports'))
  assert.throws(() => prepareSignals(page('floor_heating_zone'),{...zoneState,[key]:null}),/Incomplete/);
assert.throws(() => prepareSignals(page('floor_heating_zone'),{...zoneState,zone_index:1}),/Incomplete/);
assert.ok(prepareSignals(zone,zoneState));
for (const section of zone.data.filter(s => s.data.some(f => f.vars?.save_zone))) {
  const panel = api.render_form('floor_heating_zone',section,zoneState,'/floor_heating?id=0');
  const saved = send(panel);
  assert.deepEqual(saved.getAll('zone_index'),['0']);
  for (const prefix of ['air','floor']) if (saved.has(prefix+'_addr_1')) {
    for (const i of [1,2,3]) {
      const key = prefix+'_addr_'+i;
      assert.equal(saved.get(key),zoneState[key] || '');
      assert.ok(panel.querySelector('[data-port="'+key+'"] option[value="lprobe.1"]'));
    }
  }
  if (saved.has('valve_addr')) assert.equal(saved.get('valve_addr'),'');
}
const boiler = page('boiler_ctrl');
const sourceState = {source_count:2,source:['A','B'],source_enabled:[1,0],source_stale_s:[60,120],
  source_enable_addr:['lold',''],source_supply_addr:['','lprobe.1'],source_load_addr:['',''],
  source_relative_addr:['',''],source_turbo_addr:['',''],source_quality_addr:['','']};
function incompleteColumns(schema,state) {
  for (const [key,items] of Object.entries(state)) {
    if (!Array.isArray(items) || key === 'ports') continue;
    for (const column of [undefined,items.slice(1),[...items,null], [null,...items.slice(1)],Array(items.length)])
      assert.throws(() => prepareSignals(structuredClone(schema),{...state,[key]:column}),/Incomplete/,key);
  }
}
incompleteColumns(boiler,sourceState);
for (const source_count of [undefined,0,1,3,5,'2'])
  assert.throws(() => prepareSignals(page('boiler_ctrl'),{...sourceState,source_count}),/Incomplete/);
const controls = {...sourceState,out_enable_addr:'lold',out_supply_addr:'',out_relative_addr:'',ports:targets};
prepareSignals(boiler,controls);
const outputs = api.render_form('boiler_ctrl',boiler.data.find(s => s.data.some(f => f.name==='out_supply_addr')),controls,boiler.url);
for (const [key,code] of [['out_supply_addr','supply_set'],['out_relative_addr','max_modulation']]) {
  const choice = outputs.elements.namedItem(key);
  assert.deepEqual(Array.from(choice.options,o => o.value),['','lopentherm.'+code]);
  choice.value = 'lopentherm.'+code;
}
const savedOutputs = send(outputs);
assert.ok(!savedOutputs.has('out_enable_addr'));
assert.equal(savedOutputs.get('out_supply_addr'),'lopentherm.supply_set');
const sources = heatingForm('boiler_ctrl','save_sources',sourceState);
const savedSources = send(sources);
for (const key of ['enable','supply','load','relative','turbo','quality']) {
  const column = savedSources.getAll('source_'+key+'_addr[]');
  assert.deepEqual(column,key==='enable'?['lold','']:key==='supply'?['','lprobe.1']:['','']);
}
assert.equal(savedSources.has('clear_sources'),false);
const emptySources = Object.fromEntries(Object.keys(sourceState).map(key => [key,key === 'source_count' ? 0 : []]));
const empty = heatingForm('boiler_ctrl','save_sources',emptySources);
const beforeClear = window.posts.length;
window.confirm = () => false;
empty.querySelector('input[type=submit]').click();
assert.equal(window.posts.length,beforeClear);
window.confirm = () => true;
assert.equal(send(empty).toString(),'save_sources=1&clear_sources=1');
const link = page('my_home_link');
link.types.channel = link.types.channel.filter(f => !['bridge_address','command_address'].includes(f.name));
const channels = {link_revision:'1-10',channel_slot:[2],channel:['243'],channel_channel_id:[9],channel_direction:[1],
  channel_value_type:[1],channel_address:['lold'],ports:targets,
  channels:[{peer_id:'243',channel_id:9,direction:1,value_type:1,address:'lold'}]};
incompleteColumns(link,channels);
assert.throws(() => prepareSignals(structuredClone(link),{...channels,channel_address:['lother']}),/Incomplete/);
assert.throws(() => prepareSignals(structuredClone(link),{...channels,link_revision:''}),/Incomplete/);
assert.ok(prepareSignals(link,channels));
const channelForm = api.render_form('my_home_link',{...link.data.find(s => s.data.some(f => f.name==='channel')),
  types:link.types},channels,link.url);
const kept = send(channelForm);
assert.equal(kept.get('channel_action'),'keep');
assert.equal(kept.get('channel_address'),'lold');
assert.equal([...kept].length,12);
const newRow = channelForm.querySelectorAll('tbody tr')[1];
newRow.querySelector('[name=channel]').value = 243;
newRow.querySelector('[name=channel_channel_id]').value = 10;
newRow.querySelector('[name=channel_direction]').value = 0;
const added = send(channelForm);
assert.deepEqual(added.getAll('channel_address'),['lold','llink.243.10.rx']);
assert.equal(added.get('row_count'),'2');
assert.equal([...added].length,19);
