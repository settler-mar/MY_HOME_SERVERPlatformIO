// Run after npm run build. The production SPA uses simulated XHR, WebSocket and time.
const assert = require('node:assert/strict');
const { readFileSync } = require('node:fs');
const { JSDOM, ResourceLoader } = require('jsdom');
const read = name => readFileSync(__dirname + '/../' + name);
const requests = [], errors = [], writes = [], timers = new Map();
let now = 100000, nextId = 0, mode = 'normal', held;
class Assets extends ResourceLoader {
  fetch(url) {
    const path = new URL(url).pathname;
    assert.ok(['/main.js', '/system.chunk.js', '/style.css'].includes(path));
    return Promise.resolve(read('dist' + path));
  }
}
const { window } = new JSDOM(read('public/index.html'), {
  url: 'http://localhost/#system', runScripts: 'dangerously', resources: new Assets(),
  beforeParse(w) {
    w.addEventListener('error', event => errors.push(event.message));
    const later = w.setTimeout.bind(w), cancel = w.clearTimeout.bind(w);
    w.setTimeout = (fn, ms) => {
      if (![5000, 15000].includes(ms)) return later(fn, ms);
      const id = 'poll' + ++nextId;
      timers.set(id, { fn, ms });
      return id;
    };
    w.clearTimeout = id => { if (!timers.delete(id)) cancel(id); };
    w.Date.now = () => now;
    w.HTMLCanvasElement.prototype.getContext = () => null;
    w.WebSocket = class { static OPEN = 1; readyState = 1; send(data) { writes.push(data); } };
    w.XMLHttpRequest = class {
      open(method, path) { this.method = method; this.path = path; }
      setRequestHeader() {}
      abort() { this.aborted = true; }
      send(body) {
        const path = this.path;
        if (this.method !== (path === '/status' ? 'POST' : 'GET') || body) writes.push(path);
        requests.push(path);
        if (mode === 'pending' && path === '/status' && w.location.hash === '#system') { held = this; return; }
        let status = 200, data = {};
        if (path === '/nav.json') data = [];
        else if (path === '/status') {
          data = { network: 'connected', mqtt: 'disabled', cpu_percent: [0, 27], internal_heap_total: 204800,
            internal_heap_free: 81920, loop_main_us: 0, reset_reason: '9', chip_model: '<img src=x>' };
          if (mode === 'storage' || mode === 'boot') {
            data.storage = [4096, 512, 0, 0, null, 12, 0, ...Array.from({length:5}, () => Array(7).fill(0))];
            if (mode === 'storage') data.storage[8] = [3,1,44,1,1,1,2];
          }
          if (mode === 'offline') status = 0;
          if (mode === 'empty') data = {};
          if (mode === 'long') data.chip_model = 'A'.repeat(256);
          if (mode === 'single') data.cpu_percent = [null];
          if (mode === 'low') status = 503;
          if (mode === 'legacy') data = { network: 'connected', heap: '8192' };
          if (mode === 'bad') data = { message: 'Unauthorized' };
        } else if (path === '/info') {
          data = { version: '3.9.0', dma_heap_free: 24000, dma_heap_largest: 12000, loop_core0_stack_min: 0 };
          if (mode === 'low') data = { http_low_memory: true, dma_heap_free: 1536, dma_heap_largest: 512 };
          if (mode === 'legacy') data = { version: '3.8.7' };
        } else if (path === '/pages/main.json') data = JSON.parse(read('public' + path));
        else if (path === '/pages/static.json') data = { type: 'group', data: [] };
        else if (path === '/values') data = [];
        else assert.equal(path, '/base_types');
        Object.assign(this, { readyState: 4, status, responseText: JSON.stringify(data) });
        this.onreadystatechange();
        if (!status) this.onerror();
      }
    };
  }
});
const page = () => window.document.querySelector('#system .content');
const text = () => page().textContent.replace(/\s+/g, ' ');
async function waitFor(condition) {
  for (let i = 0; i < 100; i++) {
    if (condition()) return;
    await new Promise(resolve => setTimeout(resolve, 10));
  }
  assert.fail(String(condition));
}
async function tick(scenario, delay = 5000) {
  mode = scenario;
  assert.equal(timers.size, 1);
  const [id, timer] = timers.entries().next().value;
  assert.equal(timer.ms, delay);
  timers.delete(id);
  now += delay;
  await timer.fn();
}
async function test() {
  await waitFor(() => timers.size === 1);
  assert.equal(window.document.querySelector('#menu a[href="#system"], #menu a[href="#diagrams"]'), null);
  assert.ok(window.document.querySelector('#menu a[href="#signals"]'));
  assert.deepEqual(requests.filter(x => ['/status', '/info'].includes(x)), ['/status', '/info']);
  assert.match(text(), /0 %.*27 %.*80 КиБ/);
  assert.match(text(), /0 мкс/);
  assert.match(text(), /Не обнаружена/);
  assert.match(text(), /Падение напряжения/);
  assert.equal(page().querySelector('img'), null);
  await tick('normal');
  await tick('normal');
  assert.equal(requests.filter(x => x === '/info').length, 1);
  await tick('normal');
  assert.equal(requests.filter(x => x === '/info').length, 2);
  await tick('storage');
  assert.match(text(), /3 584 Б.*1 \/ 44 Б.*охват 12 с.*1 \/ 1.*Отопление.*короткие 1/);
  await tick('boot');
  assert.match(text(), /0 \/ 0 Б.*Ещё не было/);
  await tick('long');
  assert.ok(text().includes('A'.repeat(256)));
  await tick('empty');
  assert.match(text(), /Неверный ответ/);
  await tick('single');
  assert.match(text(), /CPU 0Нет данных.*CPU 1Нет данных/);
  await tick('offline');
  assert.match(text(), /устарели/);
  assert.doesNotMatch(text(), /80 КиБ/);
  await tick('low');
  assert.match(text(), /503.*Мало памяти.*1 536 Б/);
  await tick('legacy', 15000);
  assert.match(text(), /3.8.7.*не передаёт загрузку CPU.*8 192 Б/);
  assert.doesNotMatch(text(), /Мало памяти|0 %/);
  assert.match(text(), /Статистика записиНет данных/);
  await tick('bad');
  assert.match(text(), /Неверный ответ/);
  await tick('normal');
  assert.match(text(), /0 %.*27 %.*80 КиБ/);
  for (let i = 0; i < 3; i++) {
    if (i === 2) {
      mode = 'pending';
      const [id, timer] = timers.entries().next().value;
      timers.delete(id);
      timer.fn();
    }
    window.location.hash = i === 1 ? '#static' : '#main';
    await waitFor(() => !page().children.length);
    assert.equal(timers.size, 0);
    if (held) {
      assert.equal(held.aborted, true);
      held.onerror();
      await Promise.resolve();
      assert.equal(timers.size, 0);
    }
    mode = 'normal';
    window.location.hash = i === 0 ? '#status' : '#system';
    await waitFor(() => timers.size === 1);
    assert.equal(page().querySelectorAll('canvas').length, 2);
  }
  assert.deepEqual(errors, []);
  assert.deepEqual(writes, []);
  console.log('System SPA: read-only, failure recovery, throttling, cleanup and reopen passed');
}
test().catch(error => { console.error(error); process.exitCode = 1; }).finally(() => window.close());
