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
        if (this.method !== (path === '/status' || path.startsWith('/module_timing') ? 'POST' : 'GET') || body) writes.push(path);
        requests.push(path);
        if (mode === 'pending' && path === '/status' && w.location.hash === '#system') { held = this; return; }
        let status = 200, data = {};
        if (path === '/nav.json') data = [];
        else if (path === '/status') {
          data = { network: 'connected', mqtt: 'disabled', cpu_percent: [0, 27], internal_heap_total: 204800,
            internal_heap_free: 81920, loop_main_us: 0, reset_reason: '9', chip_model: '<img src=x>' };
          if (mode === 'storage') Object.assign(data, {
            processing_60s: [300000, 125, 4, 1], main_60s: [100, 50, 0, 0],
            ssid: 'private-test', mqtt_password: 'private-test', efuse_mac: 'private-test', mqtt: 'connected', mqtt_stats: [12, 0, 300, 0, 1, 2, 5, 7], internal_heap_largest: 20480,
            publication_queue_full: 2, socket_queue_full: 0, http_requests: 37, http_last_us: 1, http_peak_us: 50, mqtt_attempts: 3
          });
          if (mode === 'storage' || mode === 'boot') {
            data.storage = [4096, 512, 0, 0, null, 12, 0, ...Array.from({length:5}, () => Array(7).fill(0))];
            if (mode === 'storage') data.storage[8] = [3,1,44,1,1,1,2];
          }
          if (mode.startsWith('timing')) data.module_timing = true;
          if (mode === 'offline') status = 0;
          if (mode === 'empty') data = {};
          if (mode === 'long') data.chip_model = 'A'.repeat(256);
          if (mode === 'single') data.cpu_percent = [null];
          if (mode === 'storage') data.boot_stage = 11;
          if (mode === 'boot') data.boot_stage = 0;
          if (mode === 'finished') data.boot_stage = 15;
          if (mode === 'future') data.boot_stage = 16;
          if (mode === 'invalid') data.boot_stage = '11';
          if (mode === 'low') status = 503;
          if (mode === 'legacy') data = { network: 'connected', heap: '8192' };
          if (mode === 'bad') data = { message: 'Unauthorized' };
        } else if (path.startsWith('/module_timing')) {
          data = { state: 'idle', remaining_ms: 0, rows: [] };
          if (path.endsWith('=start')) data = { state: 'running', remaining_ms: 30000, rows: [] };
          if (path.endsWith('=stop')) data = { state: 'done', remaining_ms: 0,
            rows: [{ module: '<img src=x>', hook: 'loopFast', count: 11, avg_us: 23, max_us: 98 }] };
          if (mode === 'timingFail') status = 503;
        } else if (path === '/info') {
          data = { chip_id: 'private-test', mac: 'private-test', version: '3.9.0', dma_heap_free: 24000, dma_heap_largest: 12000, loop_core0_stack_min: 0 };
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
  assert.doesNotMatch(text(), /Отметка прошлой загрузки/);
  assert.equal(page().querySelector('img'), null);
  await tick('normal');
  await tick('normal');
  assert.equal(requests.filter(x => x === '/info').length, 1);
  await tick('normal');
  assert.equal(requests.filter(x => x === '/info').length, 2);
  assert.doesNotMatch(text(), /за прошлые 60 с/);
  await tick('storage');
  assert.match(text(), /RAM · индекс фрагментации75 %/);
  assert.match(text(), /Отправлено12.*Получено0.*Передано данных300 Б.*Ошибки публикации1.*OpenTherm HA7/);
  const beforeExport = requests.length;
  let downloaded, revoked, file;
  window.URL.createObjectURL = blob => {
    file = blob;
    assert.equal(blob.type, 'application/json');
    return 'blob:test';
  };
  window.URL.revokeObjectURL = url => { revoked = url; };
  window.HTMLAnchorElement.prototype.click = function() { downloaded = this.download; };
  page().querySelector('[data-id="export"]').click();
  assert.equal(downloaded, 'my-home-system.json');
  await waitFor(() => revoked === 'blob:test');
  async function readSnapshot() {
    const reader = new window.FileReader();
    return new Promise((resolve, reject) => {
      reader.onload = () => resolve(JSON.parse(reader.result));
      reader.onerror = reject;
      reader.readAsText(file);
    });
  }
  const snapshot = await readSnapshot();
  assert.equal(snapshot.info.loop_core0_stack_min, 0);
  assert.equal(snapshot.status.storage.bytes, 44);
  assert.equal(snapshot.status.storage.errors, 1);
  assert.equal(snapshot.status.network, 'connected');
  assert.equal(snapshot.status.mqtt, 'connected');
  assert.equal(snapshot.status.mqtt_attempts, 3);
  assert.deepEqual(snapshot.status.processing_60s, [300000, 125, 4, 1]);
  assert.doesNotMatch(JSON.stringify(snapshot), /private-test|<img|ssid|chip_id|efuse_mac|mqtt_password/);
  assert.equal(requests.length, beforeExport);
  assert.match(text(), /Обработка за прошлые 60 с.*300 000 мкс.*125 мкс.*4 \/ 1/);
  assert.match(text(), /Запросы через HTTP_route с запуска37.*Досрочные отправки при полной очереди2.*Переполнения очереди WebSocket0.*Попытки подключения MQTT3/);
  assert.match(text(), /Отметка прошлой загрузкиИнициализация сети/);
  assert.match(text(), /3 584 Б.*1 \/ 44 Б.*охват 12 с.*1 \/ 1.*Отопление.*короткие 1/);
  await tick('boot');
  assert.match(text(), /Отметка прошлой загрузкиЭтап неизвестен/);
  assert.match(text(), /0 \/ 0 Б.*Ещё не было/);
  await tick('finished');
  assert.match(text(), /Отметка прошлой загрузкиЗагрузка завершена/);
  await tick('future');
  assert.match(text(), /Отметка прошлой загрузкиЭтап неизвестен/);
  await tick('invalid');
  assert.doesNotMatch(text(), /Отметка прошлой загрузки/);
  await tick('long');
  assert.ok(text().includes('A'.repeat(256)));
  await tick('empty');
  assert.match(text(), /Неверный ответ/);
  await tick('single');
  assert.match(text(), /CPU 0Нет данных.*CPU 1Нет данных/);
  await tick('offline');
  assert.equal(page().querySelector('[data-id="export"]').disabled, true);
  assert.match(text(), /устарели/);
  assert.doesNotMatch(text(), /80 КиБ/);
  await tick('low');
  const beforePartial = requests.length;
  page().querySelector('[data-id="export"]').click();
  const partial = await readSnapshot();
  assert.equal(partial.info.dma_heap_free, 1536);
  assert.equal(partial.status, undefined);
  assert.equal(requests.length, beforePartial);
  assert.match(text(), /503.*Мало памяти.*1 536 Б/);
  await tick('legacy', 15000);
  assert.equal(page().querySelector('[data-id="mqtt-panel"]').hidden, true);
  assert.doesNotMatch(text(), /Отметка прошлой загрузки/);
  assert.match(text(), /3.8.7.*не передаёт загрузку CPU.*8 192 Б/);
  assert.doesNotMatch(text(), /Мало памяти|0 %/);
  assert.match(text(), /Статистика записиНет данных/);
  await tick('bad');
  assert.match(text(), /Неверный ответ/);
  await tick('normal');
  assert.match(text(), /0 %.*27 %.*80 КиБ/);
  assert.ok(!requests.some(x => x.startsWith('/module_timing')));
  await tick('timing');
  const timing = name => page().querySelector('[data-timing="' + name + '"]');
  await waitFor(() => timing('start') && !timing('start').disabled);
  const click = async name => {
    const n = requests.length;
    timing(name).click();
    await waitFor(() => requests.length > n);
    assert.equal(requests[n], '/module_timing' + (name === 'refresh' ? '' : '?action=' + name));
    await Promise.resolve();
  };
  await click('start');
  await waitFor(() => !timing('stop').disabled);
  await click('stop');
  await waitFor(() => text().includes('loopFast'));
  assert.match(text(), /98/);
  assert.equal(page().querySelector('img'), null);
  await click('clear');
  await waitFor(() => !text().includes('loopFast'));
  mode = 'timingFail';
  await click('refresh');
  await tick('legacy');
  assert.ok(!timing('start'));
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
