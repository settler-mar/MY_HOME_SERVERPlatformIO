// Run after npm run build with Node 18+ and jsdom. No network access.
const assert = require('node:assert/strict');
const { readFileSync } = require('node:fs');
const { JSDOM, ResourceLoader } = require('jsdom');
const read = path => readFileSync(__dirname + '/../' + path);
const requests = [];
const writes = [];
let socket;
let failure = '';
class Assets extends ResourceLoader {
  fetch(url) {
    const { pathname } = new URL(url);
    assert.ok(['/main.js', '/editor.chunk.js', '/signals.chunk.js', '/ha_discovery.chunk.js', '/style.css'].includes(pathname));
    return Promise.resolve(read('dist' + pathname));
  }
}
const dom = new JSDOM(read('public/index.html'), {
  url: 'http://localhost/#signals', runScripts: 'dangerously', resources: new Assets(),
  beforeParse(window) {
    window.HTMLDialogElement.prototype.showModal = function () { this.open = true; };
    window.HTMLDialogElement.prototype.close = function () { this.open = false; this.onclose?.(); };
    window.HTMLElement.prototype.scrollIntoView = () => {};
    window.HTMLCanvasElement.prototype.getContext = () => null;
    window.WebSocket = class { static OPEN = 1; readyState = 1; constructor() { socket = this; } send(data) { writes.push(data); } };
    window.XMLHttpRequest = class {
      open(method, path) { this.method = method; this.path = path; }
      setRequestHeader() {}
      send(body) {
        const path = this.path;
        if (this.method !== (path === '/status' ? 'POST' : 'GET') || body) writes.push(path);
        requests.push(path);
        const status = path === failure ? 503 : 200;
        const text = status !== 200 ? '' : path === '/status' ? '{"mqtt":"disabled"}' :
          read('public' + path).toString();
        let responseText = text;
        if (failure === 'broken rule' && path === '/rewriter-0') {
          const block = JSON.parse(text);
          block.mode_param[1] = '{';
          responseText = JSON.stringify(block);
        }
        if (failure === 'chain' && path === '/rewriter-0') {
          const mode = Array.from({ length: 1000 }, (_, i) => 'lx' + i);
          responseText = JSON.stringify({
            id: 'rewriter-0', mode, mode_type: mode.map(() => 1),
            mode_param: mode.map((_, i) => i === 999 ? {} : { addr_out: 'lx' + (i + 1) })
          });
        }
        if (failure === 'large' && path === '/rewriter-0') {
          const mode = Array.from({ length: 1000 }, (_, i) => 'linput' + i);
          mode[0] = 'l<img src=x>';
          responseText = JSON.stringify({
            id: 'rewriter-0', mode, mode_type: mode.map((_, i) => i === 1 ? 999 : 1),
            mode_param: mode.map((value, i) => ({ addr_out: i === 2 ? value : 'lshared' }))
          });
        }
        window.setTimeout(() => {
          Object.assign(this, { readyState: 4, status, responseText });
          this.onreadystatechange();
        }, 0);
      }
    };
  }
});
const { window } = dom;
const find = selector => window.document.querySelector(selector);
const all = selector => Array.from(window.document.querySelectorAll(selector));
async function until(condition) {
  for (let i = 0; i < 200; i++) {
    if (condition()) return;
    await new Promise(resolve => setTimeout(resolve, 10));
  }
  throw Error('Timeout: ' + condition + ' ' + find('section.show .content')?.textContent.slice(0, 150));
}
async function run() {
  await until(() => find('#signals article'));
  assert.equal(all('#menu a[href="#signals"]').length, 1);
  const input = find('#signals input');
  function search(value) {
    input.value = value;
    input.dispatchEvent(new window.Event('input'));
  }
  search('Voltage');
  for (const address of ['ltac.1.v', 'ltac.2.v']) assert.ok(all('article b').some(el => el.textContent === address));
  const flow = () => {
    for (const code of ['tac.1.v', 'tac.2.v']) socket.onmessage({ data: code + '#0' });
  };
  const before = requests.length;
  flow();
  const chart = '#signals .signal-chart';
  const click = text => all(chart + ' button').find(el => el.textContent === text).click();
  for (let i = 0; i < 20; i++) {
    find('#signals article button').click();
    flow();
    assert.match(find(chart + ' .tracks span').textContent, /^0 /);
    click('Закрыть график');
    assert.equal(find(chart + ' canvas'), null);
  }
  assert.equal(requests.length, before);
  search('lanalog-34');
  all('article button').find(el => el.textContent === 'lrewriter-0-11:id=0').click();
  assert.equal(all('article').length, 1);
  assert.ok(find('article').textContent.includes('ltds_in'));
  assert.match(find('.catalog p').textContent, /MQTT отключён/);
  failure = 'broken rule';
  find('.tools button').click();
  await until(() => find('.catalog p').textContent.includes('ошибка в правиле 1'));
  assert.ok(find('.results').textContent.includes('rewriter-0-12:id=2 · temp_addr'));
  assert.ok(!find('.results').textContent.includes('rewriter-0-12:id=1 · temp_addr'));
  failure = '/rewriter-0';
  find('.tools button').click();
  await until(() => find('.catalog p').textContent.includes('503'));
  assert.ok(find('article'));
  failure = '/values';
  find('.tools button').click();
  await until(() => find('.catalog p').textContent.includes('/values'));
  assert.equal(all('article').length, 0);
  failure = '';
  find('.tools button').click();
  await until(() => find('article'));
  window.location.hash = 'ha_discovery';
  await until(() => find('#ha_discovery .pub-row') && requests.at(-1) === '/values');
  assert.equal(all('#signals article').length, 0);
  const publications = JSON.parse(read('public/ha_discovery')).publications;
  for (const pub of publications)
    assert.ok(all('.pub-row input, .pub-row select').some(el => el.value === pub.code), pub.code);
  find('#menu a[href="#signals"]').click();
  await until(() => find('#signals article'));
  assert.equal(all('#signals .catalog').length, 1);
  find('#menu a[href="#diagrams"]').click();
  const cards = () => all('#diagrams article');
  await until(() => cards().length === 5);
  assert.match(cards()[0].textContent, /lanalog-34/);
  assert.match(cards()[4].textContent, /lcounter_out_clean/);
  all('#diagrams article button').find(el => el.textContent.startsWith('lrewriter-0-11:id=0') &&
    el.firstChild.textContent === 'lrewriter-0-11:id=0').click();
  assert.equal(cards().length, 4);
  const refresh = find('#diagrams .tools button');
  refresh.click();
  await until(() => !refresh.disabled);
  assert.equal(cards().length, 4);
  const query = find('#diagrams input');
  query.value = '';
  query.dispatchEvent(new window.Event('input'));
  failure = 'broken rule';
  refresh.click();
  await until(() => cards().length === 4);
  assert.match(cards()[1].textContent, /id=2/);
  assert.ok(!all('.views button').some(b => b.textContent === 'Редактор'));
  failure = 'large';
  refresh.click();
  await until(() => cards().length === 20);
  assert.equal(find('#diagrams img'), null);
  find('#diagrams .results .tools button').click();
  assert.match(cards()[0].textContent, /id=20/);
  find('#diagrams .results .tools button').click();
  assert.match(cards()[0].textContent, /id=0/);
  const filter = find('#diagrams select');
  for (const [value, match] of [['unknown', /Неизвестный блок/], ['feedback', /Обратная связь/]]) {
    filter.value = value;
    filter.dispatchEvent(new window.Event('change'));
    assert.equal(cards().length, 1);
    assert.match(cards()[0].textContent, match);
  }
  filter.value = '';
  const action = name => all('#diagrams button').find(el => el.textContent === name).click();
  failure = '';
  refresh.click();
  await until(() => !refresh.disabled);
  const initialReads = requests.length;
  action('Схема');
  const dialog = '.automation-editor';
  assert.equal(find('dialog.automation-editor'), null);
  const processors = () => all('.world .processor');
  find('.wire-hit').dispatchEvent(new window.MouseEvent('click'));
  action('Удалить связь');
  await until(() => find(dialog));
  assert.equal(find('.inspector [name=mode]').value, '');
  action('Отменить');
  assert.equal(find('.inspector [name=mode]').value, 'lanalog-34');
  action('Завершить');
  processors()[0].click();
  action('Удалить блок');
  await until(() => processors().length === 4);
  action('Отменить');
  assert.equal(processors().length, 5);
  action('Завершить');
  processors()[0].click();
  action('Изменить');
  await until(() => find('.signal-picker'));
  const picker = find('.signal-picker');
  picker.open = true;
  const term = picker.querySelector('input');
  term.value = 'tac11xx in.text voltage';
  term.dispatchEvent(new window.Event('input', { bubbles:true }));
  assert.equal(picker.querySelectorAll('button').length, 2);
  assert.equal(find('.inspector [name=mode]').value, 'lanalog-34');
  picker.querySelector('button').click();
  assert.equal(find('.inspector [name=mode]').value, 'ltac.1.v');
  action('Сбросить поля');
  action('Завершить');
  function drag(source, target, cancel = false) {
    const frame = find('.viewport');
    frame.setPointerCapture = () => {};
    window.document.elementFromPoint = () => target;
    frame.onpointerdown({isPrimary:true,target:source,clientX:0,clientY:0});
    frame.onpointermove({isPrimary:true,buttons:1,clientX:80,clientY:10});
    assert.ok(find('.drag-wire'));
    frame.onpointerup({type:cancel ? 'pointercancel' : 'pointerup'});
    assert.equal(find('.drag-wire'), null);
  }
  drag(find('.outputs'), processors()[2].querySelector('.inputs'), true);
  assert.equal(find(dialog), null);
  drag(find('.outputs'), processors()[2].querySelector('.inputs'));
  await until(() => find(dialog));
  assert.equal(find('.inspector [name=mode]').value, 'lrewriter-0-11:id=0');
  action('Отменить');
  assert.equal(find('.inspector [name=mode]').value, 'lanalog-35');
  action('Завершить');
  for (let i = 0; i < 6; i++) {
    action('Добавить блок');
    await until(() => find(dialog + ' .processor'));
    assert.equal(all(dialog).length, 1);
    action('+ AND');
    assert.equal(all(dialog + ' .processor').length, 6);
    if (!i) {
      drag(find('.signal'), find('[data-field=input2]'));
      assert.equal(find('.inspector [name=input2]').value, 'lanalog-34');
      assert.equal(find('.inspector [name=mode]').value, '');
      action('Отменить');
    }
    const set = (name, value) => {
      const field = find(dialog + ' [name=' + name + ']');
      field.value = value;
      field.dispatchEvent(new window.Event('input', { bubbles:true }));
    };
    set('mode','lsource');
    set('input2','lsecond');
    set('addr_out','lsecond');
    action('Применить к копии');
    action('Проверить');
    assert.match(find(dialog + ' .inspector').textContent, /Цикл/);
    assert.doesNotMatch(find(dialog).textContent, /Записать на стенде|Сценарий и журнал/);
    action('Отменить');
    action('Отменить');
    assert.equal(all(dialog + ' .processor').length, 5);
    action('Завершить');
    assert.equal(find(dialog), null);
  }
  assert.equal(requests.length, initialReads);
  assert.deepEqual(writes, []);
  action('Схема');
  find('[data-node="r:rewriter-0-9:id=4"]').click();
  action('Настроить');
  const channel = find('dialog [name="values_out[]"]');
  const fixed = channel.closest('label').querySelector('.fixed-output');
  assert.equal(fixed.textContent,'lrewriter-0-9:id=4.ch_0');
  assert.equal(channel.value,'lcounter_k');
  channel.value = '';
  channel.dispatchEvent(new window.Event('input', { bubbles: true }));
  assert.equal(channel.checkValidity(), true);
  action('Проверить изменения');
  assert.match(find('dialog output').textContent, /"lcounter_k" → "lrewriter-0-9:id=4\.ch_0"/);
  find('dialog form button[type=button]').click();
  assert.equal(fixed.textContent,'lrewriter-0-9:id=4.ch_0');
  find('dialog [name="values[]"]').value = '';
  channel.dispatchEvent(new window.Event('input', { bubbles: true }));
  action('Проверить изменения');
  assert.match(find('dialog output').textContent, /Укажите адрес/);
  action('Отменить изменения');
  action('Карточки');
  failure = 'chain';
  refresh.click();
  await until(() => !refresh.disabled);
  const focus = value => {
    query.value = value;
    query.dispatchEvent(new window.Event('input'));
  };
  const selected = () => find('.world [aria-pressed=true]').dataset.node;
  action('Схема');
  find('.wire-hit').dispatchEvent(new window.MouseEvent('click'));
  assert.equal(find('.wire.chosen').dataset.from, 's:lx0');
  action('К получателю');
  assert.equal(selected(), 'r:rewriter-0-1:id=0');
  action('Настроить');
  assert.equal(find('dialog [name=addr_out]').value, 'lx1');
  action('Закрыть');
  assert.equal(find('dialog'), null);
  const pages = find('[aria-label="Страница схемы"]');
  pages.value = '994';
  pages.dispatchEvent(new window.Event('change'));
  assert.equal(processors().length, 6);
  assert.equal(processors()[5].dataset.node, 'r:rewriter-0-1:id=999');
  focus('lx20');
  assert.equal(selected(), 's:lx20');
  for (const id of ['s:lx19', 'r:rewriter-0-1:id=19', 's:lx20', 'r:rewriter-0-1:id=20', 's:lx21'])
    assert.ok(find('.linked[data-node="' + id + '"]'), id);
  // У каждого правила есть вход и постоянный выход. У 999 правил есть дополнительный маршрут.
  assert.equal(all('.world svg > path').length, 7 * 3);
  action('Раскрыть · скрыто связей ' + (2999 - 7 * 3));
  assert.equal(all('.world svg > path').length, 27 * 3);
  action('+');
  const position = find('.world').style.transform;
  const reads = requests.length;
  action('График');
  assert.match(find('#diagrams .signal-chart .tracks').textContent, /lx20/);
  action('Закрыть график');
  assert.equal(selected(), 's:lx20');
  assert.equal(find('.world').style.transform, position);
  assert.equal(requests.length, reads);
  action('Свойства');
  assert.ok(find('.properties').textContent.includes('id=20'));
  action('Назад');
  action('Карточки');
  action('Схема');
  assert.equal(find('.world').style.transform, position);
  assert.equal(selected(), 's:lx20');
  assert.equal(query.value, 'lx20');
  focus('lx998');
  assert.ok(find('.linked[data-node="r:rewriter-0-1:id=999"]'));
  focus('rewriter-0-1:id=999');
  assert.equal(selected(), 'r:rewriter-0-1:id=999');
  failure = '/values';
  refresh.click();
  await until(() => find('#diagrams p').textContent.includes('503'));
  assert.equal(cards().length, 0);
  assert.deepEqual(writes, []);
  assert.ok(requests.every(path => ['/nav.json', '/base_types', '/status', '/values', '/rewriter-0',
    '/rewriter-0-9?id=4&pause_status=1', '/rewriter-0-1?id=0&pause_status=1',
    '/pages/ha_discovery.json', '/nav_config.json', '/ha_discovery'].includes(path)));
  console.log('Catalog, diagrams and HA Discovery passed:', requests.length, 'read requests, no writes');
}
run().catch(error => { console.error(error); process.exitCode = 1; }).finally(() => window.close());
