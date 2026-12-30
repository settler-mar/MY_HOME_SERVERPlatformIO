// Run after npm run build. The production SPA uses simulated XHR, WebSocket and time.
const assert = require('node:assert/strict');
const { readFileSync } = require('node:fs');
const { JSDOM, ResourceLoader } = require('jsdom');
const read = name => readFileSync(__dirname + '/../' + name);
const requests = [], errors = [], writes = [], timers = new Map();
let now = 100000, nextId = 0, mode = 'normal', held, wsInstance;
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
    w.WebSocket = class { static OPEN = 1; readyState = 1; constructor() { wsInstance = this; } send(data) { writes.push(data); } };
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
          if (mode === 'hardware') Object.assign(data, {
            wifi_channel: 13, wifi_phy_mode: '802.11ax', wifi_phy_source: 'negotiated', wifi_ap_modes: '802.11b/g/n/ax',
            chip_model: 'ESP32', chip_cores: 2, cpu_freq_mhz: 240, flash_size_bytes: 4194304,
            sketch_size_bytes: 1048576, sketch_free_bytes: 1310720,
            ota_running_size_bytes: 1310720, ota_running_label: 'ota_0',
            ota_next_size_bytes: 1310720, ota_next_label: 'ota_1', sdk_version: 'v5.5.2-73-g123abcd'
          });
          if (mode === 'hardwareInvalid') Object.assign(data, {
            wifi_channel: 0, wifi_phy_mode: '<img src=x>',
            chip_model: 'ESP32', cpu_freq_mhz: 0, flash_size_bytes: '4194304',
            ota_running_size_bytes: 0, ota_next_size_bytes: '1310720', sdk_version: '<img src=x>'
          });
          if (mode === 'storage') Object.assign(data, {
            psram_total: 4194304, psram_free: 2097152, processing_60s: [300000, 125, 4, 1], main_60s: [100, 50, 0, 0],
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
          if (mode.startsWith('esp8266') && mode !== 'esp8266') data = {
            chip_model: 'ESP8266', chip_cores: 1, network: 'connected', mqtt: 'disabled', uptime: '100 s',
            internal_heap_free: 13619, internal_heap_min: 12288, internal_heap_largest: 8192,
            internal_heap_min_sampled: true, loop_stack_min: 1024, loop_processing_us: 125, loop_main_us: 500,
            http_requests: 37, http_last_us: 1, http_peak_us: 50, reset_reason: 'Power On',
            app_busy_percent: 38, cpu_freq_mhz: 80, flash_size_bytes: 4194304, sketch_size_bytes: 843776,
            sketch_free_bytes: 204800, rssi_dbm: -72, publication_address_errors: 2, web_socket_clients: 1,
            storage: [1048576, 958464, 0, 0, null, 12, 0, ...Array.from({length:5}, () => Array(7).fill(0))]
          };
          if (mode === 'esp8266zero') Object.assign(data, {
            wifi_channel: 1, wifi_phy_mode: '802.11n', wifi_phy_source: 'configured',
            app_busy_percent: 0, sketch_free_bytes: 0, rssi_dbm: 0, publication_address_errors: 0,
            web_socket_clients: 0, loop_stack_min: 0, internal_heap_free: 0,
            cpu_percent: [12, 34], psram_total: 4194304, chip_temperature: '42.0'
          });
          if (mode === 'esp8266sparse') data = { chip_model: 'ESP8266', chip_cores: 1, network: 'connected', internal_heap_free: 13619 };
          if (mode === 'esp8266offline') { data.network = 'offline'; delete data.rssi_dbm; }
          if (mode === 'esp8266low') status = 503;
          if (mode.startsWith('esp8266timing')) data.module_timing = true;
          if (mode === 'esp8266') status = 404;
          if (mode === 'esp32InfoOnly') status = 404;
          if (mode === 'bad') data = { message: 'Unauthorized' };
        } else if (path.startsWith('/module_timing')) {
          data = { state: 'idle', remaining_ms: 0, rows: [] };
          if (path.endsWith('=start')) data = { state: 'running', remaining_ms: 30000, rows: [] };
          if (path.endsWith('=stop')) data = { state: 'done', remaining_ms: 0,
            rows: [{ module: '<img src=x>', hook: 'loopFast', count: 11, avg_us: 23, max_us: 98 }] };
          if (mode.startsWith('esp8266timing') && path.endsWith('=stop')) Object.assign(data, { total_count: 12, total_us: 300 });
          if (mode === 'timingFail' || (mode === 'esp8266timingFail' && path.endsWith('=start'))) status = 503;
        } else if (path === '/info') {
          data = { chip_id: 'private-test', mac: 'private-test', version: '3.9.0', dma_heap_free: 24000, dma_heap_largest: 12000, loop_core0_stack_min: 0 };
          if (mode === 'low') data = { http_low_memory: true, dma_heap_free: 1536, dma_heap_largest: 512 };
          if (mode === 'legacy') data = { version: '3.8.7' };
          if (mode.startsWith('esp8266')) data = { flash_chip_revision: 'ESP8266', flash_heap: '13619', version: '3.10.1-72' };
          if (mode === 'esp8266low') data = { flash_chip_revision: 'ESP8266', http_low_memory: true, version: '3.10.1-72' };
          if (mode === 'esp32InfoOnly') Object.assign(data, {
            wifi_channel: 36, wifi_phy_mode: '802.11ac', wifi_phy_source: 'negotiated', wifi_ap_modes: '802.11a/n/ac'
          });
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
  assert.equal(window.document.querySelectorAll('#menu a[href="#system"]').length, 1);
  assert.equal(window.document.querySelector('#menu a[href="#system"]').textContent, 'System');
  assert.equal(window.document.querySelector('#menu a[href="#diagrams"]'), null);
  assert.ok(window.document.querySelector('#menu a[href="#signals"]'));
  assert.deepEqual(requests.filter(x => ['/status', '/info'].includes(x)), ['/status', '/info']);
  assert.match(text(), /0 %.*27 %.*80 КиБ/);
  assert.equal(page().querySelector('[data-id="cpu1-legend"]').hidden, false);
  assert.match(text(), /0 мкс/);
  assert.doesNotMatch(text(), /PSRAM/);
  assert.match(text(), /Падение напряжения/);
  assert.doesNotMatch(text(), /Этап предыдущей загрузки/);
  assert.equal(page().querySelector('img'), null);
  await tick('normal');
  await tick('normal');
  assert.equal(requests.filter(x => x === '/info').length, 1);
  await tick('normal');
  assert.equal(requests.filter(x => x === '/info').length, 2);
  assert.doesNotMatch(text(), /Обработка · 60 с/);
  await tick('storage');
  assert.match(text(), /PSRAM · всего4 МиБ.*PSRAM · свободно2 МиБ/);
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
  assert.match(text(), /Обработка · 60 спик 300 000 мкс, ср 125 мксОбработка свыше 50 \/ 250 мс4 \/ 1/);
  assert.match(text(), /HTTP запросов37.*Очередь публикаций · полных2.*Очередь WebSocket · полных0.*MQTT попыток подключения3/);
  assert.match(text(), /Этап предыдущей загрузкиИнициализация сети/);
  assert.match(text(), /Свободно3,5 КиБ.*1 \/ 44 Б.*охват 12 с.*1 \/ 1.*Отопление.*коротких 1/);
  await tick('boot');
  assert.match(text(), /Этап предыдущей загрузкиЭтап неизвестен/);
  assert.match(text(), /0 \/ 0 Б.*Ещё не было/);
  await tick('finished');
  assert.match(text(), /Этап предыдущей загрузкиЗагрузка завершена/);
  await tick('future');
  assert.match(text(), /Этап предыдущей загрузкиЭтап неизвестен/);
  await tick('invalid');
  assert.doesNotMatch(text(), /Этап предыдущей загрузки/);
  await tick('long');
  assert.ok(text().includes('A'.repeat(256)));
  await tick('empty');
  assert.match(text(), /Неверный ответ/);
  await tick('single');
  assert.match(text(), /CPU 0Нет данных/);
  const legend = () => page().querySelector('[data-id="cpu1-legend"]');
  // jsdom does not support all production CSS rules. Check the built rule directly.
  assert.match(read('dist/style.css').toString(), /\.system-panel\s+\.sys-plots\s+span\[hidden\]\s*\{\s*display:\s*none\s*;?\s*\}/);
  assert.equal(legend().hidden, true);
  assert.equal(page().querySelector('[data-card="cpu1"]'), null);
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
  assert.match(text(), /503.*Мало памяти.*1,5 КиБ/);
  await tick('legacy', 15000);
  assert.equal(page().querySelector('[data-id="mqtt-panel"]').hidden, true);
  assert.doesNotMatch(text(), /Этап предыдущей загрузки/);
  assert.match(text(), /3.8.7.*не передаёт загрузку CPU.*8 КиБ/);
  assert.doesNotMatch(text(), /Мало памяти|0 %/);
  assert.match(text(), /Статистика записиНет данных/);
  await tick('bad');
  assert.match(text(), /Неверный ответ/);
  await tick('normal');
  assert.match(text(), /0 %.*27 %.*80 КиБ/);
  const hw = () => page().querySelector('[data-id="hardware"]').textContent.replace(/\s+/g, ' ');
  await tick('hardware');
  assert.match(text(), /Канал Wi-Fi13Согласованный режим PHY Wi-Fi802\.11axРежимы PHY точки доступа802\.11b\/g\/n\/ax/);
  assert.match(hw(), /Частота CPU240 МГц.*Flash · всего4 МиБ.*Размер прошивки1 МиБ/);
  assert.match(hw(), /Активный раздел · ota_01,25 МиБ \(1 310 720 Б\).*Резерв активного раздела256 КиБ \(262 144 Б\).*Следующий OTA-раздел · ota_11,25 МиБ \(1 310 720 Б\)/);
  assert.match(hw(), /Версия SDKv5\.5\.2-73-g123abcd/);
  assert.doesNotMatch(hw(), /Место для OTA/);
  assert.equal(page().querySelector('[data-id="ota-note"]').hidden, false);
  page().querySelector('[data-id="hw"]').open = true;
  await tick('hardwareInvalid');
  assert.doesNotMatch(text(), /Канал Wi-Fi|режим PHY Wi-Fi|Режимы PHY точки доступа/i);
  assert.doesNotMatch(hw(), /Активный раздел|Следующий OTA-раздел|Flash · всего|Частота CPU|Версия SDK|Резерв активного раздела/);
  assert.equal(page().querySelector('[data-id="ota-note"]').hidden, true);
  assert.equal(page().querySelector('[data-id="hw"]').open, true);
  page().querySelector('[data-id="hw"]').open = false;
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
  const timingTable = () => page().querySelector('.timing-table').textContent;
  await waitFor(() => timingTable().includes('loopFast'));
  assert.match(timingTable(), /<img src=x>loopFast11.*23.*98/);
  assert.equal(page().querySelector('[data-id="t-top-label"]').textContent, 'Главный потребитель');
  assert.equal(page().querySelector('[data-id="t-calls-label"]').textContent, 'Всего вызовов');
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
  await tick('esp8266full');
  assert.doesNotMatch(text(), /Канал Wi-Fi|режим PHY Wi-Fi|Режимы PHY точки доступа/i);
  assert.match(text(), /ESP8266.*1 ядр\./);
  assert.equal(page().querySelector('[data-id="cpu-plot"]').hidden, false);
  assert.equal(page().querySelector('[data-id="cpu-plot-title"]').textContent, 'Занятость приложения');
  assert.equal(page().querySelector('[data-id="application-note"]').hidden, false);
  assert.match(page().querySelector('[data-id="application-note"]').textContent, /не равна загрузке CPU/);
  assert.equal(page().querySelector('[data-id="dma-note"]').hidden, true);
  assert.equal(page().querySelector('[data-card="cpu0"]'), null);
  assert.equal(page().querySelector('[data-card="cpu1"]'), null);
  assert.match(page().querySelector('[data-card="appBusy"] b').textContent, /^38 %$/);
  assert.match(text(), /Ошибки адресации публикаций2/);
  assert.match(text(), /Wi-Fi-72 дБм.*Клиенты WebSocket1/);
  assert.match(text(), /Частота CPU80 МГц.*Flash · всего4 МиБ.*Размер прошивки824 КиБ.*Место для OTA200 КиБ/);
  assert.doesNotMatch(hw(), /Активный раздел|Следующий OTA-раздел|Резерв активного раздела/);
  assert.equal(page().querySelector('[data-id="ota-note"]').hidden, true);
  assert.match(text(), /RAM · свободно13,3 КиБ.*RAM · выборочный минимум12 КиБ.*RAM · крупнейший блок8 КиБ/);
  assert.match(text(), /Мин\. запас стека1 КиБ/);
  assert.match(text(), /Обработка125 мксОсновной цикл500 мксHTTP запросов37/);
  assert.match(text(), /Свободно88 КиБ/);
  assert.match(text(), /Причина последнего сбросаPower On/);
  assert.match(read('dist/style.css').toString(), /\.system-panel\s+\.sys-plots\s*>\s*div\[hidden\]\s*\{\s*display:\s*none\s*;?\s*\}/);
  const beforeClockExport = requests.length;
  page().querySelector('[data-id="export"]').click();
  const clockExport = await readSnapshot();
  assert.equal(clockExport.status.loop_stack_min, 1024);
  assert.equal(clockExport.status.internal_heap_min_sampled, true);
  assert.equal(clockExport.status.reset_reason, 'Power On');
  assert.equal(clockExport.status.app_busy_percent, 38);
  assert.equal(clockExport.status.rssi_dbm, -72);
  assert.equal(clockExport.status.web_socket_clients, 1);
  assert.equal(clockExport.status.publication_address_errors, 2);
  assert.equal(requests.length, beforeClockExport);
  assert.doesNotMatch(text(), /RAM · всего|DMA ·|PSRAM ·|Мин\. запас стека 1/);
  assert.equal(page().querySelector('[data-id="storage-panel"]').hidden, false);
  wsInstance.readyState = 3;
  await tick('esp8266zero');
  assert.match(text(), /Канал Wi-Fi1Настроенный режим PHY Wi-Fi802\.11n/);
  assert.match(text(), /Нет связи WebSocket.*WS · нет связи/);
  assert.match(page().querySelector('[data-card="appBusy"] b').textContent, /^0 %$/);
  assert.match(page().querySelector('[data-card="ram"] b').textContent, /^0 КиБ$/);
  assert.match(text(), /Ошибки адресации публикаций0.*Клиенты WebSocket0/);
  assert.match(text(), /Место для OTA0 Б/);
  assert.equal(page().querySelector('[data-card="cpu0"]'), null);
  assert.equal(page().querySelector('[data-card="temp"]'), null);
  assert.doesNotMatch(text(), /PSRAM ·|DMA ·/);
  wsInstance.readyState = 1;
  await tick('esp8266full');
  assert.match(text(), /WS · подключён/);
  await tick('esp8266offline');
  assert.doesNotMatch(text(), /-72 дБм/);
  await tick('esp8266low');
  assert.match(text(), /503.*Мало памяти/);
  assert.doesNotMatch(text(), /Мало памяти DMA/);
  assert.equal(page().querySelector('[data-card="cpu0"]'), null);
  assert.equal(page().querySelector('[data-card="appBusy"] b').textContent, 'Нет данных');
  await tick('esp8266timing', 15000);
  await waitFor(() => timing('start') && !timing('start').disabled);
  assert.match(text(), /Суммарное время/);
  assert.match(text(), /При дефиците RAM результаты ESP8266 могут быть удалены раньше/);
  await click('start');
  await waitFor(() => !timing('stop').disabled);
  await click('stop');
  await waitFor(() => timingTable().includes('loopFast'));
  assert.equal(page().querySelector('[data-id="t-top-label"]').textContent, 'Главный среди показанных');
  assert.equal(page().querySelector('[data-id="t-calls-label"]').textContent, 'Вызовов в показанных строках');
  mode = 'esp8266timingFail';
  const startAttempts = requests.filter(x => x.endsWith('=start')).length;
  await click('start');
  await waitFor(() => /Недостаточно ресурсов/.test(text()));
  assert.equal(requests.filter(x => x.endsWith('=start')).length, startAttempts + 1);
  await tick('esp8266sparse');
  assert.equal(page().querySelector('[data-card="appBusy"] b').textContent, 'Нет данных');
  assert.match(text(), /Статистика производительностиНет данных.*Статистика записиНет данных/);
  assert.ok(!timing('start'));
  await tick('esp8266');
  assert.match(text(), /ESP8266.*3\.10\.1-72.*Нет данных о занятости приложения/);
  assert.match(text(), /1 ядр\./);
  assert.equal(legend().hidden, true);
  assert.equal(page().querySelector('[data-card="cpu1"]'), null);
  assert.equal(page().querySelector('[data-card="cpu0"]'), null);
  assert.equal(page().querySelector('[data-id="cpu-plot"]').hidden, false);
  assert.equal(page().querySelector('[data-card="appBusy"] b').textContent, 'Нет данных');
  assert.match(page().querySelector('[data-card="ram"] b').textContent, /^13,3 КиБ$/);
  assert.equal(page().querySelector('[data-card="ram"] i').hidden, true);
  assert.match(text(), /RAM · свободно13,3 КиБ/);
  assert.doesNotMatch(text(), /RAM · всего|DMA ·|PSRAM ·/);
  assert.match(text(), /Статистика производительностиНет данных.*Статистика записиНет данных/);
  window.location.hash = '#main';
  await waitFor(() => !page().children.length);
  const history = JSON.parse(window.localStorage.getItem('my-home.system.history.data'));
  const ramPoint = history.res0.at(-1);
  assert.deepEqual({ cpu0: ramPoint.cpu0, cpu1: ramPoint.cpu1, ram: ramPoint.ram },
    { cpu0: null, cpu1: null, ram: 13619 / 1024 });
  assert.equal(ramPoint.appBusy, null);
  assert.ok(history.res0.some(p => p.appBusy === 0));
  assert.ok(history.res0.some(p => p.appBusy === 38));
  mode = 'esp32InfoOnly';
  window.location.hash = '#system';
  await waitFor(() => timers.size === 1 && timers.values().next().value.ms === 15000);
  assert.match(text(), /Канал Wi-Fi36Согласованный режим PHY Wi-Fi802\.11acРежимы PHY точки доступа802\.11a\/n\/ac/);
  const statusCalls = requests.filter(path => path === '/status').length;
  await tick('esp32InfoOnly', 15000);
  assert.equal(requests.filter(path => path === '/status').length, statusCalls);
  assert.deepEqual(errors, []);
  assert.deepEqual(writes, []);
  console.log('System SPA: read-only, failure recovery, throttling, cleanup and reopen passed');
}
test().catch(error => { console.error(error); process.exitCode = 1; }).finally(() => window.close());
