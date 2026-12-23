import { getPost } from '../ajax.js'
import ws from '../ws.js'
import { appendSample, fragmentation, infoStatus, memoryLimited, mqttStats, number, parseReply, sample, storageSummary, systemSnapshot } from '../system.mjs'
import { drawHistory } from '../history.mjs'

const cores = [
  { key: 'cpu0', color: '#1462bb' },
  { key: 'cpu1', color: '#ae490f', dashed: true }
];
const memory = [{ key: 'ram', color: '#007762' }];
const missing = 'Нет данных';
// Коды из src/base/boot_stage.h. Этап показывает последнюю отметку до сброса.
const bootStages = [
  'Этап неизвестен', 'Запуск UART', 'Инициализация I²C', 'Подключение файловой системы',
  'Загрузка настроек', 'Инициализация общих данных', 'Инициализация модулей',
  'Первый обход модулей', 'Инициализация OTA', 'Запуск контроля задач', 'Создание задач',
  'Инициализация сети', 'Запуск веб-сервера', 'Запуск сетевых служб',
  'Выход в режиме отладки', 'Загрузка завершена'
];
const timeLabel = time => new Date(time).toLocaleTimeString('ru-RU');
const format = (value, unit) => number(value) === null ? missing : value.toLocaleString('ru-RU') + ' ' + unit;

function resetReason(status) {
  const reason = status.reset_reason;
  if (reason == null || reason === '') return missing;
  const names = ['Неизвестно', 'Включение питания', 'Внешний сброс', 'Программный сброс',
    'Авария программы', 'Таймер прерываний', 'Сторожевой таймер задачи', 'Сторожевой таймер',
    'Выход из сна', 'Падение напряжения', 'Сброс SDIO'];
  return typeof reason === 'string' && !/^\d+$/.test(reason) ? reason :
    (names[reason] || 'Сброс') + ' · код ' + reason;
}

function renderModuleTiming(panel, rows) {
  const block = document.createElement('details');
  block.open = true;
  block.dataset.id = 'timing';
  block.innerHTML = `
    <summary>Время работы модулей</summary>
    <small>Учитываются вызовы, завершённые за 30 с измерения. Время включает ожидание ответа устройств.
    Показано до 12 результатов в порядке убывания максимальной задержки.
    Контроллер хранит результаты 5 минут.</small>
    <p role="status" data-id="timing-status"></p>
    <div class="sys-line">
      <button type="button" data-timing="start">Запустить на 30 с</button>
      <button type="button" data-timing="stop">Остановить</button>
      <button type="button" data-timing="refresh">Обновить</button>
      <button type="button" data-timing="clear">Очистить результат</button>
    </div>
    <div class="sys-rows" data-id="timing-rows"></div>`;
  panel.appendChild(block);
  const note = block.querySelector('[role="status"]');
  const buttons = block.querySelectorAll('button');
  let xhr, timer, closed = false;

  function show(state, text, items = []) {
    note.textContent = text;
    for (const button of buttons) {
      const action = button.dataset.timing;
      button.disabled = state === 'busy' || (action === 'start' && !['idle', 'done'].includes(state)) ||
        (action === 'stop' && state !== 'running') || (action === 'clear' && state !== 'done');
    }
    rows('timing-rows', items);
  }

  function request(action, autoRead = true) {
    if (closed) return;
    clearTimeout(timer);
    show('busy', 'Получение данных…');
    const query = action === 'refresh' ? '' : '?action=' + action;
    xhr = getPost('/module_timing' + query, '', text => {
      if (closed) return;
      let data;
      try { data = JSON.parse(text); } catch { data = null; }
      if (!['idle', 'running', 'done'].includes(data?.state) || !Array.isArray(data.rows) ||
          data.rows.length > 12 || !data.rows.every(row => typeof row?.module === 'string' &&
            typeof row.hook === 'string' && Number.isSafeInteger(row.count) && row.count > 0 &&
            Number.isFinite(row.avg_us) && row.avg_us >= 0 && Number.isFinite(row.max_us) && row.max_us >= 0))
        return show('error', 'Неверный ответ контроллера. Обновите данные.');
      if (data.state === 'idle') return show('idle', 'Нет результатов измерения.');
      if (data.state === 'running') {
        const ms = data.remaining_ms;
        show('running', autoRead ? 'Идёт измерение. Результат появится автоматически.' : 'Идёт измерение. Обновите данные позже.');
        if (autoRead) timer = setTimeout(() => request('refresh', false),
          (Number.isInteger(ms) && ms >= 0 && ms <= 30000 ? ms : 30000) + 250);
        return;
      }
      show('done', data.rows.length ? 'Измерение завершено.' : 'За время измерения вызовов не было.',
        data.rows.sort((a, b) => b.max_us - a.max_us).map(row => [
          row.module + ' · ' + row.hook + ' · вызовов ' + row.count,
          'Макс. ' + format(row.max_us, 'мкс') + ' · среднее ' + format(row.avg_us, 'мкс')
        ]));
    }, 'POST', code => {
      if (closed) return;
      const reason = code === 409 ? 'Конфликт состояния' : code === 503 ? 'Недостаточно ресурсов' : 'Нет данных';
      show('error', reason + (code ? ' · HTTP ' + code : '') + '. Обновите данные.');
    }, 0);
  }

  for (const button of buttons) button.onclick = () => request(button.dataset.timing);
  request('refresh');
  return () => {
    closed = true;
    clearTimeout(timer);
    xhr?.abort?.();
    block.remove();
  };
}

export function renderSystem(parent) {
  parent.innerHTML = `
    <div class="system-panel">
      <div class="sys-line"><strong data-id="board"></strong><span data-id="updated"></span></div>
      <div class="sys-line"><button type="button" disabled data-id="export">Скачать снимок JSON</button>
        <small>Последние полученные показатели без адресов и настроек.</small>
        <small role="status" data-id="export-error"></small></div>
      <div class="sys-note" role="status">Получение данных…</div>
      <div class="sys-cards">
        <div><span>CPU 0</span><b></b><i></i></div>
        <div><span>CPU 1</span><b></b><i></i></div>
        <div><span>Свободно · RAM</span><b></b><i></i></div>
        <div><span>Сеть</span><b data-id="network"></b><span data-id="ws"></span></div>
      </div>
      <div class="sys-line"><strong>Последние 5 минут</strong><span data-id="interval"></span></div>
      <div class="sys-plots">
        <div><strong>Загрузка CPU</strong><span class="sys-solid">CPU 0</span><span class="sys-dash">CPU 1</span>
          <canvas aria-label="Загрузка ядер от 0 до 100 %"></canvas></div>
        <div><strong>Свободная внутренняя память</strong>
          <canvas aria-label="Свободная внутренняя память в КиБ"></canvas></div>
      </div>
      <details open><summary>Накопитель · LittleFS</summary>
        <div class="sys-rows" data-id="storage"></div>
        <details data-id="breakdown"><summary>Записи по группам</summary>
          <div class="sys-rows" data-id="groups"></div>
          <small>Только операции приложения с учётом записи. Байты включают неполные записи.
          Показания сбрасываются при перезапуске. Окно за час состоит из 12 интервалов по 5 минут, включая текущий.</small>
        </details>
      </details>
      <details open><summary>Память и стек</summary>
        <div class="sys-rows" data-id="heaps"></div>
        <div class="sys-rows" data-id="stack"></div>
        <small>DMA может входить во внутреннюю память. Области не складываются.
          Индекс фрагментации показывает долю свободной памяти за пределами крупнейшего блока.</small>
      </details>
      <details open hidden data-id="mqtt-panel"><summary>MQTT с момента запуска</summary>
        <div class="sys-rows" data-id="mqtt-stats"></div>
        <small>Байты учитывают только данные сообщений. Отправку подтверждает библиотека MQTT.
          Счётчики начинают с нуля после перезапуска или переполнения 32 бит.</small>
      </details>
      <details open><summary>Циклы, связь и перезапуск</summary><div class="sys-rows" data-id="device"></div></details>
    </div>`;
  const field = id => parent.querySelector('[data-id="' + id + '"]');
  const cards = parent.querySelectorAll('.sys-cards > div');
  const plots = parent.querySelectorAll('canvas');
  const note = parent.querySelector('.sys-note');
  const history = [];
  let timer, xhr, lastSuccess, infoTime, limited = false, stopped = false;
  let info = {}, hasCpu, closeTiming;
  let statusData = {}, statusTime;
  const download = field('export');
  download.onclick = () => {
    const error = field('export-error');
    error.textContent = '';
    let url;
    try {
      const snapshot = systemSnapshot(info, infoTime, statusData, statusTime, Date.now());
      const link = document.createElement('a');
      link.download = 'my-home-system.json';
      url = URL.createObjectURL(new Blob([JSON.stringify(snapshot, null, 2)], { type: 'application/json' }));
      link.href = url;
      link.click();
    } catch {
      error.textContent = 'Не удалось скачать снимок. Повторите попытку.';
    } finally {
      if (url) setTimeout(() => URL.revokeObjectURL(url), 0);
    }
  };

  function rows(id, items) {
    const target = field(id);
    target.replaceChildren();
    for (const [name, value] of items) {
      const line = document.createElement('div');
      line.textContent = name;
      const result = document.createElement('strong');
      result.textContent = value;
      line.appendChild(result);
      target.appendChild(line);
    }
  }

  function draw() {
    const now = Date.now();
    drawHistory(plots[0], history, now, cores, 100, '%');
    drawHistory(plots[1], history, now, memory, null, 'КиБ');
  }

  function indicator(index, value, unit, percent, color) {
    const card = cards[index];
    card.querySelector('b').textContent = format(value, unit);
    const bar = card.querySelector('i');
    bar.style.setProperty('--level', Math.min(100, percent || 0) + '%');
    bar.style.setProperty('--ink', color);
    bar.hidden = percent == null;
  }

  function update(status, error, delay, received) {
    statusData = status;
    statusTime = error || infoOnly ? null : received;
    download.disabled = statusTime == null && infoTime == null;
    if (!error && status.module_timing === true && !closeTiming)
      closeTiming = renderModuleTiming(parent.querySelector('.system-panel'), rows);
    if (!error && status.module_timing !== true && closeTiming) {
      closeTiming();
      closeTiming = null;
    }
    const point = sample(status, received);
    appendSample(history, point);
    const total = number(status.internal_heap_total);
    const warnings = [];
    if (error) warnings.push(error);
    if (!error && Date.now() - received > 7500) warnings.push('Замер статуса устарел.');
    if (info.http_low_memory) warnings.push('Мало памяти. Контроллер сократил ответ /info.');
    if (!infoTime) warnings.push('Сведения /info недоступны.');
    if (limited && (info.http_low_memory || number(info.dma_heap_free) !== null || number(info.dma_heap_largest) !== null)) warnings.push('Мало памяти DMA. Передача WebSocket может быть ограничена.');
    if (status.network === 'offline') warnings.push('Сеть отключена.');
    if (status.brownout_reset === 'yes') warnings.push('Последний сброс вызвало падение напряжения.');
    if (!error && !Array.isArray(status.cpu_percent)) warnings.push('Прошивка не передаёт загрузку CPU.');
    const connected = ws.ws?.readyState === WebSocket.OPEN;
    if (!connected) warnings.push('Нет связи WebSocket.');
    note.textContent = warnings.join(' · ');
    note.hidden = !warnings.length;
    field('board').textContent = [status.chip_model, info.version && 'Прошивка ' + info.version].filter(Boolean).join(' · ') || 'Контроллер';
    field('updated').textContent = lastSuccess ? (error ? 'Данные устарели · ' : 'Статус · ') + timeLabel(lastSuccess) : 'Нет замера';
    field('interval').textContent = 'Интервал · ' + delay / 1000 + ' с';
    field('network').textContent = status.network === 'connected' ? 'На связи' : status.network === 'offline' ? 'Отключена' : missing;
    field('ws').textContent = 'WS · ' + (connected ? 'подключён' : 'нет связи');
    indicator(0, point.cpu0, '%', point.cpu0, cores[0].color);
    indicator(1, point.cpu1, '%', point.cpu1, cores[1].color);
    indicator(2, point.ram, 'КиБ', total && point.ram !== null ? point.ram * 102400 / total : null, memory[0].color);
    const pools = [['RAM', status, 'internal_heap'], ['DMA', info, 'dma_heap'], ['PSRAM', status, 'psram']];
    const heaps = [];
    for (const [label, data, key] of pools) {
      if (key === 'psram' && !number(data.psram_total)) {
        heaps.push(['PSRAM', total ? 'Не обнаружена' : missing]);
        continue;
      }
      for (const [suffix, title] of [['total', 'всего'], ['free', 'свободно'], ['min', 'минимум'], ['largest', 'крупнейший блок']])
        heaps.push([label + ' · ' + title, format(data[key + '_' + suffix], 'Б')]);
      const free = data[key + '_free'] ?? (key === 'internal_heap' ? Number(status.heap) : null);
      const index = fragmentation(free, data[key + '_largest']);
      if (index !== null) heaps.push([label + ' · индекс фрагментации', format(index, '%')]);
    }
    const mqtt = mqttStats(status.mqtt_stats);
    field('mqtt-panel').hidden = !mqtt;
    rows('mqtt-stats', mqtt ? [
      ['Отправлено', mqtt.sent], ['Получено', mqtt.received],
      ['Передано данных', format(mqtt.sent_bytes, 'Б')], ['Принято данных', format(mqtt.received_bytes, 'Б')],
      ['Ошибки публикации', mqtt.errors], ['Повторные подключения', mqtt.reconnects],
      ['Максимум публикаций за 1 с', mqtt.peak_per_second],
      ...(mqtt.ot_skipped === undefined ? [] : [['Пропущено повторов OpenTherm HA', mqtt.ot_skipped]])
    ] : []);
    const storage = storageSummary(status.storage);
    field('breakdown').hidden = !storage;
    if (storage) {
      const { total, used, saved, bytes, age, seconds, checked, groups, sum } = storage;
      const volume = (count, size) => count + ' / ' + format(size, 'Б');
      rows('storage', [
        ['Всего', format(total, 'Б')], ['Занято', format(used, 'Б')],
        ['Свободно', format(total === null ? null : total - used, 'Б')],
        ['Замер места', total === null ? missing : checked + ' с назад'],
        ['Сохранения с запуска', volume(sum[1], sum[2])],
        ['За час · охват ' + seconds + ' с', volume(saved, bytes)],
        ['Пропуски / ошибки', sum[3] + ' / ' + sum[4]],
        ['Последняя запись', age === null ? 'Ещё не было' : age + ' с назад']
      ]);
      rows('groups', groups.map(([attempts, ok, size, skipped, errors, short, renames], i) => [
        ['Счётчики','Отопление','ReSender','Страницы','Прочее'][i],
        ok + ' из ' + attempts + ' · ' + format(size, 'Б') + ' · пропуски ' + skipped +
          ' · ошибки ' + errors + ' (короткие ' + short + ') · попытки переименования ' + renames
      ]));
    } else {
      rows('storage', [['Статистика записи', missing]]);
      rows('groups', []);
    }
    rows('heaps', heaps);
    rows('stack', [
      ['Мин. запас стека 0', format(info.loop_core0_stack_min, 'Б')],
      ['Мин. запас стека 1', format(info.loop_core1_stack_min, 'Б')],
      ['Замер DMA и стека', infoTime ? timeLabel(infoTime) : missing]
    ]);
    const windowRows = (label, values) => {
      if (!Array.isArray(values) || values.length !== 4 || !values.every(Number.isInteger)) return [];
      const [peak, avg, slow, stalled] = values;
      return [
        [label + ' за прошлые 60 с', 'макс. ' + format(peak, 'мкс') + ', среднее ' + format(avg, 'мкс')],
        [label + ' свыше 50 / 250 мс', slow + ' / ' + stalled]
      ];
    };
    rows('device', [
      ['Обработка', format(status.loop_processing_us, 'мкс')], ['Основной цикл', format(status.loop_main_us, 'мкс')],
      ...windowRows('Обработка', status.processing_60s),
      ...windowRows('Основной цикл', status.main_60s),
      ...(Number.isInteger(status.http_requests) ? [
        ['Запросы через HTTP_route с запуска', status.http_requests],
        ['HTTP_route, последний / макс.', format(status.http_last_us, 'мкс') + ' / ' + format(status.http_peak_us, 'мкс')]
      ] : []),
      ...(Number.isInteger(status.publication_queue_full) ? [['Досрочные отправки при полной очереди', status.publication_queue_full]] : []),
      ...(Number.isInteger(status.socket_queue_full) ? [['Переполнения очереди WebSocket', status.socket_queue_full]] : []),
      ...(Number.isInteger(status.mqtt_attempts) ? [['Попытки подключения MQTT', status.mqtt_attempts]] : []),
      ['Причина сброса', resetReason(status)], ['Время работы', typeof status.uptime === 'string' ? status.uptime.replace(/ s$/, ' с') : missing],
      ...(Number.isInteger(status.boot_stage) ? [['Отметка прошлой загрузки', bootStages[status.boot_stage] || bootStages[0]]] : []),
      ['MQTT', ({ connected: 'На связи', disabled: 'Выключен', offline: 'Нет связи' })[status.mqtt] || missing],
      ['Ethernet', status.ethernet_link || missing],
      ['Температура чипа', /^-?\d+(\.\d+)?$/.test(status.chip_temperature) ? status.chip_temperature + ' °C' : missing],
      ['Ревизия чипа', status.chip_revision ?? missing], ['Ядра', status.chip_cores ?? missing],
      ['eFuse MAC', status.efuse_mac || missing],
      ['Последний сброс из-за падения напряжения', ({ yes: 'Да', no: 'Нет' })[status.brownout_reset] || missing],
      ['Wi-Fi', info.ssid && /^-?\d+$/.test(info.rssi) ? info.rssi + ' дБм' : missing],
      ['Свободно в heap', /^\d+$/.test(status.heap) ? format(Number(status.heap), 'Б') : missing]
    ]);
    draw();
  }

  function read(path) {
    return new Promise(resolve => {
      xhr = getPost(path, '', text => {
        const data = parseReply(path, text);
        resolve(data ? { data } : { error: 'Неверный ответ ' + path });
      }, path === '/status' ? 'POST' : 'GET', code => resolve({ error: code ? path + ' · HTTP ' + code : 'Нет ответа ' + path, code }), 0);
    });
  }

  let infoOnly = false;
  async function poll() {
    const result = infoOnly ? {} : await read('/status');
    if (stopped) return;
    if (result.code === 404) infoOnly = true;
    if (infoOnly) {
      const details = await read('/info');
      if (stopped) return;
      info = details.data || {};
      infoTime = details.data ? Date.now() : null;
      if (infoTime) lastSuccess = infoTime;
      limited = memoryLimited(info, limited);
      update(infoStatus(info), details.error, 15000, Date.now());
      timer = setTimeout(poll, 15000);
      return;
    }
    const received = Date.now();
    const cpu = Array.isArray(result.data?.cpu_percent);
    if (result.data) lastSuccess = received;
    let delay = result.code === 503 ? 15000 : 5000;
    if (result.code === 0) {
      info = {};
      infoTime = null;
    } else if (result.error || !infoTime || cpu !== hasCpu || received - infoTime >= 15000) {
      const details = await read('/info');
      if (stopped) return;
      hasCpu = cpu;
      info = details.data || {};
      infoTime = details.data ? Date.now() : null;
      limited = memoryLimited(info, limited);
      if (info.http_low_memory || details.code === 503) delay = 15000;
    }
    update(result.data || {}, result.error, delay, received);
    timer = setTimeout(poll, delay);
  }

  window.addEventListener('resize', draw);
  poll();
  return () => {
    stopped = true;
    closeTiming?.();
    clearTimeout(timer);
    window.removeEventListener('resize', draw);
    xhr?.abort?.();
  };
}
