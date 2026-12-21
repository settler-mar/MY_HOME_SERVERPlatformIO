import { readLayout } from '../layout.mjs'
import { matchesSignal } from './signal-search.js'
import { renderCanvas } from './canvas.js'
import { buildDiagrams } from '../diagrams.mjs'

function add(parent, tag, text, className = '') {
  const element = document.createElement(tag);
  element.className = className;
  element.textContent = text;
  parent.appendChild(element);
  return element;
}

export function renderDiagram(parent, rule, signals, follow) {
  const card = add(parent, 'article', '', 'diagram');
  const header = add(card, 'div', rule.title, 'diagram-title');
  add(header, 'small', rule.id);
  if (rule.unknown) add(header, 'em', 'Неизвестный блок');
  const flow = add(card, 'div', '', 'flow');

  function ports(label, addresses) {
    const group = add(flow, 'div', '', 'ports');
    add(group, 'strong', label);
    if (!addresses.length) add(group, 'small', 'Нет адресов');
    for (const address of addresses) {
      const node = signals.get(address);
      const button = add(group, 'button', address);
      button.type = 'button';
      button.onclick = () => follow(address);
      if (node?.title) add(button, 'small', node.title);
    }
  }

  ports('Входы', rule.inputs);
  const process = add(flow, 'div', '', 'process');
  for (const [title, lines] of [
    ['Условия', rule.conditions], ['Преобразование', rule.transforms], ['Время', rule.delays]
  ]) {
    if (!lines.length) continue;
    add(process, 'strong', title);
    for (const line of lines) add(process, 'div', line);
  }
  if (!process.childElementCount) add(process, 'strong', rule.title);
  ports('Выходы', rule.outputs);
  if (rule.feedback.length) add(card, 'footer', '↶ Обратная связь · ' + rule.feedback.join(', '));
}

export function renderDiagrams(results, catalog, search, filter, status, summary, load, savedView, chart, profile) {
  const diagrams = buildDiagrams(catalog);
  const signals = new Map(catalog.nodes.map(node => [node.address, node]));
  const views = add(results.parentNode, 'div', '', 'views');
  results.before(views);
  const cards = add(views, 'button', 'Карточки');
  const canvas = add(views, 'button', 'Схема');
  let opening = false;
  async function edit(action, target, address) {
    if (opening) return;
    opening = true;
    const network = results.querySelector('.network');
    const { selected, wire } = view;
    const controls = [cards, canvas, search, filter, search.parentNode.querySelector('button')];
    const lock = disabled => controls.forEach(el => el.disabled = disabled);
    lock(true);
    try {
      const { openEditor } = await import(/* webpackChunkName: "editor" */ './editor.js');
      if (!views.isConnected) return;
      if (network !== results.querySelector('.network') || view.selected !== selected || view.wire !== wire)
        return lock(false);
      openEditor(results, profile, renderCanvas, renderDiagram, saved => {
        lock(false);
        if (saved) {
          search.value = filter.value = '';
          delete search.dataset.address;
          load({ graph: true, selected: view.selected, scale: view.scale });
        }
        else display();
      }, view, action, target, address, chart);
      status.textContent = summary;
    } catch (error) {
      lock(false);
      status.textContent = 'Редактор недоступен. ' + error.message;
    } finally { opening = false; }
  }
  const view = savedView || {};
  let graph = !!savedView;
  if (savedView && !savedView.graph) {
    const rule = diagrams.find(item => 'r:' + item.id === view.selected);
    if (rule) {
      delete search.dataset.address;
      filter.value = '';
      search.value = rule.id;
      status.setAttribute('role', 'status');
    } else graph = false;
  }
  cards.type = canvas.type = 'button';
  cards.onclick = () => {
    graph = false;
    display();
  };
  canvas.onclick = () => {
    graph = true;
    display();
  };
  function follow(address) {
    filter.value = '';
    search.value = address;
    search.dataset.address = address;
    reset();
    search.scrollIntoView({ block: 'center' });
  }
  function display() {
    cards.setAttribute('aria-pressed', !graph);
    canvas.setAttribute('aria-pressed', graph);
    const exact = search.dataset.address;
    const query = search.value.trim().toLowerCase();
    const available = diagrams.filter(rule => {
      if (filter.value === 'unknown' && !rule.unknown) return false;
      if (filter.value === 'feedback' && !rule.feedback.length) return false;
      return true;
    });
    const matches = available.filter(rule => {
      if (exact) return rule.inputs.includes(exact) || rule.outputs.includes(exact);
      return !query || [rule.id, rule.title].some(text => text.toLowerCase().includes(query)) ||
        [...rule.inputs, ...rule.outputs].some(address => matchesSignal(signals.get(address), query));
    });
    status.textContent = summary + ' · Правил ' + matches.length + ' из ' + diagrams.length;
    results.replaceChildren();
    if (!matches.length) add(results, 'div', diagrams.length ? 'Нет совпадений' : 'Нет доступных правил');
    function page(start) {
      results.replaceChildren();
      for (const rule of matches.slice(start, start + 20)) renderDiagram(results, rule, signals, follow);
      if (matches.length <= 20) return;
      const controls = add(results, 'div', '', 'tools');
      function move(label, offset) {
        const button = add(controls, 'button', label);
        button.type = 'button';
        button.onclick = () => {
          page(start + offset);
          search.scrollIntoView({ block: 'center' });
        };
      }
      if (start) move('Назад', -20);
      add(controls, 'span', (start + 1) + '–' + Math.min(matches.length, start + 20) + ' из ' + matches.length);
      if (start + 20 < matches.length) move('Далее', 20);
    }
    view.filterActive = !!(filter.value || query);
    if (profile?.rules?.length) {
      view.edit = edit;
      if (!view.positions) {
        try {
          const group = profile.rules.find(g => view.selected?.startsWith('r:' + g.id + '-'));
          view.positions = readLayout((group || profile.rules[0]).id);
        } catch { /* Use automatic layout when browser storage is unavailable. */ }
      }
    }
    if (!matches.length) {
      if (graph && view.edit) add(results, 'button', 'Добавить блок').onclick = () => edit('add');
      return;
    }
    if (!graph) return page(0);
    view.reload = id => load({ selected: 'r:' + id, origin: 'r:' + id, scale: view.scale });
    renderCanvas(results, available, signals, catalog.routes, matches, exact || query, view, renderDiagram, chart);
  }
  function reset() {
    for (const key of Object.keys(view)) delete view[key];
    display();
  }
  search.oninput = () => {
    delete search.dataset.address;
    reset();
  };
  filter.onchange = reset;
  display();
}
