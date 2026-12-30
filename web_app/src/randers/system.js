import { getPost } from '../ajax.js'
import ws from '../ws.js'
import { appendSample, cpuCoreCount, createHistory, fragmentation, hardwareInfo, infoStatus, memoryLimited, mqttStats, number, parseReply, pickHistoryLayer, rssiDbm, sample, storageSummary, systemSnapshot, uint32 } from '../system.mjs'
import { drawHistory } from '../history.mjs'

const cores = [
  { key: 'cpu0', color: '#1462bb' },
  { key: 'cpu1', color: '#ae490f', dashed: true }
];
const memory = [{ key: 'ram', color: '#007762' }];
const application = [{ key: 'appBusy', color: '#1462bb' }];
const missing = 'Нет данных';
const timeLabel = time => new Date(time).toLocaleTimeString('ru-RU');
const format = (value, unit) => number(value) === null ? missing : value.toLocaleString('ru-RU') + ' ' + unit;
const HISTORY_PRESETS = [
  { seconds: 300, label: '5 м' },
  { seconds: 900, label: '15 м' },
  { seconds: 1800, label: '30 м' },
  { seconds: 3600, label: '1 ч' }
];
const HISTORY_STORAGE_KEY = 'my-home.system.history.window';
const HISTORY_DATA_KEY = 'my-home.system.history.data';
function loadHistoryWindow() {
  try {
    const raw = parseInt(localStorage.getItem(HISTORY_STORAGE_KEY), 10);
    if (HISTORY_PRESETS.some(p => p.seconds === raw)) return raw;
  } catch {}
  return 300;
}
function saveHistoryWindow(seconds) {
  try { localStorage.setItem(HISTORY_STORAGE_KEY, String(seconds)); } catch {}
}
function loadStoredHistory() {
  try {
    const raw = JSON.parse(localStorage.getItem(HISTORY_DATA_KEY) || 'null');
    if (!raw || typeof raw !== 'object') return createHistory();
    const base = createHistory();
    const now = Date.now();
    for (const key of Object.keys(base)) {
      if (!Array.isArray(raw[key])) continue;
      base[key] = raw[key].filter(p => p && Number.isFinite(p.time) && p.time <= now && p.time > now - 7200000);
    }
    return base;
  } catch { return createHistory(); }
}
function saveStoredHistory(history) {
  try { localStorage.setItem(HISTORY_DATA_KEY, JSON.stringify(history)); } catch {}
}
const bootStages = [
  'Этап неизвестен',
  'Запуск UART',
  'Инициализация I²C',
  'Подключение файловой системы',
  'Загрузка настроек',
  'Инициализация общих данных',
  'Инициализация модулей',
  'Первый обход модулей',
  'Инициализация OTA',
  'Запуск контроля задач',
  'Создание задач',
  'Инициализация сети',
  'Запуск веб-сервера',
  'Запуск сетевых служб',
  'Выход в режиме отладки',
  'Загрузка завершена',
];
function uptimeText(seconds) {
  if (!Number.isFinite(seconds) || seconds < 0) return null;
  const d = Math.floor(seconds / 86400);
  const h = Math.floor((seconds % 86400) / 3600);
  const m = Math.floor((seconds % 3600) / 60);
  const s = Math.floor(seconds % 60);
  if (d) return d + ' д ' + h + ' ч ' + m + ' м';
  if (h) return h + ' ч ' + m + ' м';
  if (m) return m + ' м ' + s + ' с';
  return s + ' с';
}
function formatBytes(value) {
  const n = number(value);
  if (n === null) return missing;
  if (n >= 1048576) return (n / 1048576).toLocaleString('ru-RU', { maximumFractionDigits: 2 }) + ' МиБ';
  if (n >= 1024) return (n / 1024).toLocaleString('ru-RU', { maximumFractionDigits: 1 }) + ' КиБ';
  return n.toLocaleString('ru-RU') + ' Б';
}

function resetReason(status) {
  const reason = status.reset_reason;
  if (reason == null || reason === '') return missing;
  const names = ['Неизвестно', 'Включение питания', 'Внешний сброс', 'Программный сброс',
    'Авария программы', 'Таймер прерываний', 'Сторожевой таймер задачи', 'Сторожевой таймер',
    'Выход из сна', 'Падение напряжения', 'Сброс SDIO'];
  return typeof reason === 'string' && !/^\d+$/.test(reason) ? reason :
    (names[reason] || 'Сброс') + ' · код ' + reason;
}

const TIMING_HOOKS = ['loop', 'loopFast', 'loopSecond', 'sensor', 'render'];
const TIMING_DEFAULT_SHOWN = 20;
const TIMING_WINDOW_MS = 30000;

function timingFormatTime(us) {
  if (!Number.isFinite(us)) return missing;
  if (us >= 1000000) return (us / 1000000).toLocaleString('ru-RU', { maximumFractionDigits: 2 }) + ' с';
  if (us >= 1000) return (us / 1000).toLocaleString('ru-RU', { maximumFractionDigits: us >= 100000 ? 0 : 1 }) + ' мс';
  return Math.round(us).toLocaleString('ru-RU') + ' мкс';
}

function timingSeverity(us) {
  if (us >= 250000) return 'danger';
  if (us >= 100000) return 'warn';
  return 'ok';
}

function timingEscape(text) {
  return String(text).replace(/[<>&"]/g, c => ({ '<': '&lt;', '>': '&gt;', '&': '&amp;', '"': '&quot;' })[c]);
}

const STORAGE_GROUP_NAMES = ['Счётчики', 'Отопление', 'ReSender', 'Страницы', 'Прочее'];

function renderStorageGroups(container, groups) {
  container.replaceChildren();
  const table = document.createElement('table');
  const thead = document.createElement('thead');
  thead.innerHTML = '<tr><th>Группа</th><th>Сохранено</th><th>Размер</th><th>Пропуски</th><th>Ошибки</th><th>Переименов.</th></tr>';
  const tbody = document.createElement('tbody');
  const fmt = n => n >= 1024 ? (n >= 1048576 ? (n / 1048576).toFixed(1) + ' МиБ' : (n / 1024).toFixed(1) + ' КиБ') : n + ' Б';
  groups.forEach(([attempts, ok, size, skipped, errors, short, renames], i) => {
    const tr = document.createElement('tr');
    if (!attempts) tr.className = 'zero';
    else if (errors || short) tr.className = 'warn';
    const errorsText = short ? errors + ' (коротких ' + short + ')' : (errors || '—');
    const cells = [
      STORAGE_GROUP_NAMES[i] || '#' + (i + 1),
      attempts ? ok + ' из ' + attempts : '—',
      size ? fmt(size) : '—',
      skipped || '—',
      errorsText,
      renames || '—'
    ];
    for (const value of cells) {
      const td = document.createElement('td');
      td.textContent = value;
      tr.appendChild(td);
    }
    tbody.appendChild(tr);
  });
  table.appendChild(thead);
  table.appendChild(tbody);
  container.appendChild(table);
}

function renderModuleTiming(panel, esp8266) {
  const block = document.createElement('details');
  block.open = true;
  block.className = 'timing';
  block.dataset.id = 'timing';
  block.innerHTML = `
    <summary>Время работы модулей</summary>
    <small>Учитываются вызовы, завершённые за 30 с измерения. Время включает ожидание ответа устройств.
    Контроллер хранит результаты 5 минут.${esp8266 ? ' При дефиците RAM результаты ESP8266 могут быть удалены раньше.' : ''}</small>
    <div class="timing-head">
      <span class="timing-badge" data-id="state">—</span>
      <span class="timing-sub" data-id="hint"></span>
      <span class="timing-progress" data-id="progress" hidden><i></i></span>
    </div>
    <p role="status" data-id="timing-status"></p>
    <div class="timing-tiles" data-id="tiles" hidden>
      <div><span>${esp8266 ? 'Суммарное время' : 'Суммарно CPU'}</span><b data-id="t-cpu">—</b><i data-id="t-cpu-sub"></i></div>
      <div><span>Самый тяжёлый вызов</span><b data-id="t-peak">—</b><i data-id="t-peak-sub"></i></div>
      <div><span data-id="t-top-label">Главный потребитель</span><b data-id="t-top">—</b><i data-id="t-top-sub"></i></div>
      <div><span data-id="t-calls-label">Всего вызовов</span><b data-id="t-calls">—</b><i data-id="t-calls-sub"></i></div>
    </div>
    <div class="timing-bar">
      <button type="button" data-timing="start">Запустить 30 с</button>
      <button type="button" data-timing="stop">Остановить</button>
      <button type="button" data-timing="refresh">Обновить</button>
      <button type="button" data-timing="clear">Очистить</button>
      <input type="search" class="timing-search" placeholder="Поиск по модулю" data-id="search" />
      <label class="timing-sort">Сорт.
        <select data-id="sort">
          <option value="max">Макс. время</option>
          <option value="total">Суммарное</option>
          <option value="avg">Среднее</option>
          <option value="count">Вызовов</option>
        </select>
      </label>
    </div>
    <div class="timing-chips" data-id="chips"></div>
    <div class="timing-table" data-id="table"></div>
    <div class="timing-foot">
      <small data-id="foot-left"></small>
      <button type="button" class="timing-more" data-id="more" hidden>Показать все</button>
    </div>`;
  panel.appendChild(block);
  const q = sel => block.querySelector('[data-id="' + sel + '"]');
  const buttons = block.querySelectorAll('button[data-timing]');
  const search = q('search');
  const sortSel = q('sort');
  const chipsEl = q('chips');
  const tableEl = q('table');
  const moreBtn = q('more');
  let xhr, timer, closed = false;
  let state = 'loading';
  let rows = [], totalUs = 0, windowMs = TIMING_WINDOW_MS, truncated = 0;
  let hookFilter = 'all', query = '', sortBy = 'max', showAll = false;

  function setState(next, hint) {
    state = next;
    const badge = q('state');
    const stateText = { idle: 'Нет данных', running: 'Идёт измерение', done: 'Измерение завершено',
      error: 'Ошибка', loading: 'Загрузка…' }[next] || next;
    badge.textContent = stateText;
    badge.dataset.kind = next;
    q('hint').textContent = hint || '';
    q('timing-status').textContent = next === 'error' ? hint || '' : '';
    const progress = q('progress');
    progress.hidden = next !== 'running';
    if (next === 'running') {
      const remain = Math.max(0, Math.min(TIMING_WINDOW_MS, hint?.remaining ?? TIMING_WINDOW_MS));
      progress.querySelector('i').style.width = ((TIMING_WINDOW_MS - remain) / TIMING_WINDOW_MS * 100) + '%';
      q('hint').textContent = 'Осталось ' + Math.ceil(remain / 1000) + ' с';
    }
    for (const button of buttons) {
      const action = button.dataset.timing;
      button.disabled = next === 'busy' || next === 'loading' ||
        (action === 'start' && !['idle', 'done', 'error'].includes(next)) ||
        (action === 'stop' && next !== 'running') ||
        (action === 'clear' && next !== 'done') ||
        (action === 'refresh' && next === 'busy');
    }
    q('tiles').hidden = next !== 'done' || !rows.length;
  }

  function renderChips() {
    const counts = { all: rows.length };
    for (const hook of TIMING_HOOKS) counts[hook] = 0;
    for (const row of rows) if (counts[row.hook] !== undefined) counts[row.hook]++;
    const items = [['all', 'Все', counts.all]];
    for (const hook of TIMING_HOOKS) if (counts[hook]) items.push([hook, hook, counts[hook]]);
    chipsEl.replaceChildren();
    for (const [key, label, n] of items) {
      const chip = document.createElement('button');
      chip.type = 'button';
      chip.className = 'timing-chip' + (key === hookFilter ? ' is-on' : '');
      chip.dataset.hook = key;
      chip.textContent = label + ' · ' + n;
      chip.onclick = () => { hookFilter = key; showAll = false; render(); };
      chipsEl.appendChild(chip);
    }
  }

  function renderTiles() {
    const windowS = Math.max(1, windowMs) / 1000;
    if (totalUs === null) {
      q('t-cpu').textContent = '—';
      q('t-cpu-sub').textContent = 'данные урезаны · окно ' + windowS.toFixed(0) + ' с';
    } else {
      const cpuMs = totalUs / 1000;
      const cpuShare = totalUs / (windowMs * 1000) * 100;
      q('t-cpu').textContent = cpuMs >= 1000 ? (cpuMs / 1000).toFixed(1) + ' с' : Math.round(cpuMs) + ' мс';
      q('t-cpu-sub').textContent = cpuShare.toFixed(1) + ' % от ' + windowS.toFixed(0) + ' с окна';
    }
    const peak = rows[0];
    q('t-peak').textContent = peak ? peak.module : '—';
    q('t-peak-sub').textContent = peak ? timingFormatTime(peak.max_us) + ' · ' + peak.hook : '';
    const byTotal = rows.slice().sort((a, b) => b.total_us - a.total_us)[0];
    q('t-top-label').textContent = truncated ? 'Главный среди показанных' : 'Главный потребитель';
    q('t-top').textContent = byTotal ? byTotal.module : '—';
    q('t-top-sub').textContent = byTotal ?
      timingFormatTime(byTotal.total_us) + ' · ' + (byTotal.total_us / (windowMs * 1000) * 100).toFixed(1) + ' %' : '';
    const totalCalls = rows.reduce((s, r) => s + r.count, 0);
    q('t-calls-label').textContent = truncated ? 'Вызовов в показанных строках' : 'Всего вызовов';
    q('t-calls').textContent = totalCalls.toLocaleString('ru-RU');
    q('t-calls-sub').textContent = 'по ' + rows.length + ' строкам';
  }

  function visibleRows() {
    const needle = query.trim().toLowerCase();
    let list = rows;
    if (hookFilter !== 'all') list = list.filter(r => r.hook === hookFilter);
    if (needle) list = list.filter(r => r.module.toLowerCase().includes(needle));
    const cmp = {
      max: (a, b) => b.max_us - a.max_us,
      avg: (a, b) => b.avg_us - a.avg_us,
      total: (a, b) => b.total_us - a.total_us,
      count: (a, b) => b.count - a.count
    }[sortBy] || ((a, b) => b.max_us - a.max_us);
    return list.slice().sort(cmp);
  }

  function renderTable() {
    const list = visibleRows();
    const maxPeakUs = list.reduce((m, r) => Math.max(m, r.max_us), 1);
    const maxAvgUs = list.reduce((m, r) => Math.max(m, r.avg_us), 1);
    const shownLimit = showAll ? list.length : Math.min(TIMING_DEFAULT_SHOWN, list.length);
    const shown = list.slice(0, shownLimit);
    tableEl.replaceChildren();
    const header = document.createElement('div');
    header.className = 'timing-row timing-head-row';
    header.innerHTML = '<span>#</span><span>Модуль</span><span>Хук</span>' +
      '<span class="num">Вызовов</span><span>Среднее</span><span>Максимум</span><span class="num">Доля</span>';
    tableEl.appendChild(header);
    for (let i = 0; i < shown.length; i++) {
      const row = shown[i];
      const avgPct = Math.min(100, row.avg_us / maxAvgUs * 100);
      const maxPct = Math.min(100, row.max_us / maxPeakUs * 100);
      const sev = timingSeverity(row.max_us);
      const share = row.total_us / (windowMs * 1000) * 100;
      const el = document.createElement('div');
      el.className = 'timing-row';
      el.innerHTML =
        '<span class="rank">' + (i + 1) + '</span>' +
        '<span class="mod">' + timingEscape(row.module) + '</span>' +
        '<span><span class="timing-tag tag-' + timingEscape(row.hook) + '">' + timingEscape(row.hook) + '</span></span>' +
        '<span class="num">' + row.count.toLocaleString('ru-RU') + '</span>' +
        '<span class="cell"><i class="bar bar-ok"><i style="width:' + avgPct.toFixed(1) + '%"></i></i>' +
          '<em>' + timingFormatTime(row.avg_us) + '</em></span>' +
        '<span class="cell"><i class="bar bar-' + sev + '"><i style="width:' + maxPct.toFixed(1) + '%"></i></i>' +
          '<em class="sev-' + sev + '">' + timingFormatTime(row.max_us) + '</em></span>' +
        '<span class="num muted">' + share.toFixed(share < 1 ? 2 : 1) + ' %</span>';
      tableEl.appendChild(el);
    }
    const hiddenRows = list.length - shown.length;
    moreBtn.hidden = hiddenRows <= 0;
    moreBtn.textContent = showAll ? 'Свернуть' : 'Показать все (' + list.length + ')';
    q('foot-left').textContent = rows.length ?
      'Показано ' + shown.length + ' из ' + list.length +
        (list.length !== rows.length ? ' (всего ' + rows.length + ')' : '') : '';
  }

  function render() {
    if (state === 'done' && rows.length) {
      renderTiles();
      renderChips();
      renderTable();
    } else {
      renderTiles();
      chipsEl.replaceChildren();
      tableEl.replaceChildren();
      moreBtn.hidden = true;
      q('foot-left').textContent = '';
    }
    q('tiles').hidden = state !== 'done' || !rows.length;
  }

  function request(action, autoRead = true) {
    if (closed) return;
    clearTimeout(timer);
    xhr?.abort?.();
    setState('busy', 'Запрос данных…');
    const queryStr = action === 'refresh' ? '' : '?action=' + action;
    xhr = getPost('/module_timing' + queryStr, '', text => {
      if (closed) return;
      let data;
      try { data = JSON.parse(text); } catch { data = null; }
      if (!['idle', 'running', 'done'].includes(data?.state) || !Array.isArray(data.rows) ||
          data.rows.length > 40 || !data.rows.every(row => typeof row?.module === 'string' &&
            typeof row.hook === 'string' && Number.isSafeInteger(row.count) && row.count > 0 &&
            Number.isFinite(row.avg_us) && row.avg_us >= 0 && Number.isFinite(row.max_us) && row.max_us >= 0))
        return setState('error', 'Неверный ответ контроллера. Обновите данные.');
      if (data.state === 'idle') { rows = []; totalUs = 0; truncated = 0; render(); return setState('idle', 'Нет результатов измерения.'); }
      if (data.state === 'running') {
        const ms = Number.isInteger(data.remaining_ms) && data.remaining_ms >= 0 && data.remaining_ms <= TIMING_WINDOW_MS ?
          data.remaining_ms : TIMING_WINDOW_MS;
        setState('running', { remaining: ms });
        if (autoRead) timer = setTimeout(() => request('refresh', false), ms + 250);
        return;
      }
      windowMs = Number.isInteger(data.window_ms) && data.window_ms > 0 && data.window_ms <= TIMING_WINDOW_MS ?
        data.window_ms : TIMING_WINDOW_MS;
      rows = data.rows.map(r => ({ ...r, total_us: r.avg_us * r.count })).sort((a, b) => b.max_us - a.max_us);
      truncated = Number.isSafeInteger(data.total_count) && data.total_count > rows.length ?
        data.total_count - rows.length : 0;
      totalUs = Number.isFinite(data.total_us) && data.total_us >= 0 ? data.total_us :
        truncated ? null : rows.reduce((s, r) => s + r.total_us, 0);
      if (hookFilter !== 'all' && !rows.some(r => r.hook === hookFilter)) hookFilter = 'all';
      setState('done', rows.length ?
        (truncated ? 'Показаны топ ' + rows.length + ', ещё ' + truncated + ' срезано контроллером.' :
          'Готово · ' + rows.length + ' строк') :
        'За время измерения вызовов не было.');
      render();
    }, 'POST', code => {
      if (closed) return;
      const reason = code === 409 ? 'Конфликт состояния' : code === 503 ? 'Недостаточно ресурсов' : 'Нет данных';
      setState('error', reason + (code ? ' · HTTP ' + code : '') + '. Обновите данные.');
    }, 0);
  }

  for (const button of buttons) button.onclick = () => request(button.dataset.timing);
  search.oninput = () => { query = search.value; showAll = false; renderTable(); };
  sortSel.onchange = () => { sortBy = sortSel.value; renderTable(); };
  moreBtn.onclick = () => { showAll = !showAll; renderTable(); };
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
      <div class="sys-header">
        <strong data-id="board"></strong>
        <span class="sys-sub" data-id="board-sub"></span>
        <span class="sys-spacer"></span>
        <span class="sys-status" data-id="status-badge" hidden></span>
        <button type="button" class="sys-btn" disabled data-id="export">Снимок JSON</button>
      </div>
      <div class="sys-meta" data-id="meta"></div>
      <div class="sys-note" role="status">Получение данных…</div>
      <div class="sys-cards" data-id="cards"></div>
      <div class="sys-history-head">
        <strong>История</strong>
        <span class="sys-dim">окно</span>
        <span class="sys-window" data-id="window"></span>
        <span class="sys-dim sys-res" data-id="history-res"></span>
      </div>
      <div class="sys-plots">
        <div data-id="cpu-plot"><strong data-id="cpu-plot-title">Загрузка CPU</strong><span class="sys-solid" data-id="cpu0-legend">CPU 0</span><span class="sys-dash" data-id="cpu1-legend" hidden>CPU 1</span>
          <small data-id="application-note" hidden>Доля времени выполнения обработки и основного цикла. Включает ожидание и не равна загрузке CPU.</small>
          <canvas aria-label="Загрузка ядер от 0 до 100 %"></canvas></div>
        <div><strong>Свободная RAM</strong>
          <canvas aria-label="Свободная внутренняя память в КиБ"></canvas></div>
      </div>
      <details open data-id="perf"><summary>Производительность<span class="sys-dim"> · loop, HTTP, очереди</span></summary>
        <div class="sys-rows sys-rows-2" data-id="device"></div>
      </details>
      <details open data-id="conn"><summary>Соединения<span class="sys-dim" data-id="conn-sub"></span></summary>
        <div class="sys-rows sys-rows-2" data-id="connections"></div>
      </details>
      <details open data-id="storage-panel"><summary>Накопитель · LittleFS</summary>
        <div class="sys-rows" data-id="storage"></div>
        <details data-id="breakdown"><summary>Записи по группам</summary>
          <div class="sys-groups" data-id="groups"></div>
          <small>Только операции приложения с учётом записи. Байты включают неполные записи.
          Показания сбрасываются при перезапуске. Окно за час состоит из 12 интервалов по 5 минут, включая текущий.</small>
        </details>
      </details>
      <details open><summary>Память и стек</summary>
        <div class="sys-rows sys-rows-2" data-id="heaps"></div>
        <small><span data-id="dma-note">DMA может входить во внутреннюю память. Области не складываются. </span>
          Индекс фрагментации показывает долю свободной памяти за пределами крупнейшего блока.</small>
      </details>
      <details data-id="mqtt-panel" hidden><summary>MQTT с момента запуска</summary>
        <div class="sys-rows sys-rows-2" data-id="mqtt-stats"></div>
        <small>Байты учитывают только данные сообщений. Отправку подтверждает библиотека MQTT.
          Счётчики начинают с нуля после перезапуска или переполнения 32 бит.</small>
      </details>
      <details data-id="hw"><summary>Железо и загрузка<span class="sys-dim"> · чип, Flash, OTA, сбросы</span></summary>
        <div class="sys-rows sys-rows-2" data-id="hardware"></div>
        <small data-id="ota-note" hidden>Размер следующего OTA-раздела задаёт предел размера образа. Контроллер проверяет образ перед записью.</small>
      </details>
    </div>`;
  const field = id => parent.querySelector('[data-id="' + id + '"]');
  const plots = parent.querySelectorAll('canvas');
  const note = parent.querySelector('.sys-note');
  const history = loadStoredHistory();
  let historyWindow = loadHistoryWindow();
  let historySaveTimer;
  let timer, xhr, lastSuccess, infoTime, limited = false, stopped = false;
  let info = {}, hasCpu, closeTiming, perfBlock;
  let statusData = {}, statusTime;
  const cardsEl = field('cards');
  const cards = { cpu0: null, cpu1: null, appBusy: null, ram: null, temp: null };
  const download = field('export');
  download.onclick = () => {
    let url;
    try {
      const snapshot = systemSnapshot(info, infoTime, statusData, statusTime, Date.now());
      const link = document.createElement('a');
      link.download = 'my-home-system.json';
      url = URL.createObjectURL(new Blob([JSON.stringify(snapshot, null, 2)], { type: 'application/json' }));
      link.href = url;
      link.click();
    } catch (err) {
      note.textContent = 'Не удалось сохранить снимок · ' + (err && err.message || 'ошибка браузера');
      note.hidden = false;
    } finally {
      if (url) setTimeout(() => URL.revokeObjectURL(url), 0);
    }
  };

  function renderWindowSelector() {
    const el = field('window');
    el.replaceChildren();
    for (const preset of HISTORY_PRESETS) {
      const btn = document.createElement('button');
      btn.type = 'button';
      btn.className = 'sys-window-btn' + (preset.seconds === historyWindow ? ' is-on' : '');
      btn.textContent = preset.label;
      btn.onclick = () => {
        historyWindow = preset.seconds;
        saveHistoryWindow(preset.seconds);
        renderWindowSelector();
        draw();
      };
      el.appendChild(btn);
    }
  }
  renderWindowSelector();

  function rows(id, items) {
    const target = field(id);
    if (!target) return;
    target.replaceChildren();
    for (const [name, value, cls] of items) {
      const line = document.createElement('div');
      if (cls) line.className = cls;
      line.textContent = name;
      const result = document.createElement('strong');
      result.textContent = value;
      line.appendChild(result);
      target.appendChild(line);
    }
  }

  function ensureCards(hasCpu0, hasCpu1, hasTemp, esp8266) {
    const want = [];
    if (hasCpu0) want.push(['cpu0', 'CPU 0', '#1462bb']);
    if (hasCpu1) want.push(['cpu1', 'CPU 1', '#ae490f']);
    if (esp8266) want.push(['appBusy', 'Занятость приложения', application[0].color]);
    want.push(['ram', 'Свободно · RAM', '#007762']);
    if (hasTemp) want.push(['temp', 'Температура чипа', '#BA7517']);
    if (cardsEl.childElementCount !== want.length || Array.from(cardsEl.children).some((el, i) => el.dataset.card !== want[i][0])) {
      cardsEl.replaceChildren();
      for (const [key, title] of want) {
        const div = document.createElement('div');
        div.dataset.card = key;
        div.innerHTML = '<span>' + title + '</span><b></b><i></i>';
        cardsEl.appendChild(div);
        cards[key] = div;
      }
      for (const key of Object.keys(cards)) if (!want.some(w => w[0] === key)) cards[key] = null;
    }
    field('cpu0-legend').hidden = esp8266;
    field('cpu1-legend').hidden = !hasCpu1;
    field('cpu-plot-title').textContent = esp8266 ? 'Занятость приложения' : 'Загрузка CPU';
    field('application-note').hidden = !esp8266;
    plots[0].setAttribute('aria-label', esp8266 ? 'Занятость приложения от 0 до 100 %' : 'Загрузка ядер от 0 до 100 %');
    field('cpu-plot').hidden = !hasCpu0 && !esp8266;
    field('cpu-plot').parentElement.classList.toggle('single-plot', !hasCpu0 && !esp8266);
  }

  function setCard(key, value, unit, percent, color) {
    const card = cards[key];
    if (!card) return;
    card.querySelector('b').innerHTML = value === null ? missing :
      value.toLocaleString('ru-RU') + (unit ? ' <span class="sys-unit">' + unit + '</span>' : '');
    const bar = card.querySelector('i');
    bar.style.setProperty('--level', Math.min(100, percent || 0) + '%');
    bar.style.setProperty('--ink', color);
    bar.hidden = percent == null;
  }

  function draw() {
    const now = Date.now();
    const layer = pickHistoryLayer(history, historyWindow);
    const res = layer.bucketMs ? (layer.bucketMs >= 60000 ? 'res 60 с · min/max/среднее' : 'res 30 с · min/max/среднее') : 'res 5 с · raw';
    field('history-res').textContent = res + (layer.samples.length ? ' · ' + layer.samples.length + ' точек' : ' · накапливается');
    const cpuSeries = statusData.chip_model === 'ESP8266' ? application :
      cpuCoreCount(statusData) === 2 ? cores : cores.slice(0, 1);
    if (!field('cpu-plot').hidden) drawHistory(plots[0], layer.samples, now, cpuSeries, 100, '%', { windowSeconds: historyWindow });
    drawHistory(plots[1], layer.samples, now, memory, null, 'КиБ', { windowSeconds: historyWindow });
  }

  function update(status, error, delay, received) {
    const esp8266 = status.chip_model === 'ESP8266' || info.flash_chip_revision === 'ESP8266' ||
      (error && statusData.chip_model === 'ESP8266');
    if (esp8266 && (status.chip_model !== 'ESP8266' || status.chip_cores !== 1))
      status = { ...status, chip_model: 'ESP8266', chip_cores: 1 };
    statusData = status;
    statusTime = error || infoOnly ? null : received;
    download.disabled = statusTime == null && infoTime == null;
    if (!perfBlock) perfBlock = field('perf');
    if (!error && status.module_timing === true && !closeTiming)
      closeTiming = renderModuleTiming(perfBlock, esp8266);
    if (!error && status.module_timing !== true && closeTiming) {
      closeTiming();
      closeTiming = null;
    }
    const point = sample(status, received);
    appendSample(history, point);
    clearTimeout(historySaveTimer);
    historySaveTimer = setTimeout(() => saveStoredHistory(history), 1500);
    const total = number(status.internal_heap_total);
    const warnings = [];
    if (error) warnings.push(error);
    if (!error && Date.now() - received > 7500) warnings.push('Замер статуса устарел.');
    if (info.http_low_memory) warnings.push('Мало памяти. Контроллер сократил ответ /info.');
    if (!infoTime) warnings.push('Сведения /info недоступны.');
    if (!esp8266 && limited && (info.http_low_memory || number(info.dma_heap_free) !== null || number(info.dma_heap_largest) !== null)) warnings.push('Мало памяти DMA. Передача WebSocket может быть ограничена.');
    if (status.brownout_reset === 'yes') warnings.push('Последний сброс вызвало падение напряжения.');
    if (!error && esp8266 && point.appBusy === null) warnings.push('Нет данных о занятости приложения.');
    if (!error && !esp8266 && !Array.isArray(status.cpu_percent)) warnings.push('Прошивка не передаёт загрузку CPU.');
    const connected = ws.ws?.readyState === WebSocket.OPEN;
    note.textContent = warnings.join(' · ');
    note.hidden = !warnings.length;

    // Хедер
    field('board').textContent = status.chip_model || (esp8266 ? 'ESP8266' : 'Контроллер');
    const uptimeSec = typeof status.uptime === 'string' && /^\d+ s$/.test(status.uptime) ? parseInt(status.uptime, 10) : null;
    const subParts = [];
    if (info.version) subParts.push('Прошивка ' + info.version);
    if (status.efuse_mac) subParts.push(status.efuse_mac);
    field('board-sub').textContent = subParts.join(' · ');
    const badge = field('status-badge');
    let state = 'ok', text;
    if (!connected) { state = 'warn'; text = 'Нет связи WebSocket'; }
    else if (status.network === 'offline') { state = 'err'; text = 'Сеть отключена'; }
    else if (status.brownout_reset === 'yes') { state = 'warn'; text = 'Был brownout · аптайм ' + (uptimeText(uptimeSec) || '—'); }
    else if (uptimeSec !== null) { text = 'На связи · аптайм ' + uptimeText(uptimeSec); }
    else { text = 'На связи'; }
    badge.hidden = false;
    badge.dataset.kind = state;
    badge.textContent = text;
    const meta = [];
    if (lastSuccess) meta.push((error ? 'Данные устарели · ' : 'Статус · ') + timeLabel(lastSuccess));
    meta.push('опрос каждые ' + delay / 1000 + ' с');
    meta.push('WS · ' + (connected ? 'подключён' : 'нет связи'));
    field('meta').textContent = meta.join(' · ');

    // Карточки
    const cpu0Val = number(point.cpu0);
    const cpu1Val = number(point.cpu1);
    const ramVal = point.ram;
    const tempRaw = status.chip_temperature;
    const tempVal = !esp8266 && /^-?\d+(\.\d+)?$/.test(tempRaw) ? Number(tempRaw) : null;
    ensureCards(!esp8266, !esp8266 && cpuCoreCount(status) === 2, tempVal !== null, esp8266);
    setCard('cpu0', cpu0Val, '%', cpu0Val, cores[0].color);
    setCard('cpu1', cpu1Val, '%', cpu1Val, cores[1].color);
    setCard('appBusy', point.appBusy ?? null, '%', point.appBusy, application[0].color);
    setCard('ram', ramVal === null ? null : Math.round(ramVal * 10) / 10, 'КиБ',
      total && ramVal !== null ? ramVal * 102400 / total : null, memory[0].color);
    setCard('temp', tempVal, '°C', tempVal !== null ? Math.min(100, Math.max(0, tempVal)) : null, '#BA7517');

    // Производительность
    const windowRows = (label, values) => {
      if (!Array.isArray(values) || values.length !== 4 || !values.every(Number.isInteger)) return [];
      const [peak, avg, slow, stalled] = values;
      return [
        [label + ' · 60 с', 'пик ' + format(peak, 'мкс') + ', ср ' + format(avg, 'мкс')],
        [label + ' свыше 50 / 250 мс', slow + ' / ' + stalled]
      ];
    };
    const perf = [
      ...(!esp8266 || number(status.loop_processing_us) !== null ? [['Обработка', format(status.loop_processing_us, 'мкс')]] : []),
      ...(!esp8266 || number(status.loop_main_us) !== null ? [['Основной цикл', format(status.loop_main_us, 'мкс')]] : []),
      ...windowRows('Обработка', status.processing_60s),
      ...windowRows('Основной цикл', status.main_60s)
    ];
    if (Number.isInteger(status.http_requests)) {
      perf.push(['HTTP запросов', status.http_requests.toLocaleString('ru-RU')]);
      perf.push(['HTTP последний / пик', format(status.http_last_us, 'мкс') + ' / ' + format(status.http_peak_us, 'мкс')]);
    }
    if (Number.isInteger(status.publication_queue_full)) perf.push(['Очередь публикаций · полных', status.publication_queue_full]);
    if (uint32(status.publication_address_errors) !== null) perf.push(['Ошибки адресации публикаций', status.publication_address_errors]);
    if (Number.isInteger(status.socket_queue_full)) perf.push(['Очередь WebSocket · полных', status.socket_queue_full]);
    perfBlock.hidden = false;
    rows('device', perf.length ? perf : [['Статистика производительности', missing]]);

    // Соединения — показываем только доступное
    const connRows = [];
    const connSubBits = [];
    if (status.ethernet_link) {
      connRows.push(['Ethernet', status.ethernet_link === 'UP' ? 'UP' : 'DOWN', status.ethernet_link === 'UP' ? 'ok' : 'err']);
      connSubBits.push('Ethernet');
    }
    const rssi = rssiDbm(status.rssi_dbm);
    const hasRssi = rssi !== null || (info.ssid && /^-?\d+$/.test(info.rssi) && (!esp8266 || status.network !== 'offline'));
    const validChannel = value => Number.isInteger(value) && value > 0;
    const phyModes = ['802.11a', '802.11b', '802.11g', '802.11n', '802.11ac', '802.11ax'];
    const phySources = ['negotiated', 'configured'];
    const apModesText = value => typeof value === 'string' ? value.trim() : '';
    const wifiChannel = [status.wifi_channel, info.wifi_channel].find(validChannel);
    const wifiPhyData = [status, info].find(data => phyModes.includes(data.wifi_phy_mode));
    const wifiPhy = wifiPhyData?.wifi_phy_mode;
    const wifiSource = phySources.includes(wifiPhyData?.wifi_phy_source) ? wifiPhyData.wifi_phy_source : '';
    const apModes = apModesText(status.wifi_ap_modes) || apModesText(info.wifi_ap_modes);
    if (hasRssi) {
      connRows.push(['Wi-Fi' + (info.ssid ? ' · ' + info.ssid : ''), (rssi ?? info.rssi) + ' дБм']);
    }
    if (wifiChannel) connRows.push(['Канал Wi-Fi', wifiChannel]);
    if (wifiPhy) {
      const label = wifiSource === 'negotiated' ? 'Согласованный режим PHY Wi-Fi' :
        wifiSource === 'configured' ? 'Настроенный режим PHY Wi-Fi' : 'Режим PHY Wi-Fi';
      connRows.push([label, wifiPhy]);
    }
    if (apModes) connRows.push(['Режимы PHY точки доступа', apModes]);
    if (hasRssi || wifiChannel || wifiPhy || apModes) connSubBits.push('Wi-Fi');
    connRows.push(['WebSocket', connected ? 'подключён' : 'нет связи', connected ? 'ok' : 'err']);
    if (uint32(status.web_socket_clients) !== null) connRows.push(['Клиенты WebSocket', status.web_socket_clients]);
    connSubBits.push('WebSocket');
    const hasMqtt = status.mqtt && status.mqtt !== 'disabled';
    if (hasMqtt) {
      connRows.push(['MQTT', ({ connected: 'На связи', offline: 'Нет связи' })[status.mqtt] || status.mqtt,
        status.mqtt === 'connected' ? 'ok' : 'err']);
      if (Number.isInteger(status.mqtt_attempts)) connRows.push(['MQTT попыток подключения', status.mqtt_attempts]);
      connSubBits.push('MQTT');
    }
    field('conn-sub').textContent = connSubBits.length ? ' · ' + connSubBits.join(', ') : '';
    rows('connections', connRows);

    const mqtt = hasMqtt ? mqttStats(status.mqtt_stats) : null;
    field('mqtt-panel').hidden = !mqtt;
    rows('mqtt-stats', mqtt ? [
      ['Отправлено', mqtt.sent], ['Получено', mqtt.received],
      ['Передано данных', formatBytes(mqtt.sent_bytes)], ['Принято данных', formatBytes(mqtt.received_bytes)],
      ['Ошибки публикации', mqtt.errors], ['Повторные подключения', mqtt.reconnects],
      ['Максимум публикаций за 1 с', mqtt.peak_per_second],
      ...(mqtt.ot_skipped === undefined ? [] : [['Пропущено повторов OpenTherm HA', mqtt.ot_skipped]])
    ] : []);

    // LittleFS
    const storage = storageSummary(status.storage);
    field('storage-panel').hidden = false;
    field('breakdown').hidden = !storage;
    if (storage) {
      const { total: stotal, used, saved, bytes, age, seconds, checked, groups, sum } = storage;
      const volume = (count, size) => count + ' / ' + formatBytes(size);
      rows('storage', [
        ['Всего', formatBytes(stotal)], ['Занято', formatBytes(used)],
        ['Свободно', formatBytes(stotal === null ? null : stotal - used)],
        ['Замер места', stotal === null ? missing : checked + ' с назад'],
        ['Сохранения с запуска', volume(sum[1], sum[2])],
        ['За час · охват ' + seconds + ' с', volume(saved, bytes)],
        ['Пропуски / ошибки', sum[3] + ' / ' + sum[4]],
        ['Последняя запись', age === null ? 'Ещё не было' : age + ' с назад']
      ]);
      renderStorageGroups(field('groups'), groups);
    } else {
      rows('storage', [['Статистика записи', missing]]);
      field('groups').replaceChildren();
    }

    // Память и стек — PSRAM только если есть
    const pools = [['RAM', status, 'internal_heap']];
    if (!esp8266) pools.push(['DMA', info, 'dma_heap']);
    if (!esp8266 && number(status.psram_total)) pools.push(['PSRAM', status, 'psram']);
    const heaps = [];
    for (const [label, data, key] of pools) {
      const free = data[key + '_free'] ?? (key === 'internal_heap' && /^\d+$/.test(status.heap) && Number.isSafeInteger(+status.heap) ? +status.heap : null);
      const minTitle = key === 'internal_heap' && status.internal_heap_min_sampled === true ? 'выборочный минимум' : 'минимум';
      for (const [suffix, title] of [['total', 'всего'], ['free', 'свободно'], ['min', minTitle], ['largest', 'крупнейший блок']]) {
        const value = suffix === 'free' ? free : data[key + '_' + suffix];
        if (!esp8266 || number(value) !== null) heaps.push([label + ' · ' + title, formatBytes(value)]);
      }
      const index = fragmentation(free, data[key + '_largest']);
      if (index !== null) heaps.push([label + ' · индекс фрагментации', format(index, '%')]);
    }
    if (esp8266 && number(status.loop_stack_min) !== null) heaps.push(['Мин. запас стека', formatBytes(status.loop_stack_min)]);
    if (!esp8266 && number(info.loop_core0_stack_min) !== null) heaps.push(['Мин. запас стека 0', formatBytes(info.loop_core0_stack_min)]);
    if (!esp8266 && number(info.loop_core1_stack_min) !== null) heaps.push(['Мин. запас стека 1', formatBytes(info.loop_core1_stack_min)]);
    if (!esp8266 && infoTime) heaps.push(['Замер DMA и стека', timeLabel(infoTime)]);
    field('dma-note').hidden = esp8266;
    rows('heaps', heaps);

    // Железо и загрузка
    const hw = [];
    const hardware = hardwareInfo(status);
    if (status.chip_model) hw.push(['Модель чипа', status.chip_model]);
    const revCore = [];
    if (status.chip_revision != null) revCore.push('ревизия ' + status.chip_revision);
    if (status.chip_cores != null) revCore.push(status.chip_cores + ' ядр.');
    if (revCore.length) hw.push(['Чип', revCore.join(' · ')]);
    if (hardware.cpu_freq_mhz !== undefined) hw.push(['Частота CPU', format(hardware.cpu_freq_mhz, 'МГц')]);
    if (hardware.flash_size_bytes !== undefined) hw.push(['Flash · всего', formatBytes(hardware.flash_size_bytes)]);
    if (hardware.sketch_size_bytes !== undefined) hw.push(['Размер прошивки', formatBytes(hardware.sketch_size_bytes)]);
    const slotLabel = label => label ? ' · ' + label : '';
    const exactBytes = size => size < 1024 ? formatBytes(size) : formatBytes(size) + ' (' + format(size, 'Б') + ')';
    if (hardware.ota_running_size_bytes !== undefined) {
      hw.push(['Активный раздел' + slotLabel(hardware.ota_running_label), exactBytes(hardware.ota_running_size_bytes)]);
      if (hardware.sketch_size_bytes !== undefined && hardware.ota_running_size_bytes >= hardware.sketch_size_bytes)
        hw.push(['Резерв активного раздела', exactBytes(hardware.ota_running_size_bytes - hardware.sketch_size_bytes)]);
    }
    if (hardware.ota_next_size_bytes !== undefined)
      hw.push(['Следующий OTA-раздел' + slotLabel(hardware.ota_next_label), exactBytes(hardware.ota_next_size_bytes)]);
    else if (hardware.sketch_free_bytes !== undefined) hw.push(['Место для OTA', exactBytes(hardware.sketch_free_bytes)]);
    field('ota-note').hidden = hardware.ota_next_size_bytes === undefined;
    if (hardware.sdk_version !== undefined) hw.push(['Версия SDK', hardware.sdk_version]);
    if (status.efuse_mac) hw.push(['eFuse MAC', status.efuse_mac]);
    if (!esp8266 || status.reset_reason != null) hw.push(['Причина последнего сброса', resetReason(status)]);
    if (Number.isInteger(status.boot_stage)) hw.push(['Этап предыдущей загрузки', bootStages[status.boot_stage] || bootStages[0]]);
    if (uptimeSec !== null) hw.push(['Время работы', uptimeText(uptimeSec)]);
    if (status.brownout_reset) hw.push(['Brownout', status.brownout_reset === 'yes' ? 'Да' : 'Нет',
      status.brownout_reset === 'yes' ? 'err' : 'ok']);
    rows('hardware', hw.length ? hw : [['Параметры устройства', missing]]);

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
    clearTimeout(historySaveTimer);
    saveStoredHistory(history);
    window.removeEventListener('resize', draw);
    xhr?.abort?.();
  };
}
