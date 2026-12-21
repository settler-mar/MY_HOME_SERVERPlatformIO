export function description(node) {
  return [...new Set([node.title, node.deviceTitle, node.instance, node.type,
    node.channel != null && 'Канал ' + node.channel, node.unit, node.device,
    node.source && 'Источник', node.receiver && 'Получатель',
    node.address.startsWith('m') && 'MQTT'].filter(Boolean))].join(' · ');
}

export function matchesSignal(node, query) {
  if (!node) return false;
  const text = (node.address + ' ' + description(node)).toLowerCase();
  return query.trim().toLowerCase().split(/\s+/).every(word => text.includes(word));
}

// Keep search text separate from the address saved in the form.
export function picker(parent, input, signals, incoming) {
  const details = document.createElement('details');
  details.className = 'signal-picker';
  const title = document.createElement('summary');
  title.textContent = 'Найти сигнал';
  const search = document.createElement('input');
  search.type = 'search';
  search.placeholder = 'Устройство, тип, канал, адрес';
  search.setAttribute('aria-label', search.placeholder);
  const list = document.createElement('div');
  details.append(title, search, list);
  parent.appendChild(details);
  function show() {
    list.replaceChildren();
    let count = 0;
    for (const node of signals.values()) {
      if (!(incoming ? /^[lm].+/ : /^[lmne].+/).test(node.address) || !matchesSignal(node, search.value)) continue;
      if (++count > 40) continue;
      const button = document.createElement('button');
      button.type = 'button';
      button.textContent = node.address + ' · ' + description(node);
      button.onclick = () => {
        input.value = node.address;
        details.open = false;
        input.focus();
        input.dispatchEvent(new Event('input', { bubbles: true }));
      };
      list.appendChild(button);
    }
    if (!count) list.textContent = 'Нет совпадений';
    if (count > 40) list.prepend('Первые 40 из ' + count + '. Уточните поиск.');
  }
  search.oninput = event => { event.stopPropagation(); show(); };
  search.onkeydown = event => { if (event.key === 'Enter') event.preventDefault(); };
  details.ontoggle = () => {
    if (details.open) { show(); search.focus(); }
    else list.replaceChildren();
  };
}
