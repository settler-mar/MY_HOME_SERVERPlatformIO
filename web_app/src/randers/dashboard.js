import { getPost } from '../ajax.js';
import ws from '../ws.js';
import { cpuCoreCount, infoStatus, parseReply, sample } from '../system.mjs';
import { render_grid } from './grid.js';

export function renderDashboard(root, data, url) {
  root.innerHTML = `<div class="dashboard">
    <div class="dash-status"><span></span><span>CPU — · RAM —</span></div>
    <div class="dash-alerts" role="status"></div>
    <div class="dash-tabs"><button>Избранное</button><button>Все значения</button></div>
    <div class="dash-empty">Загрузка…</div>
    <div class="grid_wrap"></div>
  </div>`;
  const [connection, metrics] = root.querySelectorAll('.dash-status span');
  const alerts = root.querySelector('.dash-alerts');
  const [favorites, all] = root.querySelectorAll('.dash-tabs button');
  const empty = root.querySelector('.dash-empty');
  let grid = root.querySelector('.grid_wrap');
  const key = 'my-home.dashboard.' + location.host;
  let saved;
  try { saved = JSON.parse(localStorage.getItem(key)); } catch {}
  const selected = new Set(Array.isArray(saved?.ids) ? saved.ids : []);
  let onlyFavorites = saved?.favorites ?? selected.size > 0;
  let cards = [], loaded = false, stopped = false;
  let online = ws.ws?.readyState === WebSocket.OPEN;
  let stale = !online;
  let valuesRequest, statusRequest, timer, generation = 0;
  let statusError = '', storageError = '';
  const problems = new Map();

  function warnings() {
    alerts.replaceChildren();
    function add(text, href = '#system') {
      const link = document.createElement('a');
      link.textContent = text;
      link.href = href;
      alerts.append(link);
    }
    connection.textContent = online ? 'WebSocket подключён' : 'Нет связи WebSocket';
    grid.inert = !online || stale;
    if (grid.inert) add('Данные могут устареть. Управление отключено.');
    if (statusError) add(statusError);
    for (const [code, item] of problems) {
      const hash = item.href?.replace(/^\//, '');
      add((item.title || code) + ' · ' + code + ' — нет связи',
        hash?.startsWith('#') ? hash : '#signals');
    }
    if (storageError) alerts.append(storageError);
    alerts.hidden = !alerts.childNodes.length;
  }

  function show() {
    let count = 0;
    for (const { card, id, star } of cards) {
      const chosen = selected.has(id);
      if (chosen) count++;
      card.hidden = onlyFavorites && !chosen;
      star.textContent = chosen ? '★' : '☆';
      star.setAttribute('aria-pressed', chosen);
    }
    favorites.textContent = 'Избранное · ' + count;
    all.textContent = 'Все значения · ' + cards.length;
    favorites.setAttribute('aria-pressed', onlyFavorites);
    all.setAttribute('aria-pressed', !onlyFavorites);
    if (!loaded) return;
    empty.hidden = cards.length > 0 && (!onlyFavorites || count > 0);
    empty.textContent = cards.length ? 'В избранном пока пусто. Отметьте карточки звёздочкой. ' : 'Устройство не передало значений.';
    if (cards.length && !empty.hidden) {
      const choose = document.createElement('button');
      choose.textContent = 'Выбрать карточки';
      choose.onclick = all.onclick;
      empty.append(choose);
    }
  }

  function save(favoritesView) {
    onlyFavorites = favoritesView;
    try {
      localStorage.setItem(key, JSON.stringify({ favorites: onlyFavorites, ids: [...selected] }));
    } catch {
      storageError = 'Браузер не сохранил выбор.';
      warnings();
    }
    show();
  }
  favorites.onclick = () => save(true);
  all.onclick = () => save(false);

  function display(items) {
    ws.unsubscribe();
    problems.clear();
    const next = render_grid('main', data, items, url);
    grid.replaceWith(next);
    grid = next;
    // Не ставь команду в очередь, если поле потеряло фокус при обрыве.
    function guard(event) {
      if (online && !stale && ws.ws?.readyState === WebSocket.OPEN) return;
      event.preventDefault();
      event.stopImmediatePropagation();
    }
    grid.addEventListener('change', guard, true);
    grid.addEventListener('click', guard, true);
    cards = items.map((item, index) => {
      const card = grid.children[index];
      const fields = Array.isArray(item.data) ? item.data : [item];
      const id = JSON.stringify([item.href, item.code || fields[0]?.code || item.title]);
      const star = document.createElement('button');
      star.className = 'dash-star';
      star.setAttribute('aria-label', 'Избранное · ' + (item.title || item.code || index + 1));
      star.onclick = () => {
        if (selected.has(id)) selected.delete(id);
        else selected.add(id);
        save(onlyFavorites);
      };
      card.prepend(star);
      for (const field of fields) {
        if (!/\.online(?:\.\d+)?$/.test(field.code)) continue;
        function update(value) {
          if (/^(0|false|offline|error|нет связи)$/i.test(value)) problems.set(field.code, item);
          else problems.delete(field.code);
        }
        update(field.val);
        ws.subscribe(field.code, value => { update(value); warnings(); });
      }
      return { card, id, star };
    });
    loaded = true;
    stale = !online;
    show();
    warnings();
  }

  function load() {
    const current = ++generation;
    statusRequest?.abort?.();
    clearTimeout(timer);
    valuesRequest?.abort?.();
    let done = false;
    function fail() {
      if (stopped || done || generation !== current) return;
      done = true;
      stale = true;
      loaded = false;
      empty.hidden = false;
      empty.textContent = 'Не удалось получить значения. ';
      const retry = document.createElement('button');
      retry.textContent = 'Повторить';
      retry.onclick = load;
      empty.append(retry);
      warnings();
      poll();
    }
    valuesRequest = getPost(url, '', text => {
      if (stopped || done || generation !== current) return;
      let items;
      try { items = JSON.parse(text); } catch { return fail(); }
      if (!Array.isArray(items)) return fail();
      done = true;
      display(items.flat(Infinity).filter(Boolean));
      poll();
    }, 'GET', fail, 0);
  }

  let infoOnly = false;
  function poll() {
    const current = generation;
    let done = false;
    function finish(text) {
      if (stopped || done || current !== generation) return;
      done = true;
      const data = parseReply(infoOnly ? '/info' : '/status', text);
      const status = infoOnly && data ? infoStatus(data) : data;
      const { cpu0, cpu1, ram } = sample(status || {});
      const cpu = (cpuCoreCount(status || {}) === 2 ? [cpu0, cpu1] : [cpu0]).map(v => v === null ? '—' : v + ' %');
      metrics.textContent = 'CPU ' + cpu.join(' / ') + ' · RAM ' + (ram === null ? '—' : Math.round(ram) + ' КиБ');
      if (infoOnly) metrics.textContent = status?.heap ? 'Свободно в heap · ' + Math.round(status.heap / 1024) + ' КиБ' : 'Нет замера';
      statusError = !status ? 'Нет системных данных' : status.network === 'offline' ? 'Сеть отключена' : '';
      warnings();
      timer = setTimeout(poll, status ? 10000 : 15000);
    }
    // GET /status возвращает данные LittleFS. Пустой POST читает метрики.
    if (infoOnly) {
      statusRequest = getPost('/info', '', finish, 'GET', () => finish(null), 0);
      return;
    }
    statusRequest = getPost('/status', '', finish, 'POST', code => {
      if (code !== 404) return finish(null);
      if (stopped || current !== generation || done) return;
      infoOnly = true;
      poll();
    }, 0);
  }

  ws.onConnection = connected => {
    online = connected;
    if (!connected) stale = true;
    else if (stale) load();
    warnings();
  };
  show();
  warnings();
  load();
  return () => {
    stopped = true;
    ws.onConnection = null;
    clearTimeout(timer);
    valuesRequest?.abort?.();
    statusRequest?.abort?.();
  };
}
