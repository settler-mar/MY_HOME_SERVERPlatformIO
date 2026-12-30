// Штатные формы стенда. Вместо сетевого запроса вызываем обработчик модели.
const assert = require('node:assert/strict');
const { readFileSync } = require('node:fs');
const { JSDOM } = require('jsdom');
const { window } = new JSDOM('<main></main>', { url: 'http://localhost/', runScripts: 'outside-only' });
window.structuredClone = structuredClone;
window.process = { env: { NODE_ENV: 'development' } };
window.showAlert = () => {};
window.spa_page = { base_types: {}, onhashchange() {} };
const read = file => readFileSync(__dirname + '/../' + file, 'utf8');
const loads = [];
let failValues = false;
window.fetch = async url => {
  const path = new URL(url).pathname;
  loads.push(path);
  if (failValues && path === '/values') throw Error('Нет связи');
  return { ok:true, text:() => read('public' + path) };
};
const countValues = () => loads.filter(path => path === '/values').length;
const source = ['utils.js', 'signals.mjs', 'port-catalog.mjs', 'group-ports.mjs', 'randers/form.js', 'dev/ports.mjs', 'dev/meter-settings.mjs', 'dev/bus-settings.mjs', 'dev/heating-settings.mjs', 'dev/device-settings.mjs', 'dev/settings-index.mjs', 'dev/rule-links.mjs', 'dev/device.js', 'randers/port-fields.js', 'randers/fpm.js', 'randers/actions.js']
  .map(file => read('src/' + file).replace(/^import .*$/gm, '').replace(/^export /gm, '')).join('\n');
window.templates = require("../src/dev/templates.cjs");
window.loadTemplate = path => JSON.parse(read('src/dev/' + path));
const pages = read('src/dev/rule-pages.js').replace(/^import .*$/gm, '').replace(/^export /gm, '').replaceAll('require(', 'window.loadTemplate(');
const api = window.eval(source + '\n' + pages + `
  function require() { return { configurePorts, signalSelect, rulePage, layoutFpm, groupActions }; }
  function getPost(url, body, done, method, fail) { window.sent = request(url, body, done, fail); }
  ({ render_form, render_command_form, request, formValues, reset, setScenario, portsKey, portCatalog, signalSelect, serialize_form })
`);
const { portsKey } = api;
const saved = () => JSON.parse(window.sessionStorage.getItem(portsKey));
const request = (url, body = '') => new Promise((resolve, reject) =>
  api.request(url, body, text => resolve(JSON.parse(text)), reject).catch(reject));
async function hydrate(schema,url = schema.url) {
  const raw = await request(url);
  assert.ok(!Object.hasOwn(raw,'ports'),url);
  return api.formValues(schema,raw);
}
async function open(name) {
  const page = JSON.parse(read('public/pages/' + name + '.json'));
  const form = api.render_form(name, page.type === 'group' ? page.data.find(x => x.type === 'form') : page, await hydrate(page), page.url);
  window.document.querySelector('main').replaceChildren(form);
  assert.equal(form.querySelector('dialog'), null);
  return form;
}
function edit(el, value) {
  el.value = value;
  for (const event of ['input','change']) el.dispatchEvent(new window.Event(event, { bubbles:true }));
}
async function save(form) {
  const submit = form.querySelector('[type=submit]');
  assert.equal(submit.disabled, false);
  window.sent = null;
  submit.click();
  assert.ok(window.sent);
  await window.sent;
}
async function test() {
  let form = await open('bme280');
  const field = name => form.elements.namedItem(name);
  assert.equal(field('mqtt'), null);
  assert.equal(field('publish'), null);
  assert.equal((await request('/bme280')).readings.length, 3);
  form = await open('config-mqtt');
  edit(field('mqtt'), '1');
  await save(form);
  assert.equal((await request('/status')).mqtt, 'enabled');
  form = await open('bme280');
  assert.equal(field('publish'), null);
  const body = api.serialize_form(form);
  assert.equal(body, 'ports_revision=1&interval=10');
  assert.ok((await request('/bme280', body + '&temp=attack')).err);
  assert.ok((await request('/bme280', body + '&mqtt=0')).err);
  await save(form);
  await assert.rejects(request('/bme280', body), code => code === 409);
  assert.equal(saved().bme280.publish, undefined);
  assert.ok((await request('/bme280','ports_revision=2&interval=10&publish=1')).err);
  assert.equal(countValues(),0);
  const termost = JSON.parse(read('public/pages/termost.json'));
  const raw = await request('/termost');
  assert.ok(!Object.hasOwn(raw,'ports'));
  assert.equal(countValues(),0);
  failValues = true;
  assert.ok((await hydrate(termost)).err);
  failValues = false;
  const [a,b] = await Promise.all([hydrate(termost), hydrate(termost)]);
  assert.equal(countValues(),2);
  assert.ok(a.ports.length && b.ports.length);
  a.ports.length = 0;
  assert.ok(b.ports.length);
  form = await open('termost');
  assert.equal(field('mqtt'), null);
  assert.equal(field('publish'), null);
  assert.doesNotMatch(field('output').textContent, /NTC|DS18B20/);
  assert.match(field('source').textContent, /NTC/);
  const choices = filter => {
    const ports = api.portCatalog([{code:'a',type:'in.int'}, {code:'b',type:'out.didgi'}, {code:'c'}], []);
    const select = api.signalSelect(window.document.createElement('div'), {name:'probe', ...filter}, {ports});
    return [...select.options].map(o => o.value).filter(Boolean);
  };
  assert.deepEqual(choices({}), ['la','lb','lc']);
  assert.deepEqual(choices({direction:'in'}), ['la','lc']);
  assert.deepEqual(choices({kinds:['command']}), ['lb','lc']);
  assert.deepEqual(choices({direction:'out',kinds:['numeric']}), ['lc']);
  for (const name of ['source','target']) {
    const ids = [...field(name).options].map(o => o.value);
    assert.ok(ids.includes('ltac.1.v') && !ids.includes('ltermost.temp') && !ids.includes('1946157063'));
  }
  edit(field('source'), 'ltac.1.v');
  await save(form);
  form = await open('termost');
  assert.equal(field('source').value, 'ltac.1.v');
  assert.equal((await request('/values')).find(p => p.code === 'termost.temp').val, '220');
  const ntc = 'lrewriter-0-11:id=0';
  edit(field('source'), ntc);
  edit(field('setpoint'), '0');
  edit(form.querySelector('table select'), ntc + '.u');
  assert.ok(api.serialize_form(form).includes('monitor[]='));
  await save(form);
  assert.equal(saved().termost.monitor[0], ntc + '.u');
  assert.equal(saved().termost.source, ntc);
  assert.equal(saved().termost.setpoint, 0);
  assert.equal(typeof saved().termost.output, 'number');
  form = await open('termost');
  assert.equal(field('source').value, ntc);
  assert.equal(form.querySelector('table select').value, ntc + '.u');
  edit(field('target'), 'link:243:3');
  await save(form);
  assert.equal(saved().termost.target, 'link:243:3');
  assert.ok(!api.serialize_form(form).includes('setpoint='));
  edit(field('target'), '');
  assert.equal(field('setpoint').value, '0');
  edit(field('target'), 'link:243:3');
  const bad = api.serialize_form(form).replace('source=' + encodeURIComponent(ntc), 'source=1946157063');
  assert.ok((await request('/termost', bad)).err);
  form.querySelector('tbody .del').click();
  await save(form);
  assert.equal(saved().termost.monitor.length, 0);
  assert.ok((await request('/rewriter-0', 'id=rewriter-0')).err);
  assert.ok((await request('/rewriter-0', 'id=rewriter-0&mode=lother&mode_type=11&mode_param={}')).err);
  window.sessionStorage.setItem('my-home.dev.rewriter-0', JSON.stringify({id:'rewriter-0',mode:[]}));
  assert.equal((await request('/values')).find(p => p.code === 'termost.temp').val, '—');
  window.sessionStorage.removeItem('my-home.dev.rewriter-0');
  const rules = await request('/rewriter-0');
  const values = await request('/values');
  assert.deepEqual((await request('/bme280')).readings,
    values.find(group => group.href === '/#bme280').data.map(({title,code,val,unit}) => ({title,code,value:String(val),unit})));
  assert.equal(api.portCatalog(values, []).some(p => p.key === ntc), false);
  assert.ok(api.portCatalog(values, [rules]).some(p => p.key === ntc));
  form = await open('config-mqtt');
  edit(field('mqtt'), '0');
  await save(form);
  form = await open('bme280');
  assert.equal(field('publish'), null);
  edit(field('interval'), '15');
  await save(form);
  assert.equal(saved().bme280.publish, undefined);
  assert.equal(saved().termost.source, ntc);
  assert.equal(countValues(),2);
  api.setScenario('no-values');
  form = await open('termost');
  assert.equal(form.querySelector('[type=submit]'), null);
  api.setScenario('offline');
  await assert.rejects(request('/termost', body));
  api.reset();
  assert.equal(saved(), null);
  const beforeIndex = countValues();
  const nav = JSON.parse(read('public/nav.json'));
  const devices = nav.flatMap(item => [item,...(item.items || [])])
    .filter(item => !['/','/#system'].includes(item.url)).map(item => ({href:item.url.slice(1)}));
  assert.ok(!devices.some(item => item.href === '#settings'));
  const group = await request('/rewriter-0');
  const index = { devices, rules:group.mode_href.map(href => ({href})),
    create:Array.from({length:16},(_,i) => ({href:'#rewriter-0-' + (i+1) + ':id=new'})) };
  assert.equal(countValues(),beforeIndex);
  assert.equal(index.devices.length, 31);
  assert.equal(index.create.length, 16);
  for (const name of ['clock','logs','counter-18','counter-23','ads1115-48','config-ethernet']) {
    const page = await request('/pages/' + name + '.json');
    const values = await hydrate(page);
    const rendered = api.render_form(name, page, values, page.url);
    const params = new URLSearchParams(api.serialize_form(rendered));
    if (name==='counter-18') {
      assert.equal(params.has('addr_counter'),false);
      params.set('save_max_s', '1');
      assert.ok((await request(page.url,params.toString())).err);
      params.set('save_max_pulses','10');
      params.set('reculc_set','0');
    }
    if (name==='ads1115-48') {
      params.set('spike_threshold_mv','6145');
      assert.ok((await request(page.url,params.toString())).err);
      params.set('spike_threshold_mv','6144');
    }
    const savedForm=await request(page.url,params.toString());
    assert.ok(savedForm.msg,name+' '+savedForm.err);
    const restored=await request(page.url);
    if (name==='counter-18') assert.equal(restored.reacalc,0);
    if (name==='ads1115-48') assert.equal(restored.spike_threshold_mv,6144);
    if (name==='logs') assert.deepEqual(restored.out,['lanalog-34']);
  }
  assert.ok((await request('/fpm','finger=8&command=1')).msg);
  assert.match((await request('/fpm')).slots,/8/);
  assert.ok((await request('/fpm','finger=8&command=0')).msg);
  assert.doesNotMatch((await request('/fpm')).slots,/8/);
  const fp = await request('/pages/fpm.json');
  const initial = await request('/fpm');
  const [commands, led] = fp.data.map(block => ({...block, types:fp.types}));
  const slots = api.render_command_form('fpm',commands,initial,'/fpm');
  const lights = api.render_form('fpm',led,initial,'/fpm');
  window.document.querySelector('main').replaceChildren(slots, lights);
  assert.equal(slots.querySelectorAll('[data-command]').length,4);
  edit(lights.elements.color_ok,'201');
  edit(slots.elements.finger,'8');
  for (const code of [1,0]) {
    window.sent = null;
    slots.querySelector('[data-command="'+code+'"]').click();
    assert.ok(window.sent);
    await window.sent;
    assert.equal(slots.slotList.textContent.includes('8'),Boolean(code));
    assert.equal(lights.elements.color_ok.value,'201');
  }
  assert.equal(new URLSearchParams(api.serialize_form(lights)).size,12);
  await save(lights);
  assert.equal((await request('/fpm')).color_ok,'201');
  const busPage = await request('/pages/my_485.json');
  const busActions = api.render_form('my_485',busPage.data[0],await request('/my_485'),'/my_485');
  window.document.querySelector('main').replaceChildren(busActions);
  assert.equal(busActions.querySelectorAll('.action-row fieldset').length,3);
  const buttons = busActions.querySelectorAll('.action-row input');
  assert.equal(buttons.length,6);
  for (const mode of [1,0]) {
    buttons[mode].click();
    await window.sent;
    assert.equal((await request('/my_485')).mode,mode);
  }

  for (const item of [...index.devices, ...index.rules, ...index.create]) {
    const [name, query] = item.href.slice(1).split(':');
    window.location.hash = item.href;
    const schema = await request('/pages/' + name + '.json');
    const values = await hydrate(schema,schema.url + (query ? '?' + query : ''));
    assert.ok(schema.type && !values.err, name);
    if (!['config-mqtt','ha_discovery'].includes(name)) {
      assert.doesNotMatch(JSON.stringify(schema), /"name":"(?:mqtt|publish)"/,name);
      assert.ok(!('mqtt' in values || 'publish' in values),name);
    }
    if (name === 'rewriter-0') assert.equal(schema.types.mode.find(f => f.name === '@parent').title,'Trigger input');
    if (name === 'tac' || name === 'kws') {
      const section = schema.data.find(f => f.type === 'form');
      assert.equal(section.data.find(f => f.name === 'addr_send').type,'text');
      assert.equal(values.addr_send,name === 'tac' ? 'ltac11xx.send' : 'lkws306l.send');
      const form = api.render_form(name,section,values,schema.url);
      const body = api.serialize_form(form);
      assert.ok(!new URLSearchParams(body).has('addr_send'));
      assert.ok((await request(schema.url,body+'&addr_send=other')).err);
      assert.ok((await request(schema.url,body)).ports_revision);
      assert.equal((await request(schema.url)).addr_send,values.addr_send);
    }
    if (['ws-didgi','ina3221','fpm'].includes(name)) {
      const raw = await request(schema.url);
      assert.doesNotMatch(JSON.stringify(raw), /"m\//,name);
      assert.ok(!('addr_out_u' in raw || 'addr_err' in raw));
    }
    if (/^(ds1820|analog|bh1750)-/.test(name)) {
      assert.ok(values.code && schema.data.some(f => f.name === 'code' && f.type === 'text'));
      const form = api.render_form(name,schema,values,schema.url);
      assert.ok(!new URLSearchParams(api.serialize_form(form)).has('code'));
      assert.ok((await request(schema.url,api.serialize_form(form))).ports_revision);
    }
    if (name.startsWith('rewriter-0-')) {
      const rule = api.render_form(name,schema,values,schema.url);
      assert.ok(rule.querySelector(query === 'id=new' ? '[data-port=mode_source]' : 'input[type=hidden][name=mode_source]'));
      assert.equal(rule.querySelectorAll('input[type=search]:not([popover] input)').length,0);
      if (query !== 'id=new') {
        const response = await request(schema.url, api.serialize_form(rule));
        assert.ok(response.msg, name + ' ' + response.err);
      }
    }
  }
  assert.equal(countValues(),beforeIndex + 1);
  window.location.hash = '#rewriter-0';
  const table = await open('rewriter-0');
  assert.equal(table.querySelector('a').getAttribute('href'),group.mode_href[0]);
  const sources = table.querySelectorAll('[data-port=mode]');
  assert.equal(sources[1].value,group.mode[1]);
  const detail = await request('/pages/rewriter-0-11.json');
  const ntcValues = await hydrate(detail,'/rewriter-0-11?id=0');
  const ntcForm = api.render_form('rewriter-0-11',detail,ntcValues,detail.url);
  const detailBody = api.serialize_form(ntcForm);
  const blocks = ntcForm.querySelectorAll('details.form-section');
  assert.equal(blocks.length,4);
  assert.equal(ntcForm.querySelectorAll('fieldset.form-section').length,2);
  assert.ok([...blocks].every(block => !block.open));
  for (const block of blocks) block.querySelector('summary').click();
  assert.equal(api.serialize_form(ntcForm),detailBody);
  edit(ntcForm.elements.val_a,'0');
  edit(ntcForm.elements.is_or,'1');
  for (const block of blocks) block.open = false;
  const post = new URLSearchParams(api.serialize_form(ntcForm));
  assert.equal(post.get('val_a'),'0');
  assert.equal(post.get('is_or'),'1');
  ntcForm.elements.val_a.dispatchEvent(new window.Event('invalid'));
  assert.ok(blocks[0].open);
  edit(sources[1],'lgpio.1');
  const tableBody = api.serialize_form(table);
  const updated = await request('/rewriter-0',tableBody);
  assert.ok(updated.refresh);
  assert.equal(updated.mode.length,group.mode.length);
  assert.equal(updated.mode[1],'lgpio.1');
  assert.deepEqual(updated.mode_href,group.mode_href);
  await assert.rejects(request('/rewriter-0',tableBody), code => code === 409);
  await assert.rejects(request(detail.url,detailBody), code => code === 409);
  const edited = await request('/rewriter-0');
  assert.equal(edited.mode[1],'lgpio.1');
  assert.equal(edited.rs_revision,updated.rs_revision);
  assert.equal(JSON.parse(edited.mode_param[4]).values.length, 9);
  for (const params of edited.mode_param) assert.equal(JSON.parse(params).if_v1.length, 0);
  const createRule = (type,source,dest) => request('/rewriter-0-' + type,
    new URLSearchParams({ id:'new',type,mode_source:source,addr_out:dest,...(type === 9 ? { mehod:1 } : {}) }).toString());
  assert.ok((await createRule(2,'lgpio.1','')).msg);
  assert.ok((await createRule(1,'lrewriter-0-2:id=5','lgpio.4')).msg);
  assert.ok((await createRule(1,'lgpio.1','lgpio.4')).err);
  assert.ok((await request('/rewriter-0-2','id=5&type=2&mode_source=lrewriter-0-1%3Aid%3D6')).err);
  const chain = await request('/rewriter-0');
  assert.ok(api.portCatalog([], [chain]).some(p => p.code === 'rewriter-0-2:id=5' && p.name.includes('Inversion')));
  assert.equal(JSON.parse(chain.mode_param[5]).publish_value, 1);
  form = await open('termost');
  const busy = new URLSearchParams(api.serialize_form(form));
  busy.set('output','1946222599');
  assert.match((await request('/termost',busy.toString())).err, /ReSender/);
  const operands = new URLSearchParams({id:5,type:2,mode_source:'lgpio.1','if_v1[]':'lgpio.1','if_mode[]':'=','if_v2[]':'0'});
  assert.ok((await request('/rewriter-0-2', operands.toString())).msg);
  operands.set('if_v2[]','lgpio.4');
  assert.ok((await request('/rewriter-0-2', operands.toString())).msg);
  assert.equal(JSON.parse((await request('/rewriter-0')).mode_param[5]).if_v2[0], 'lgpio.4');
  assert.equal(chain.mode[5], 'lgpio.1');
  assert.equal(chain.mode[6], 'lrewriter-0-2:id=5');
  assert.ok(api.portCatalog([], [chain]).some(p => p.code === 'rewriter-0-2:id=5' && p.name.includes('Inversion')));
  assert.equal(JSON.parse(chain.mode_param[5]).addr_out, 'lrewriter-0-2:id=5');
  assert.equal(JSON.parse(chain.mode_param[5]).addr_out, chain.mode[6]);
  assert.equal(JSON.parse(chain.mode_param[6]).addr_out, 'lgpio.4');
  for (let type = 1; type <= 16; type++) {
    const path = '/rewriter-0-' + type;
    const draft = await request(path + '?id=new');
    const schema = await request('/pages' + path + '.json');
    const rule = api.render_form(path.slice(1),schema,draft,path);
    const plain = api.render_form(path.slice(1),{...schema,sections:undefined},draft,path);
    const params = form => [...new URLSearchParams(api.serialize_form(form))].sort((a,b) => a[0].localeCompare(b[0]));
    assert.deepEqual(params(rule),params(plain),'Rule ' + type);
    const id = type + 6;
    const key = 'lrewriter-0-' + type + ':id=' + id;
    const address = [9,10].includes(type) ? key + '.val' : key;
    assert.equal(rule.querySelector('[data-port=addr_out]').value,address);
    assert.ok((await createRule(type,'lgpio.1',address)).msg);
    const savedRule = await hydrate(schema,path + '?id=' + id);
    assert.equal(savedRule.addr_out,address);
    assert.ok(!savedRule.ports.some(p => p.key === address));
    const catalog = api.portCatalog([], [await request('/rewriter-0')]);
    assert.equal(catalog.filter(p => p.key === address).length,1);
    if (type === 10) {
      assert.equal(savedRule.out_left,key + '.left');
      assert.equal(savedRule.out_right,key + '.right');
    }
  }
  const rows = new URLSearchParams({id:15,type:9,mode_source:'lgpio.1'});
  for (const source of ['lgpio.1','lgpio.4','']) {
    rows.append('values[]',source);
    rows.append('values_out[]','');
  }
  assert.ok((await request('/rewriter-0-9',rows.toString())).msg);
  const channels = (await request('/rewriter-0-9?id=15')).values_out;
  assert.deepEqual(channels,['lrewriter-0-9:id=15.ch_0','lrewriter-0-9:id=15.ch_1']);
  assert.ok((await createRule(1,channels[1],'')).msg);
  rows.set('values[]','lgpio.1');
  rows.set('values_out[]','');
  assert.match((await request('/rewriter-0-9',rows.toString())).err,/используется/);
  const newRule = await hydrate(await request('/pages/rewriter-0-1.json'),'/rewriter-0-1?id=new');
  assert.ok(newRule.ports.some(p => p.key === channels[1]));
  const tableWithNewRow = await open('rewriter-0');
  const nextRow = (await request('/rewriter-0')).mode.length;
  const row = tableWithNewRow.querySelectorAll('tbody tr')[nextRow];
  edit(row.querySelector('[data-port=mode]'),'lgpio.1');
  edit(row.querySelector('[name=mode_type]'),'2');
  const paramsInput = row.querySelector('[name=mode_param]');
  edit(paramsInput,'{"addr_out":"lgpio.4"}');
  assert.match((await request('/rewriter-0',api.serialize_form(tableWithNewRow))).err,/используется/);
  assert.equal((await request('/rewriter-0')).mode.length,nextRow);
  edit(paramsInput,'');
  const appended = await request('/rewriter-0',api.serialize_form(tableWithNewRow));
  assert.equal(appended.mode.length,nextRow + 1);
  assert.equal(appended.mode_href[nextRow],'#rewriter-0-2:id=' + nextRow);
  assert.equal(JSON.parse(appended.mode_param[nextRow]).addr_out,'lrewriter-0-2:id=' + nextRow);
  assert.equal(countValues(),beforeIndex + 1);
  api.reset();
  const gpio = await request('/gpio');
  assert.ok(!('mqtt' in gpio || 'publish' in gpio));
  const old = await hydrate(termost);
  assert.equal(old.ports.find(p => p.code === 'gpio.4').kind,'command');
  const grid = await open('gpio');
  assert.equal(grid.querySelector('[update="gpio.4"]').value,'16');
  assert.equal(grid.querySelector('[update="gpio.2"]'),null);
  assert.equal(grid.querySelector('[name=role][value="2"]').checked,true);
  grid.querySelector('[name=role][value="16"]').checked = true;
  const gridBody = api.serialize_form(grid);
  assert.equal(gridBody,'id=gpio&role[]=2&role[]=16');
  assert.ok((await request('/gpio',gridBody)).msg);
  assert.deepEqual((await request('/gpio')).role,[2,16]);
  assert.equal((await hydrate(termost)).ports.find(p => p.code === 'gpio.4').kind,'event');
  assert.equal(countValues(),beforeIndex + 2);
  api.reset();
  console.log('Проверки штатных форм, таблиц, MQTT и ReSender прошли.');
}
test().catch(error => { console.error(error); process.exitCode = 1; });
