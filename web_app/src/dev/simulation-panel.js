import { selectDevice, watchRules, request } from './device'
import { importScenario, parseScenarioJSON, simulate } from './simulator.mjs'

const sensor = 'lroom.temperature', gpio = 'lgpio.4';
const examples = [
  {
    group: { id: 'rewriter-0', mode: [sensor, 'lheat'], mode_type: [15, 15], mode_param: [
      { operation: 0, low: 19, high: 22, addr_out: 'lheat' },
      { operation: 1, interval_ms: 500, addr_out: gpio }
    ] },
    events: [[0, sensor, 18], [500, sensor, 23], [1100, sensor, 21], [2000, sensor, 19]]
  },
  {
    group: { id: 'rewriter-0', mode: [sensor], mode_type: [15],
      mode_param: [{ operation: 6, interval_ms: 700, addr_out: 'lalarm' }] },
    events: [[0, sensor, 21], [300, sensor, null], [1400, sensor, 22]]
  },
  {
    group: { id: 'rewriter-0', mode: ['lbutton', 'lbutton'], mode_type: [1, 2],
      mode_param: [{ addr_out: gpio, delay: 300 }, { addr_out: 'lgpio.5' }] },
    events: [[0, 'lbutton', 0], [500, 'lbutton', 255], [700, 'lbutton', 0]]
  }
];

let activeClock;

export function attachClock(dialog) {
  if (!activeClock || !dialog.parentNode) return;
  const { panel, bar, drawer, drawSignals } = activeClock;
  const controls = panel.querySelectorAll('select,button');
  for (const control of controls) {
    control.disabled = true;
    control.title = 'Сначала завершите редактирование схемы';
  }
  drawer.open = false;
  dialog.querySelector('.tools').after(bar);
  drawSignals();
  function restore() {
    observer.disconnect();
    dialog.removeEventListener('close', restore);
    if (bar.parentNode !== dialog) return;
    drawer.open = false;
    for (const control of controls) {
      control.disabled = false;
      control.removeAttribute('title');
    }
    panel.after(bar);
    drawSignals();
  }
  // Navigation may detach the dialog without firing close.
  const observer = new MutationObserver(() => {
    if (!dialog.isConnected) restore();
  });
  observer.observe(document.body, { childList: true, subtree: true });
  dialog.addEventListener('close', restore);
}

export function mountSimulation(panel, scenario, openDiagram) {
  const bar = document.createElement('div');
  bar.className = 'simulation';
  bar.innerHTML = `
    <style>
      .simulation { display:flex;align-items:center;justify-content:center;flex-wrap:wrap;gap:5px;
        background:#102f42;color:white;font:14px/1.3 sans-serif;padding:5px;position:sticky;top:0;z-index:1001 }
      .simulation button,.simulation select,.simulation summary,.simulation input {
        font:inherit;cursor:pointer;max-width:100%;margin:0;width:auto;padding:5px 7px;
        border:0;border-radius:4px;background:white;color:#134664;box-sizing:border-box }
      .simulation .last-command { max-width:100%;overflow:hidden;text-overflow:ellipsis;white-space:nowrap;color:#89e0cb }
      .simulation output { font-variant-numeric:tabular-nums }
      .automation-editor > .simulation { flex:none;position:relative;padding:3px;gap:4px;font-size:13px }
      .automation-editor > .simulation label { display:none }
      .automation-editor > .simulation > strong:first-of-type::after { content:' · сохранённая копия' }
      #diagrams .automation-editor > .simulation select,#diagrams .automation-editor > .simulation button {
        color:#134664;background:white;
        width:auto;max-width:100%;padding:4px 8px;min-height:28px;font:inherit;margin:0;
      }
      .simulation summary { background:#89e0cb }
      .simulation .drawer { position:absolute;right:0;top:100%;max-height:61dvh;
        width:min(440px,100%);padding:12px;overflow:auto;box-sizing:border-box;background:#163d54;
        display:grid;gap:8px;box-shadow:0 6px 18px #102f4250 }
      .simulation textarea { width:100%;height:94px;font:13px monospace;box-sizing:border-box }
      .simulation pre { margin:0;min-height:45px;max-height:150px;overflow:auto;white-space:pre-wrap;overflow-wrap:anywhere }
      .simulation [role=status] { color:#ffe697;overflow-wrap:anywhere }
      .world button.signal[data-simulation] small { display:none!important }
      .world button.signal[data-simulation]::after { content:attr(data-simulation);display:block;
        font:bold 15px/23px monospace;padding:0 10px;background:#006051;color:white;overflow:hidden;text-overflow:ellipsis }
    </style>
    <strong>Симуляция</strong><output>0 мс</output>
    <button>Пуск</button><button>Шаг</button><button>Сброс</button><button>Повтор</button>
    <select aria-label="Скорость времени"><option>0.25×</option><option selected>1×</option><option>4×</option><option>16×</option></select>
    <span class="last-command"></span>
    <details><summary>Сценарий и журнал</summary><div class="drawer">
      <label>Устройство <select><option>Копия вкладки</option><option>Термостат</option>
        <option>Обрыв датчика</option><option>Кнопка и GPIO</option><option disabled>Из файла</option></select></label>
      <label>Обезличенный JSON <input type="file" accept=".json"></label>
      <label>При совпадении времени
        <select><option>Отправить команду таймера до входа</option><option>Отправить команду после входа</option></select>
      </label>
      <div>События [мс, локальный адрес, число]. Для потери данных укажите null. Нажмите «Повтор» после изменения.</div>
      <textarea aria-label="Виртуальные события" spellcheck="false">[]</textarea>
      <div role="status"></div>
      <strong>Сигналы</strong><pre></pre>
      <strong>Команды · последние 50</strong><pre></pre>
    </div></details>`;
  panel.after(bar);
  const [speed, device, order] = bar.querySelectorAll('select');
  const [play, step, reset, replay] = bar.querySelectorAll('button');
  const [values, log] = bar.querySelectorAll('pre');
  const clock = bar.querySelector('output');
  const lastCommand = bar.querySelector('.last-command');
  const status = bar.querySelector('[role=status]');
  const area = bar.querySelector('textarea');
  const file = bar.querySelector('input');
  const drawer = bar.querySelector('details');
  let group, engine, timer, last, revision = 0, selected = 0;

  let displayed = false;
  function drawSignals() {
    if (!engine?.values.size && !displayed) return;
    displayed = !!engine?.values.size;
    for (const node of document.querySelectorAll('.world .signal[data-node]')) {
      const value = engine?.values.get(node.dataset.node.slice(2));
      if (value === undefined) delete node.dataset.simulation;
      else {
        const label = value === null ? 'Нет данных' : 'SIM · ' + value;
        if (node.dataset.simulation !== label) node.dataset.simulation = label;
      }
    }
  }
  function draw() {
    clock.textContent = (engine?.now ?? 0) + ' мс';
    const command = engine?.commands.at(-1);
    if (command) {
      const [ms, key, value] = command;
      const state = /^lgpio\.\d+$/.test(key) && (value === 255 || value === 0) ?
        (value ? 'включён · ' : 'выключен · ') : '';
      lastCommand.textContent = ms + ' мс · ' + key + ' · ' + state + value;
    } else lastCommand.textContent = '';
    log.textContent = engine?.commands.slice(-50).reverse().map(row => row.join('  ')).join('\n') || 'Нет команд';
    values.textContent = engine ? [...engine.values].slice(-50).map(([key, value]) =>
      key + ' = ' + (value ?? 'Нет данных')).join('\n') || 'Нет входов' : '';
    drawSignals();
  }
  function pause() {
    clearInterval(timer);
    timer = null;
    play.textContent = 'Пуск';
  }
  function run(action) {
    try {
      action();
    } catch (error) {
      pause();
      drawer.open = true;
      status.textContent = error instanceof SyntaxError ? 'Некорректный JSON' : error.message;
    }
    draw();
  }
  function restart() {
    pause();
    engine = null;
    if (scenario.value !== 'normal' || !group) throw new Error('Выберите штатный режим и устройство');
    engine = simulate(group, parseScenarioJSON(area.value), order.selectedIndex === 1);
    status.textContent = engine.skipped.length ? 'Не выполняются блоки ' + engine.skipped.slice(0, 20).join(', ') +
      '. Поддержаны 1, 2, 15, 16 с локальным выходом без условий if и publish_value.' : 'Только локальные команды';
  }
  function start() {
    if (!engine) restart();
    last = performance.now();
    play.textContent = 'Пауза';
    timer = setInterval(() => run(() => {
      const now = performance.now();
      engine.advance(engine.now + Math.round((now - last) * parseFloat(speed.value)));
      last = now;
      if (!Number.isFinite(engine.next())) pause();
    }), 80);
  }
  play.onclick = () => run(() => timer ? pause() : start());
  reset.onclick = () => run(restart);
  replay.onclick = () => run(() => { restart(); start(); });
  step.onclick = () => run(() => {
    pause();
    if (!engine) restart();
    const at = engine.next();
    engine.advance(Number.isFinite(at) ? at : engine.now + 100);
  });
  area.oninput = () => {
    pause();
    engine = null;
    draw();
  };
  order.onchange = () => run(restart);
  function checkDeviceChange() {
    if (document.querySelector('.automation-editor')) throw new Error('Сначала завершите редактирование схемы');
  }
  function load(data, index) {
    checkDeviceChange();
    const copy = importScenario(data);
    if (scenario.value !== 'normal') throw new Error('Сначала выберите штатный режим');
    revision++;
    selectDevice(copy.group);
    selected = device.selectedIndex = index;
    group = copy.group;
    area.value = JSON.stringify(copy.events).replaceAll('],[', '],\n[');
    restart();
    drawer.open = false;
    openDiagram();
  }
  function readCopy(open) {
    const generation = ++revision;
    pause();
    selected = device.selectedIndex = 0;
    group = engine = null;
    area.value = '[]';
    selectDevice(null);
    draw();
    if (scenario.value !== 'normal') {
      status.textContent = 'Выберите штатный режим';
      return;
    }
    request('/rewriter-0', '', text => {
      if (generation !== revision) return;
      run(() => {
        group = JSON.parse(text);
        restart();
        if (open) {
          drawer.open = false;
          openDiagram();
        }
      });
    }, () => {
      if (generation === revision) status.textContent = 'Модель недоступна';
    });
  }
  device.onchange = () => run(() => {
    const index = device.selectedIndex;
    device.selectedIndex = selected;
    checkDeviceChange();
    if (!index) readCopy(true);
    else load(examples[index - 1], index);
  });
  file.onchange = async () => {
    const source = file.files[0];
    file.value = '';
    if (!source) return;
    const generation = ++revision;
    if (source.size > 262144) return run(() => { throw new Error('Файл больше 256 КиБ'); });
    try {
      const data = await source.text();
      if (generation === revision) run(() => load(parseScenarioJSON(data), 4));
    } catch {
      status.textContent = 'Не удалось прочитать файл';
    }
  };
  watchRules(updated => {
    revision++;
    group = updated;
    run(restart);
  });
  scenario.addEventListener('change', () => readCopy(false));
  // The existing panel owns one heartbeat for the lifetime of this page.
  activeClock = { panel, bar, drawer, drawSignals };
  readCopy(false);
  return drawSignals;
}
