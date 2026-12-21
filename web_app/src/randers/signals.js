import { matchesSignal } from './signal-search.js'
import { getPost } from '../ajax.js'
import { buildCatalog } from '../signals.mjs'
import { renderDiagrams } from './diagrams.js'

import { signalChart } from './signal-chart.js'
import { plottable } from '../signal-history.mjs'

function read(path) {
  return new Promise((resolve, reject) => {
    getPost(path, '', text => {
      try { resolve(JSON.parse(text)); }
      catch { reject(new Error(path + ' · ошибка JSON')); }
    }, path === '/status' ? 'POST' : 'GET', status => reject(new Error(path + ' · ' + (status ? 'HTTP ' + status : 'нет связи'))));
  });
}

function ruleIds(items, ids) {
  for (const item of items) {
    const match = /^\/?#(rewriter-\d+)$/.exec(item?.url);
    if (match) ids.add(match[1]);
    if (Array.isArray(item?.items)) ruleIds(item.items, ids);
  }
}

export function renderSignals(parent, current, diagrams = false) {
  parent.innerHTML = `
    <div class="catalog">
      <div class="tools">
        <input type="search" aria-label="Поиск сигнала" placeholder="Адрес, устройство, тип или название">
        <select aria-label="Фильтр сигналов">
          <option value="">Все сигналы</option>
          <option value="source">Источники</option>
          <option value="receiver">Получатели</option>
          <option value="unknown">Без описания</option>
          <option value="cycle">Возможные циклы</option>
        </select>
        <button type="button">Обновить</button>
      </div>
      <p role="status"></p>
      <small>Связи по конфигурации. Выберите адрес, чтобы перейти к сигналу. Фактическая доставка сообщений не проверяется.</small>
      <div class="results"></div>
    </div>`;
  const search = parent.querySelector('input');
  const filter = parent.querySelector('select');
  const refresh = parent.querySelector('button');
  const status = parent.querySelector('p');
  const results = parent.querySelector('.results');
  if (diagrams) {
    search.setAttribute('aria-label', 'Поиск правила');
    search.placeholder = 'Правило, устройство, тип или адрес';
    filter.setAttribute('aria-label', 'Фильтр правил');
    filter.innerHTML = `
      <option value="">Все правила</option>
      <option value="feedback">С обратной связью</option>
      <option value="unknown">Неизвестные блоки</option>`;
    parent.querySelector('small').textContent = 'Чтобы создать правило, выберите «Схема», затем «Добавить блок». Перетащите сигнал или выход на вход блока. Для удаления выберите блок или стрелку. Пунктир означает возможную обратную связь.';
  }
  let nodes = [];
  let summary;
  const chart = signalChart(results, () => nodes.filter(plottable));

  function add(container, tag, text) {
    const element = document.createElement(tag);
    element.textContent = text;
    container.appendChild(element);
    return element;
  }

  function follow(address) {
    search.value = address;
    filter.value = '';
    display(address);
    search.scrollIntoView({ block: 'center' });
  }

  function routes(card, name, edges) {
    if (!edges.length) return;
    const group = add(card, 'div', '');
    add(group, 'strong', name);
    for (const edge of edges) {
      const line = add(group, 'div', '');
      add(line, 'button', edge.address).onclick = () => follow(edge.address);
      add(line, 'small', edge.rule);
    }
  }

  function display(exact) {
    if (!summary) return;
    const query = search.value.trim().toLowerCase();
    const matches = nodes.filter(node => exact ? node.address === exact :
      (!filter.value || node[filter.value]) &&
      matchesSignal(node, query));
    status.textContent = summary + ' · Найдено ' + matches.length + ' из ' + nodes.length;
    results.replaceChildren();
    if (!matches.length) add(results, 'div', 'Нет совпадений');
    for (const node of matches) {
      const card = add(results, 'article', '');
      add(card, 'b', node.address);
      if (plottable(node)) add(card, 'button', 'График').onclick = event => chart.open(node, event.currentTarget);
      if (node.title) add(card, 'span', node.title);
      if (node.value != null) add(card, 'strong', String(node.value) + ' ' + node.unit);
      const meta = [
        node.source && 'Источник', node.receiver && 'Получатель', node.type,
        node.instance != null && 'Экземпляр ' + node.instance,
        node.channel != null && 'Канал ' + node.channel,
        node.value == null && node.unit, node.unknown && 'Нет описания',
        node.address.startsWith('m') && node.mqtt === 'disabled' && 'MQTT отключён'
      ];
      add(card, 'small', meta.filter(Boolean).join(' · '));
      if (node.readback) add(card, 'small', 'Ответ устройства · ' + node.readback);
      if (node.cycle) add(card, 'em', 'Возможный цикл');
      if (node.receivedAt != null) {
        const age = node.receivedAt - node.measuredAt;
        const known = Number.isFinite(node.measuredAt) && age >= 0;
        add(card, 'small', known ?
          'Измерено ' + new Date(node.measuredAt).toLocaleString() + ' · Возраст при получении ' + Math.floor(age / 1000) + ' с' :
          'Время измерения неизвестно');
      }
      routes(card, 'Источники', node.inputs);
      routes(card, 'Получатели', node.outputs);
    }
  }

  async function load(savedView) {
    chart.close();
    refresh.disabled = true;
    if (diagrams) {
      parent.querySelector('.views')?.remove();
      search.oninput = () => { delete search.dataset.address; };
      filter.onchange = null;
    }
    summary = '';
    results.replaceChildren();
    status.textContent = 'Чтение сигналов…';
    const warnings = [];
    const rules = [], originals = [];
    const ids = new Set();
    try {
      const values = await read('/values');
      const receivedAt = Date.now();
      if (!current()) return;
      if (!Array.isArray(values)) throw new Error('Неверный формат /values');
      const mqtt = await read('/status').then(data => data.mqtt).catch(() => null);
      if (!current()) return;
      try {
        ruleIds(await read('/nav.json'), ids);
      } catch { warnings.push('Меню недоступно. Список правил может быть неполным'); }
      for (const group of values) {
        const match = /^(?:\/?#|l)?(rewriter-\d+)-/.exec(group?.href || group?.code);
        if (match) ids.add(match[1]);
      }
      // Read one block at a time. A request with id would save the configuration.
      for (const id of ids) {
        if (!current()) return;
        try {
          const block = await read('/' + id);
          if (block?.id !== id || !Array.isArray(block.mode))
            throw new Error(id + ' · неполные данные');
          if (diagrams) originals.push(JSON.parse(JSON.stringify(block)));
          block.mode.forEach((address, i) => {
            try {
              const raw = block.mode_param?.[i];
              const params = typeof raw === 'string' ? JSON.parse(raw || '{}') : raw;
              if (typeof address !== 'string' || block.mode_type?.[i] == null ||
                  !params || typeof params !== 'object' || Array.isArray(params)) throw new Error();
              block.mode_param[i] = params;
            } catch {
              // Keep the original indices of subsequent rules.
              block.mode[i] = null;
              warnings.push(id + ' · ошибка в правиле ' + i);
            }
          });
          rules.push(block);
        } catch (error) { warnings.push(error.message); }
      }
      if (!current()) return;
      const catalog = buildCatalog({ id: location.host, values, receivedAt, rules, mqtt });
      nodes = catalog.nodes;
      const state = { disabled: 'отключён', offline: 'нет связи', connected: 'подключён' };
      summary = [location.host, 'Браузер получил значения в ' + new Date(receivedAt).toLocaleTimeString(),
        'MQTT ' + (state[mqtt] || 'без статуса'), 'Блоков ReSender ' + rules.length, ...warnings].join(' · ');
      if (diagrams) {
        renderDiagrams(results, catalog, search, filter, status, summary, load, savedView, chart,
          !warnings.length && { id: location.host, values, mqtt, rules: originals });
      } else display();
    } catch (error) {
      if (current()) status.textContent = 'Ошибка чтения. ' + error.message;
    } finally {
      refresh.disabled = false;
    }
  }

  if (!diagrams) search.oninput = filter.onchange = () => display();
  refresh.onclick = () => load();
  load();
  return () => {
    const editor = parent.querySelector('.automation-editor');
    if (editor && !editor.leave()) return false;
    chart.close();
  };
}
