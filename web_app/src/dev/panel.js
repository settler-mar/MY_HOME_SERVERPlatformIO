import { getPost } from '../ajax';
import spa from '../spa';
import { mountSimulation } from './simulation-panel';
import { connected, reset, setScenario } from './device';

export function mount() {
  const panel = document.createElement('aside');
  panel.style.cssText = 'background:#102f42;color:white;padding:4px 8px;display:flex;flex-wrap:wrap;align-items:center;justify-content:center;gap:4px 12px';
  panel.innerHTML = `
    <strong>MY_HOME · Локальная модель</strong>
    <select aria-label="Сценарий">
      <option value="normal">Штатный режим</option>
      <option value="many-values">500 датчиков</option>
      <option value="no-values">Нет значений</option>
      <option value="branches">Схема с циклом</option>
      <option value="chain">Цепь из 1 000 правил</option>
      <option value="empty">Без правил</option>
      <option value="legacy">Старая прошивка</option>
      <option value="psram">С PSRAM</option>
      <option value="low">Нехватка памяти</option>
      <option value="offline">Разрыв связи</option>
    </select>
    <output></output>
    <button type="button" style="margin:0;width:auto;padding:2px 10px;font:inherit;border-width:1px;border-radius:3px;cursor:pointer">Сбросить данные</button>
    <details><summary style="cursor:pointer">Ответы HTTP</summary><pre style="max-width:90vw;max-height:220px;overflow:auto"></pre></details>`;
  document.body.prepend(panel);

  const notice = document.createElement('div');
  notice.setAttribute('role', 'status');
  notice.style.cssText = 'position:fixed;bottom:20px;left:50%;transform:translateX(-50%);background:#102f42;color:white;padding:10px 16px;border:1px solid #81c13b;border-radius:4px;z-index:1000;font-size:14px';
  let hideNotice;
  // Legacy forms call showAlert after saving.
  window.showAlert = message => {
    clearTimeout(hideNotice);
    notice.textContent = message;
    document.body.appendChild(notice);
    hideNotice = setTimeout(() => notice.remove(), 4000);
  };

  const scenario = panel.querySelector('select');
  const output = panel.querySelector('output');
  const preview = panel.querySelector('pre');
  let lastConnection;
  let generation = 0;

  function update() {
    lastConnection = connected();
    const current = ++generation;
    const socket = lastConnection ? 'WS подключён' : 'WS отключён';
    const results = {};
    for (const path of ['/status', '/info']) {
      function show(status, body) {
        if (current !== generation) return;
        results[path] = { status, body };
        output.textContent = [socket, ...Object.entries(results).map(([url, result]) =>
          url + ' ' + (result.status || 'нет связи'))].join(' · ');
        preview.textContent = JSON.stringify(results, null, 2);
      }
      getPost(path, '', text => show(200, JSON.parse(text)), 'GET', show);
    }
  }

  scenario.onchange = () => {
    setScenario(scenario.value);
    update();
    if (location.hash !== '#system' && !['offline', 'low'].includes(scenario.value) && !document.querySelector('section.show form')) spa.onhashchange();
  };
  panel.querySelector('button').onclick = () => {
    reset();
    location.reload();
  };
  update();
  const drawSignals = mountSimulation(panel, scenario, () => {
    if (location.hash === '#diagrams') spa.onhashchange();
    else location.hash = '#diagrams';
  });
  setInterval(() => {
    if (lastConnection !== connected()) update();
    if (location.hash === '#diagrams') drawSignals();
  }, 250);
}
