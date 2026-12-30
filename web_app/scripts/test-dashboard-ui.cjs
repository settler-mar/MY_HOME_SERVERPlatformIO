// Run after npm run build. All HTTP and WebSocket traffic stays in memory.
const assert = require('node:assert/strict');
const { readFileSync } = require('node:fs');
const { JSDOM, ResourceLoader } = require('jsdom');
const read = path => readFileSync(__dirname + '/../' + path, 'utf8');
const commands = [], errors = [], timers = new Set(), assets = [];
let menuRequest;
let socket, pending, hold = false;
const relay = { type: 'out.didgi', code: 'demo.relay', title: 'Реле', val: 0 };
const original = [relay, ...JSON.parse(read('public/values'))];
let values = original;
class Assets extends ResourceLoader {
  fetch(url) {
    const path = new URL(url).pathname;
    assets.push(path);
    return Promise.resolve(Buffer.from(read('dist' + path)));
  }
}
const { window } = new JSDOM(read('public/index.html'), {
  url: 'http://demo.test/#main', runScripts: 'dangerously', resources: new Assets(),
  beforeParse(w) {
    const later = w.setTimeout.bind(w), cancel = w.clearTimeout.bind(w);
    w.setTimeout = (fn, ms) => {
      const id = later(fn, ms);
      if (ms >= 10000) timers.add(id);
      return id;
    };
    w.clearTimeout = id => { timers.delete(id); cancel(id); };
    w.addEventListener('error', e => errors.push(e.message));
    w.WebSocket = class {
      static OPEN = 1;
      constructor() { socket = this; this.readyState = 1; }
      send(data) { commands.push(data); }
      close() { this.readyState = 3; }
    };
    w.XMLHttpRequest = class {
      open(method, path) { assert.equal(method, path === '/status' ? 'POST' : 'GET'); this.path = path; }
      setRequestHeader() {}
      abort() { this.aborted = true; }
      send(body) {
        assert.equal(body, '');
        if (this.path === '/values' && hold) { pending = this; return; }
        if (this.path === '/nav.json') { menuRequest = this; return; }
        const fixtures = {
          '/base_types': '{}', '/pages/static.json': '{"type":"group","data":[]}',
          '/status': '{"network":"connected","mqtt":"disabled","cpu_percent":[0,27],"internal_heap_free":81920}',
          '/values': JSON.stringify(values)
        };
        const text = fixtures[this.path] ?? read('public' + this.path);
        w.setTimeout(() => this.reply(text), 0);
      }
      reply(text, status = 200) {
        Object.assign(this, { readyState: 4, status, responseText: text });
        this.onreadystatechange();
      }
    };
  }
});
const doc = window.document;
const get = selector => doc.querySelector(selector);
const cards = () => [...doc.querySelectorAll('.grid_wrap > .grid_item')];
async function wait(fn) {
  for (let i = 0; i < 100; i++) {
    if (fn()) return;
    await new Promise(resolve => setTimeout(resolve, 10));
  }
  assert.fail(String(fn) + ' ' + errors.join(','));
}
async function test() {
  await wait(() => timers.size && get('.grid_item--tpl table'));
  const root = doc.documentElement;
  const width = get('header #page-width');
  const screen = get('header #page-screen');
  const menu = get('header #page-menu');
  const expanded = () => menu.getAttribute('aria-expanded');
  assert.equal(menu.nextElementSibling, get('#menu'));
  assert.equal(menu.getAttribute('aria-controls'), 'menu');
  assert.equal(expanded(), 'false');
  menu.click();
  assert.equal(expanded(), 'true');
  menu.click();
  assert.equal(expanded(), 'false');
  const wide = () => root.classList.contains('wide-page');
  assert.equal(wide(), false);
  const change = element => {
    Object.defineProperty(doc, 'fullscreenElement', {configurable:true, value:element});
    doc.dispatchEvent(new window.Event('fullscreenchange'));
  };
  root.requestFullscreen = async () => change(root);
  doc.exitFullscreen = async () => change(null);
  screen.click();
  assert.equal(screen.getAttribute('aria-pressed'), 'true');
  assert.equal(wide(), true);
  change(null);
  assert.equal(wide(), false);
  width.click();
  assert.equal(window.localStorage.getItem('my-home.wide'), '1');
  screen.click();
  screen.click();
  assert.equal(wide(), true);
  width.click();
  root.requestFullscreen = async () => { throw Error('not granted'); };
  screen.click();
  await wait(() => get('.wrapper.window-view'));
  assert.equal(wide(), true);
  menu.click();
  doc.dispatchEvent(new window.KeyboardEvent('keydown', {key:'Escape'}));
  assert.equal(expanded(), 'false');
  assert.equal(doc.activeElement, menu);
  assert.ok(get('.wrapper.window-view'));
  doc.dispatchEvent(new window.KeyboardEvent('keydown', {key:'Escape'}));
  assert.equal(get('.wrapper.window-view'), null);
  assert.equal(wide(), false);
  width.click();
  assert.equal(get('.dash-tabs a'), null);
  assert.equal(doc.querySelectorAll('#menu a[href="#system"]').length, 1);
  assert.equal(get('#menu a[href="#system"]').textContent, 'System');
  assert.ok(get('.dash-status a[href="#system"]'));
  menuRequest.reply(JSON.stringify([{ url: '/#status', title: 'status' }, { url: '/#system', title: 'System' }, {
    url: '/#config', title: 'Config', items: [{ url: '#rewriter-2', title: 'Rules' }]
  }]));
  assert.equal(doc.querySelectorAll('#menu a[href="#system"]').length, 1);
  assert.equal(get('#menu a[href="/#status"]'), null);
  assert.ok(get('#menu a[href="#diagrams"]'));
  menu.click();
  const nested = get('#menu a[href="#rewriter-2"]');
  nested.focus();
  assert.equal(expanded(), 'true');
  screen.focus();
  assert.equal(expanded(), 'false');
  menu.click();
  get('.dashboard').click();
  assert.equal(expanded(), 'false');
  menu.click();
  nested.addEventListener('click', event => event.preventDefault(), {once:true});
  nested.click();
  assert.equal(expanded(), 'false');
  assert.ok(get('.dash-tabs a[href="#diagrams"]'));
  assert.ok(get('.dash-status a[href="#system"]'));
  assert.equal(cards().length, original.length);
  assert.equal(doc.querySelectorAll('.dash-star').length, original.length);
  assert.deepEqual(cards().map(card => card.querySelector('.item_title').getAttribute('href')),
    original.map(item => item.href || null));
  assert.equal(original.flatMap(item => item.data || item).filter(x => x.type?.startsWith('out.')).length, 18);
  assert.match(get('.dash-status').textContent, /0 %.*27 %.*80 КиБ/);
  const input = get('.grid_wrap input');
  get('.dash-tabs button').click();
  assert.equal(get('.dash-empty').hidden, false);
  get('.dash-empty button').click();
  get('.dash-star').click();
  for (let i = 0; i < 3; i++) {
    get('.dash-tabs button').click();
    assert.equal(cards().filter(x => !x.hidden).length, 1);
    get('.dash-tabs button:nth-child(2)').click();
  }
  assert.equal(get('.grid_wrap input'), input);
  assert.deepEqual(commands, []);
  input.click();
  input.click();
  assert.deepEqual(commands, ['demo.relay#1', 'demo.relay#0']);
  socket.onclose();
  assert.equal(get('.grid_wrap').inert, true);
  input.click();
  hold = true;
  socket.readyState = 1;
  socket.onopen();
  socket.onclose();
  pending.reply(JSON.stringify(original));
  assert.equal(get('.grid_wrap').inert, true);
  const previous = pending;
  socket.readyState = 1;
  socket.onopen();
  assert.notEqual(previous, pending);
  pending.reply('', 503);
  assert.equal(get('.grid_wrap').inert, true);
  get('.dash-empty button').click();
  pending.reply(JSON.stringify([[relay, { type: 'in.digital', code: 'demo.online.0', val: 0, href: '/#gpio' },
    { type: 'in.analog', code: 'temp', val: '' }, { type: 'out.int', code: 'num', min: 0, max: 5, step: 1 }]]));
  assert.equal(get('.grid_wrap').inert, false);
  assert.equal(get('.dash-star').getAttribute('aria-pressed'), 'true');
  assert.equal(get('.dash-alerts a').hash, '#gpio');
  assert.equal(get('[update=temp]').textContent, '—');
  socket.onmessage({data: 'temp#0'});
  socket.onmessage({data: 'demo.online.0#255'});
  assert.equal(get('[update=temp]').textContent, '0');
  assert.equal(get('.dash-alerts').hidden, true);
  assert.equal(get('[type=number]').max, '5');
  assert.equal(cards()[1].querySelector('input').disabled, true);
  await wait(() => timers.size === 1);
  window.location.hash = '#static';
  await wait(() => !get('.dashboard'));
  assert.equal(get('header #page-width'), width);
  assert.equal(get('header #page-screen'), screen);
  assert.equal(wide(), true);
  assert.equal(timers.size, 0);
  socket.onmessage({data: 'temp#1'});
  assert.deepEqual(commands, ['demo.relay#1', 'demo.relay#0']);
  assert.deepEqual(errors, []);
  assert.ok(!assets.some(path => /signals|diagram|system/.test(path)));
  console.log('Главная страница. Карточек ' + original.length + ', выходов 18. Связь и повторная загрузка проверены.');
}
test().catch(error => { console.error(error); process.exitCode = 1; }).finally(() => window.close());
