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

export function renderDiagrams(results, catalog, search, filter, status, summary) {
  const diagrams = buildDiagrams(catalog);
  const signals = new Map(catalog.nodes.map(node => [node.address, node]));
  function follow(address) {
    filter.value = '';
    search.value = address;
    search.dataset.address = address;
    display();
    search.scrollIntoView({ block: 'center' });
  }
  function display() {
    const exact = search.dataset.address;
    const query = search.value.trim().toLowerCase();
    const matches = diagrams.filter(rule => {
      if (filter.value === 'unknown' && !rule.unknown) return false;
      if (filter.value === 'feedback' && !rule.feedback.length) return false;
      if (exact) return rule.inputs.includes(exact) || rule.outputs.includes(exact);
      return !query || [rule.id, rule.title, ...rule.inputs, ...rule.outputs]
        .some(text => text.toLowerCase().includes(query));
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
    if (matches.length) page(0);
  }
  search.oninput = () => {
    delete search.dataset.address;
    display();
  };
  filter.onchange = display;
  display();
}
