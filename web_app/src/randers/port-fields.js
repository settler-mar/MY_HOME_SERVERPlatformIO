import { serialize_form } from '../utils';

function portText(p) {
  if (p.val == null || p.val === '') return p.name;
  const value = ['event','command'].includes(p.kind) ? Number(p.val) ? 'On' : 'Off' :
    Number.isFinite(Number(p.val)) ? Number(p.val).toLocaleString('en-US', { maximumFractionDigits: 3 }) + ' ' + (p.unit || '') : String(p.val);
  return p.name + ' · ' + value;
}

let sequence = 0;
export function signalSelect(root, field, values) {
  const select = document.createElement('select');
  select.name = field.name;
  select.dataset.port = field.name;
  select.hidden = true;
  select.style.display = 'none';
  const catalog = values.ports || [];
  const ports = catalog.filter(p =>
    (!field.direction || !p.direction || field.direction === p.direction) &&
    (!field.kinds?.length || !p.kind || field.kinds.includes(p.kind)) &&
    (!field.unit || field.unit === p.unit) &&
    !(p.busy && p.kind === 'command'));
  const value = values[field.name];
  let selected = String((field._index == null ? value : value?.[field._index]) ?? '');
  let local = field.autoOutput && values.localOutputs?.[field.name];
  if (field.name === 'values_out' && values.type == 9 && values.localOutputs?.addr_out) {
    const prefix = values.localOutputs.addr_out.slice(0,-4) + '.ch_';
    const channel = catalog.find(p => p.channelRow === field._index && p.key.startsWith(prefix));
    if (channel) local = channel.key;
  }
  if (field.autoOutput && (!selected || selected === 'l')) selected = local || '';
  const savedOutput = local && selected && selected !== local && (values.savedOutputs?.get(selected) === local ||
    catalog.some(p => p.key === local && p.savedKey === selected));
  let title = field.title;
  if (local) {
    const output = document.createElement('code');
    output.className = 'fixed-output';
    output.textContent = local;
    const name = {out_left:'Left output',out_right:'Right output',values_out:'Channel output'}[field.name] || 'Fixed output';
    if (root.tagName === 'LABEL') root.setAttribute('text',name);
    title = 'Additional route';
    root.append(output,document.createTextNode(title));
  }
  const empty = local ? 'None' : field.empty || 'Select a signal';
  select.add(new Option(empty, local || ''));
  for (const port of ports) select.add(new Option(portText(port), port.key));
  let savedLabel = '';
  if (selected && selected !== local && !ports.some(p => String(p.key) === selected)) {
    const known = catalog.some(p => String(p.key) === selected);
    const external = /^[mne][^\x00-\x1f]+$/.test(selected);
    const assigned = !local && field.direction === 'out' && /^l[^\s]+$/.test(selected);
    const source = !local && field.direction === 'in' &&
      (values.savedOutputs?.has(selected) || catalog.some(p => p.savedKey === selected));
    const saved = !known && (external || assigned || source || savedOutput);
    const prefix = field.preserve || field.operand ? '' : saved ? 'Saved · ' : 'Unavailable · ';
    const caption = selected === 'l' && field.empty ? field.empty : prefix + selected;
    if (saved && !source && !savedOutput) savedLabel = caption;
    select.add(new Option(caption, selected));
  }
  select.value = selected;
  const button = document.createElement('button');
  button.type = 'button';
  button.className = 'port-choice';
  button.setAttribute('role','combobox');
  button.setAttribute('aria-label',local ? title + ' · ' + local : title);
  button.setAttribute('aria-expanded','false');
  button.setAttribute('aria-haspopup','listbox');
  const panel = document.createElement('div');
  panel.className = 'port-options';
  panel.setAttribute('popover','auto');
  panel.hidden = true;
  const search = document.createElement('input');
  search.type = 'search';
  search.placeholder = 'Search by name or address';
  search.setAttribute('aria-label', 'Search · ' + title);
  const list = document.createElement('div');
  list.setAttribute('role','listbox');
  list.id = 'port-options-' + ++sequence;
  button.setAttribute('aria-controls',list.id);
  search.setAttribute('aria-controls',list.id);
  panel.append(search, list);
  root.append(button, select, panel);
  let active = -1;
  let options = [];
  function caption() {
    const p = ports.find(item => String(item.key) === select.value);
    button.textContent = select.selectedOptions[0]?.textContent || empty;
    button.title = p ? p.route + ' · ' + p.code : button.textContent;
  }
  function close() {
    if (panel.matches?.(':popover-open')) panel.hidePopover();
    panel.hidden = true;
    button.setAttribute('aria-expanded','false');
    button.focus();
  }
  function choose(key) {
    if (![...select.options].some(o => o.value === String(key))) select.add(new Option(key,key));
    select.value = key;
    caption();
    close();
    for (const name of ['input','change']) select.dispatchEvent(new Event(name, { bubbles:true }));
  }
  function focusOption(index) {
    if (!options.length) return;
    active = (index + options.length) % options.length;
    options.forEach((item,i) => item.classList.toggle('focus', i === active));
    search.setAttribute('aria-activedescendant', options[active].id);
    options[active].scrollIntoView?.({block:'nearest'});
  }
  function draw() {
    const query = search.value.trim().toLowerCase();
    list.replaceChildren();
    search.removeAttribute('aria-activedescendant');
    active = -1;
    options = [];
    function add(title, key, code = '') {
      const row = document.createElement('div');
      row.id = list.id + '-' + options.length;
      row.setAttribute('role','option');
      row.setAttribute('aria-selected',select.value === String(key));
      row.textContent = title;
      if (code && !title.includes(code)) {
        const address = document.createElement('small');
        address.textContent = code;
        row.append(address);
      }
      row.onclick = e => { e.preventDefault(); choose(key); };
      options.push(row);
      list.append(row);
    }
    if (field.empty && (!query || (field.autoOutput && empty.toLowerCase().includes(query))))
      add(empty,local || '');
    if (savedLabel && savedLabel.toLowerCase().includes(query)) add(savedLabel,selected);
    if (field.operand && /^[+-]?(?:\d+\.?\d*|\.\d+)$/.test(query)) add('Value · ' + query,query);
    const routes = new Map();
    const direction = field.name === 'channel_address' ?
      button.closest('tr')?.querySelector('[name="channel_direction"]')?.value : undefined;
    for (const p of ports) {
      if (direction != null && (direction === '0') !== (p.kind === 'command')) continue;
      const text = [p.name,p.code,p.key,p.route].join(' ').toLowerCase();
      if (!query.split(/\s+/).every(part => text.includes(part))) continue;
      if (!routes.has(p.route)) routes.set(p.route,[]);
      routes.get(p.route).push(p);
    }
    for (const [name, items] of routes) {
      const heading = document.createElement('strong');
      heading.textContent = name;
      list.append(heading);
      for (const p of items) add(portText(p),p.key,p.code);
    }
    if (!options.length) list.textContent = 'No matching signals';
    list.scrollTop = 0;
  }
  function open() {
    const rect = button.getBoundingClientRect();
    const below = innerHeight - rect.bottom;
    const up = below < 260 && rect.top > below;
    const width = Math.min(innerWidth - 16, Math.max(310, rect.width));
    panel.style.width = width + 'px';
    panel.style.left = Math.max(8, Math.min(innerWidth - width - 8, rect.left)) + 'px';
    panel.style.top = up ? 'auto' : rect.bottom + 3 + 'px';
    panel.style.bottom = up ? innerHeight - rect.top + 3 + 'px' : 'auto';
    panel.style.maxHeight = Math.min(420,(up ? rect.top : below) - 12) + 'px';
    search.value = '';
    draw();
    panel.hidden = false;
    panel.showPopover();
    button.setAttribute('aria-expanded','true');
    search.focus();
  }
  button.onclick = e => { e.preventDefault(); open(); };
  button.onkeydown = e => { if (e.key === 'ArrowDown') { e.preventDefault(); open(); } };
  panel.ontoggle = e => {
    if (e.newState === 'closed') {
      panel.hidden = true;
      button.setAttribute('aria-expanded','false');
    }
  };
  panel.onclick = e => e.stopPropagation();
  search.oninput = e => { e.stopPropagation(); draw(); };
  search.onkeydown = e => {
    if (e.key === 'Tab') { close(); return; }
    if (!['ArrowUp','ArrowDown','Enter','Escape'].includes(e.key)) return;
    e.preventDefault();
    if (e.key === 'Escape') close();
    if (e.key === 'ArrowDown') focusOption(active + 1);
    if (e.key === 'ArrowUp') focusOption(active < 0 ? options.length - 1 : active - 1);
    if (e.key === 'Enter') options[Math.max(active,0)]?.click();
  };
  select.addEventListener('change',caption);
  caption();
  return select;
}

export function configurePorts(form, page, values) {
  const control = name => form.elements.namedItem(name);
  const submit = form.querySelector(':scope > [type=submit]');
  if (submit) submit.value = 'Save';
  if (values.err) {
    form.replaceChildren(document.createTextNode(values.err));
    return;
  }
  for (const field of page.data) {
    const input = control(field.name);
    if (!input?.setAttribute) continue;
    if (field.title && !input.hasAttribute('aria-label')) input.setAttribute('aria-label', field.title);
    if (field.when && !values[field.when]) input.parentElement.remove();
  }
  const details = document.createElement('details');
  details.innerHTML = '<summary>Form data</summary><pre style="white-space:pre-wrap;overflow-wrap:anywhere"></pre>';
  form.insertBefore(details, submit);
  function update() {
    for (const field of page.data) {
      if (!field.unless) continue;
      const input = form.querySelector('[data-optional="' + field.name + '"]') || control(field.name);
      const hidden = !!control(field.unless).value;
      input.dataset.optional = field.name;
      input.parentElement.classList.toggle('hidden', hidden);
      input.disabled = hidden;
      // serialize_form учитывает имена даже у отключённых полей.
      if (hidden) input.removeAttribute('name');
      else input.name = field.name;
    }
    details.lastChild.textContent = serialize_form(form);
  }
  form.addEventListener('input', update);
  form.addEventListener('change', update);
  details.ontoggle = update;
  update();
}
