// Node 22.13+ and jsdom. Exercise production controls without a build or a device.
const assert = require('node:assert/strict');
const { JSDOM } = require('jsdom');
const { window } = new JSDOM('<main></main>', { url:'http://example.invalid/' });
const { document } = window;
Object.assign(window, { innerWidth:1366, innerHeight:768 });
for (const key of ['window','document','localStorage','location','Event','Option']) global[key] = window[key];
process.env.NODE_ENV = 'production';
global.require = require('node:module').createRequire(require.resolve('../src/randers/editor.js'));
const { openEditor } = require('../src/randers/editor.js');
const group = { id:'rewriter-2', mode:['la'], mode_type:[1], mode_param:['{"addr_out":"lb"}'] };
const original = JSON.stringify([{addr:'la',type:1,param:group.mode_param[0]}]);
let raw = original, posts = 0, dialogs = 0;
global.confirm = () => { dialogs++; return false; };
global.fetch = async (url, options) => {
  const path = '/rewriter-2';
  if (url === path + '?editor=1') return new Response('RS1\n' + raw);
  assert.equal(url,path);
  if (options.method === 'POST') {
    posts++;
    assert.equal(options.body.get('editor_before'),raw);
    raw = options.body.get('editor_after');
    return new Response('RS1\n' + raw);
  }
  const rows = JSON.parse(raw);
  return Response.json({ id:group.id, mode:rows.map(r=>r.addr), mode_type:rows.map(r=>r.type), mode_param:rows.map(r=>r.param) });
};
const find = selector => document.querySelector(selector);
function button(text) {
  const item = [...document.querySelectorAll('button')].find(el => el.textContent === text);
  assert.ok(item,text + ' ' + find('output').textContent);
  return item;
}
async function preview() {
  await button('Проверить').onclick();
  button('Записать на ESP').click();
  assert.match(find('.confirmation').textContent,/Записать изменения rewriter-2 на ESP/);
  return button('Подтвердить запись');
}
const tick = () => new Promise(resolve => setImmediate(resolve));
async function test() {
  openEditor(find('main'),{rules:[group]},()=>{},null,()=>{}, { selected:'r:rewriter-2-1:id=0' },'remove');
  let old = await preview();
  button('Отмена').click();
  old.click();
  assert.ok(!find('.confirmation'));
  old = await preview();
  button('Отменить').click();
  old.click();
  button('Повторить').click();
  old = await preview();
  button('Параметры').click();
  button('Параметры').click();
  old.click();
  old = await preview();
  await button('Проверить').onclick();
  old.click();
  const submit = await preview();
  submit.dispatchEvent(new window.MouseEvent('click',{detail:2}));
  assert.equal(posts,0);
  submit.click();
  submit.click();
  await tick();
  assert.equal(posts,1);
  assert.equal(raw,'[]');
  assert.match(find('output').textContent,/Сохранено и проверено.*Проверить.*Вернуть предыдущую копию/);
  await button('Проверить').onclick();
  button('Вернуть предыдущую копию').click();
  assert.match(find('.confirmation').textContent,/Вернуть предыдущую копию rewriter-2 на ESP/);
  const stale = button('Подтвердить откат');
  find('.automation-editor').dispatchEvent(new window.KeyboardEvent('keydown',{key:'Escape'}));
  stale.click();
  assert.equal(posts,1);
  button('Вернуть предыдущую копию').click();
  button('Подтвердить откат').click();
  await tick();
  assert.equal(posts,2);
  assert.equal(raw,original);
  assert.match(find('output').textContent,/Копия восстановлена/);
  button('Завершить').click();
  let editor;
  function canvas(element, diagrams, signals, routes, rules, filter, view) {
    editor = view.editor;
    editor.select(diagrams.at(-1));
  }
  function setOutput() {
    const output = find('.inspector [name=addr_out]');
    output.value = 'lc';
    output.dispatchEvent(new window.Event('input',{bubbles:true}));
    button('Применить к копии').click();
  }
  openEditor(find('main'),{rules:[group]},canvas,null,()=>{}, { selected:'r:rewriter-2-1:id=0' },'inspect');
  setOutput();
  (await preview()).click();
  await tick();
  // Recreating the same rule produces two history entries but no config changes.
  editor.remove('r:rewriter-2-1:id=0');
  button('+ Передача').click();
  find('.inspector [name=mode]').value = 'la';
  setOutput();
  await button('Проверить').onclick();
  assert.match(find('output').textContent,/Без изменений/);
  assert.match(find('.inspector strong').textContent,/Изменено правил · 2/);
  assert.ok(!find('.inspector').textContent.includes('Записать на ESP'));
  button('Вернуть предыдущую копию').click();
  const abandoned = button('Подтвердить откат');
  assert.equal(find('.automation-editor').leave(),true);
  abandoned.click();
  assert.equal(posts,3);
  openEditor(find('main'),{rules:[group]},canvas,null,()=>{}, { selected:'r:rewriter-2-1:id=0' },'inspect');
  button('+ Импульс').click();
  const field = name => find('.inspector [name=' + name + ']');
  function operation(value) {
    field('operation').value = value;
    field('operation').dispatchEvent(new window.Event('change',{bubbles:true}));
  }
  field('mode').value = 'lheat';
  assert.equal(find('.inspector .fixed-output').textContent,'lrewriter-2-15:id=1');
  field('addr_out').value = 'lgpio.8';
  field('interval_ms').value = '';
  assert.equal(field('interval_ms').checkValidity(),false);
  operation(0);
  assert.equal(field('interval_ms').disabled,true);
  assert.equal(field('low').disabled,false);
  field('low').value = '';
  field('high').value = '20';
  operation(4);
  assert.ok(find('.inspector form').checkValidity());
  for (const key of ['interval_ms','low','high']) {
    assert.equal(field(key).disabled,true);
    assert.equal(field(key).parentNode.hidden,true);
  }
  button('Применить к копии').click();
  assert.equal(field('operation').value,'4');
  assert.equal(field('interval_ms').value,'1000');
  assert.equal(field('low').value,'0');
  assert.equal(field('high').value,'1');
  operation(3);
  field('interval_ms').value='0';
  assert.ok(find('.inspector form').checkValidity());
  assert.equal(field('interval_ms').disabled,false);
  button('Сбросить поля').click();
  await button('Проверить').onclick();
  assert.match(find('.inspector p').textContent,/lheat → Передний фронт → lrewriter-2-15:id=1, lgpio\.8/);
  const details = find('.inspector details');
  assert.equal(details.open,false);
  assert.equal(details.querySelector('summary').textContent,'Технические детали');
  details.querySelector('summary').click();
  assert.equal(details.open,true);
  assert.match(details.querySelector('pre').textContent,/interval_ms/);
  assert.equal(dialogs,0);
  console.log('Production editor confirmation OK: cancel, stale preview, double click, save and rollback');
}
test().catch(error => { console.error(error); process.exitCode = 1; }).finally(() => window.close());
