import { layout } from '../layout.mjs'
import { openSettings } from './settings.js'
import { observation } from './observation.js'

function add(parent, tag, text = '', className = '') {
  const element = document.createElement(tag);
  element.textContent = text;
  element.className = className;
  parent.appendChild(element);
  return element;
}

function button(parent, label, click) {
  const element = add(parent, 'button', label);
  element.type = 'button';
  element.onclick = click;
  return element;
}

export function renderCanvas(parent, rules, signals, routes, matches, query, view, renderDiagram, chart) {
  const ports = rule => [...rule.inputs, ...rule.outputs];
  const adjacent = new Map();
  const writers = new Map();
  const byId = new Map();
  let total = 0;
  for (const rule of rules) {
    byId.set('r:' + rule.id, rule);
    for (const address of ports(rule)) {
      if (!adjacent.has(address)) adjacent.set(address, new Set());
      adjacent.get(address).add(rule);
      total++;
    }
    for (const address of rule.outputs) writers.set(address, (writers.get(address) || 0) + 1);
  }
  const addresses = [...adjacent.keys()];
  const first = matches[0];
  const exactRule = matches.find(rule => rule.id.toLowerCase() === query);
  const target = query && !exactRule && (addresses.find(a => a === query) ||
    addresses.find(a => a.toLowerCase() === query) ||
    addresses.find(a => a.toLowerCase().includes(query) || signals.get(a)?.title.toLowerCase().includes(query)));
  const valid = id => byId.has(id) || (id?.startsWith('s:') && adjacent.has(id.slice(2)));
  if (!valid(view.selected)) {
    view.selected = view.wire = null;
    view.origin = null;
  }
  if (!valid(view.origin)) view.origin = null;
  view.selected ??= target ? 's:' + target : !query && first.inputs.length ? 's:' + first.inputs[0] : 'r:' + (exactRule || first).id;
  view.origin ??= view.selected;
  view.limit ??= rules.length > 30 ? 7 : rules.length;

  const panel = add(parent, 'div', '', 'network');
  const tools = add(panel, 'div', '', 'tools');
  button(tools, '−', () => zoom(0.8)).ariaLabel = 'Уменьшить';
  const scale = add(tools, 'span');
  button(tools, '+', () => zoom(1.25)).ariaLabel = 'Увеличить';
  button(tools, 'Вписать', fit);
  button(tools, 'К выбору', () => chosen ? showWire(chosen) : center(Math.max(view.scale, 0.9)));
  if (view.edit) button(tools, 'Добавить блок', () => view.edit('add'));
  const full = panel.closest('.automation-editor') || panel;
  const screen = button(tools, 'На весь экран', () => {
    if (document.fullscreenElement === full) document.exitFullscreen();
    else if (full.classList.contains('expanded')) toggle();
    else if (full.requestFullscreen) full.requestFullscreen().catch(() => toggle());
    else toggle();
  });
  function toggle() {
    if (full.classList.toggle('expanded')) {
      if (full.showPopover) {
        full.setAttribute('popover', 'manual');
        full.showPopover();
      }
    } else full.removeAttribute('popover');
    resize();
  }
  function resize() {
    screen.textContent = document.fullscreenElement === full || full.classList.contains('expanded') ?
      'Свернуть' : 'На весь экран';
    fit();
  }
  full.onfullscreenchange = resize;
  const more = button(tools, '', () => {
    view.limit = Math.min(rules.length, view.limit + 20);
    draw();
  });
  const size = 7;
  const pages = add(tools, 'select');
  pages.setAttribute('aria-label', 'Страница схемы');
  pages.hidden = rules.length <= size;
  if (!pages.hidden) {
    pages.add(new Option('Связанные блоки', ''));
    for (let i = 0; i < rules.length; i += size)
      pages.add(new Option('Лист ' + (i / size + 1) + ' · ' + (i + 1) + '–' + Math.min(i + size, rules.length), i));
  }
  if (pages.hidden || view.page >= rules.length) delete view.page;
  pages.value = view.page ?? '';
  pages.onchange = () => {
    view.page = pages.value === '' ? undefined : Number(pages.value);
    view.origin = view.selected = 'r:' + rules[view.page ?? 0].id;
    view.wire = null;
    view.scale = null;
    draw();
  };
  const frame = add(panel, 'div', '', 'viewport');
  const world = add(frame, 'div', '', 'world');
  const monitor = view.editor || observation(panel, frame, signals, routes, add, button, () => center(Math.max(view.scale, 0.9)));
  const caption = add(panel, 'div', '', 'selection');
  frame.before(caption);
  const label = add(caption, 'strong');
  label.setAttribute('aria-live', 'polite');
  const list = add(caption, 'select', '', 'wire-list');
  list.setAttribute('aria-label', 'Связи на схеме');
  list.onchange = () => {
    if (!list.value) return select(view.selected);
    choose(graph.edges[Number(list.value)], true);
  };
  const source = button(caption, 'К источнику', () => select(chosen.from, true));
  const receiver = button(caption, 'К получателю', () => select(chosen.to, true));
  const plot = button(caption, 'График', async () => {
    if (document.fullscreenElement === full) await document.exitFullscreen();
    if (full.classList.contains('expanded')) toggle();
    if (plot.isConnected) chart.open(signals.get(view.selected.slice(2)), plot);
  });
  const details = add(panel, 'div', '', 'properties');
  const properties = button(caption, 'Свойства', () => {
    if (!details.hidden) return close();
    details.hidden = false;
    properties.textContent = 'Назад';
    const rule = byId.get(view.selected);
    const jump = address => select('s:' + address, true);
    if (rule) renderDiagram(details, rule, signals, jump);
    else {
      const address = view.selected.slice(2);
      const node = signals.get(address);
      add(details, 'strong', node?.title || address);
      for (const [name, side] of [['Источники', 'outputs'], ['Получатели', 'inputs']]) {
        add(details, 'div', name);
        const related = [...adjacent.get(address)].filter(item => item[side].includes(address));
        if (!related.length) add(details, 'small', 'Нет правил');
        for (const item of related) button(details, item.id, () => select('r:' + item.id, true));
      }
    }
    details.scrollIntoView({ block: 'nearest' });
  });
  const settings = button(caption, 'Настроить', () => {
    const rule = byId.get(view.selected);
    if (rule && !rule.unknown) openSettings(panel, routes.find(route => route.id === rule.id), view, signals);
  });
  const edit = button(caption, 'Изменить', () => view.edit('inspect'));
  edit.title = 'Изменить параметры в черновике схемы';
  settings.title = 'Открыть обычные настройки правила';
  const remove = button(caption, 'Удалить блок', () => {
    if (view.editor) view.editor.remove(view.selected, view.wire);
    else view.edit('remove');
  });
  remove.className = 'remove';
  function close() {
    details.replaceChildren();
    details.hidden = true;
    properties.textContent = 'Свойства';
  }

  let graph, chosen, overlay;
  function transform() {
    world.style.transform = 'translate(' + view.x + 'px,' + view.y + 'px) scale(' + view.scale + ')';
    for (const marker of view.markers || []) {
      const factor = Math.min(3, Math.max(1, 0.8 / view.scale));
      marker.setAttribute('viewBox', marker.id.includes('selected') ? '0 0 16 16' : '0 0 13 12');
      for (const attr of ['markerWidth', 'markerHeight'])
        marker.setAttribute(attr, (marker.id.includes('selected') ? 16 : 13) * factor);
    }
    scale.textContent = Math.round(view.scale * 100) + ' %';
  }
  function center(value) {
    const node = graph.nodes.find(item => item.id === view.selected) || graph.nodes[0];
    view.scale = value;
    view.x = frame.clientWidth / 2 - (node.x + node.w / 2) * value;
    view.y = frame.clientHeight / 2 - (node.y + node.h / 2) * value;
    transform();
  }
  function showWire(edge) {
    if (!edge.path.getBBox) return;
    const box = edge.path.getBBox();
    const width = frame.clientWidth, height = frame.clientHeight;
    view.scale = Math.min(1.2, width / (box.width + 180), height / (box.height + 100));
    view.x = width / 2 - (box.x + box.width / 2) * view.scale;
    view.y = height / 2 - (box.y + box.height / 2) * view.scale;
    transform();
  }
  function fit() {
    view.scale = Math.min(1, (frame.clientWidth || 800) / graph.width, (frame.clientHeight || 450) / graph.height);
    view.x = (frame.clientWidth - graph.width * view.scale) / 2;
    view.y = (frame.clientHeight - graph.height * view.scale) / 2;
    transform();
  }
  function zoom(factor, x = frame.clientWidth / 2, y = frame.clientHeight / 2) {
    const next = Math.min(3, Math.max(Math.min(0.08, view.scale), view.scale * factor));
    view.x = x - (x - view.x) * next / view.scale;
    view.y = y - (y - view.y) * next / view.scale;
    view.scale = next;
    transform();
  }
  frame.onwheel = event => {
    event.preventDefault();
    const rect = frame.getBoundingClientRect();
    zoom(event.deltaY > 0 ? 0.85 : 1 / 0.85, event.clientX - rect.left, event.clientY - rect.top);
  };
  let drag;
  frame.onpointerdown = event => {
    if (!event.isPrimary || event.button) return;
    const output = (view.editor || view.edit) && event.target.closest('.outputs,.signal');
    const address = output && (output.dataset.port ?? output.dataset.node.slice(2));
    if (address && /^[lm].+/.test(address)) {
      drag = { address, x: event.clientX, y: event.clientY };
      return;
    }
    const block = view.editor && event.target.closest('.processor');
    drag = { block, x: event.clientX, y: event.clientY, left: view.x, top: view.y };
  };
  frame.onpointermove = event => {
    if (!drag || !event.isPrimary || !event.buttons) return;
    const dx = event.clientX - drag.x, dy = event.clientY - drag.y;
    if (Math.abs(dx) + Math.abs(dy) < 5) return;
    frame.setPointerCapture(event.pointerId);
    if (drag.address) {
      if (!drag.line) {
        drag.line = add(frame, 'div', '', 'drag-wire');
        const rect = frame.getBoundingClientRect();
        drag.line.style.left = drag.x - rect.left + 'px';
        drag.line.style.top = drag.y - rect.top + 'px';
        frame.classList.add('connecting');
      }
      drag.line.style.width = Math.hypot(dx, dy) + 'px';
      drag.line.style.transform = 'rotate(' + Math.atan2(dy, dx) + 'rad)';
      drag.pin?.classList.remove('drop-target');
      drag.pin = dropTarget(event);
      drag.pin?.classList.add('drop-target');
      return;
    }
    if (drag.block) {
      drag.block.style.transform = 'translate(' + dx / view.scale + 'px,' + dy / view.scale + 'px)';
      drag.block.style.opacity = '0.75';
      drag.block.style.zIndex = 1;
      return;
    }
    view.x = drag.left + dx;
    view.y = drag.top + dy;
    transform();
  };
  function dropTarget(event) {
    const pin = document.elementFromPoint(event.clientX, event.clientY)?.closest('.inputs');
    if (pin && world.contains(pin) && !byId.get(pin.closest('button').dataset.node)?.unknown) return pin;
  }
  frame.onpointerup = frame.onpointercancel = frame.onlostpointercapture = event => {
    const current = drag;
    drag = null;
    if (current?.line) {
      current.line.remove();
      current.pin?.classList.remove('drop-target');
      frame.classList.remove('connecting');
      const pin = event.type === 'pointerup' && dropTarget(event);
      if (pin) {
        const target = { id: pin.closest('button').dataset.node, port: pin.dataset.port, field: pin.dataset.field };
        if (target.port === current.address) return select(target.id);
        if (view.editor) view.editor.connect(target, current.address);
        else view.edit('connect', target, current.address);
      }
      return;
    }
    if (!current?.block || !current.block.style.transform) return;
    current.block.style.transform = current.block.style.opacity = current.block.style.zIndex = '';
    if (event.type !== 'pointerup') return;
    const node = graph.nodes.find(n => n.element === current.block);
    const y = node.y + node.h / 2 + (event.clientY - current.y) / view.scale;
    const rows = graph.nodes.filter(n => n.rule && n !== node);
    const next = rows.find(n => n.y + n.h / 2 > y);
    view.editor.move(node.rule.id, next?.rule.id, (event.clientX - current.x) / view.scale);
  };

  // Follow each channel independently. Two ports of one rule need not be connected.
  function highlight() {
    const active = new Set([view.selected]);
    const upstream = new Set();
    const downstream = new Set();
    const selected = byId.get(view.selected);
    const visible = new Set(graph.nodes.map(node => node.id));
    for (const reverse of [false, true]) {
      const next = new Map();
      for (const route of routes) {
        const id = 'r:' + route.id;
        if (!visible.has(id)) continue;
        for (const pair of route.edges) {
          const from = 's:' + pair[reverse ? 1 : 0];
          const to = 's:' + pair[reverse ? 0 : 1];
          if (!next.has(from)) next.set(from, []);
          next.get(from).push([id, to]);
        }
      }
      const queue = new Set(selected ? (reverse ? selected.inputs : selected.outputs).map(a => 's:' + a) : [view.selected]);
      for (const key of queue) {
        active.add(key);
        (reverse ? upstream : downstream).add(key);
        for (const [id, to] of next.get(key) || []) {
          active.add(id);
          if (visible.has(to)) queue.add(to);
        }
      }
    }
    for (const edge of graph.edges) {
      const linked = edge.from === view.selected || edge.to === view.selected ||
        downstream.has(edge.from) || upstream.has(edge.to) ||
        (active.has(edge.from) && downstream.has(edge.to)) ||
        (active.has(edge.to) && upstream.has(edge.from));
      edge.path.classList.toggle('linked', linked);
    }
    for (const edge of graph.edges)
      if (edge.path.classList.contains('linked')) active.add(edge.from).add(edge.to);
    for (const node of graph.nodes) {
      node.element.classList.toggle('linked', active.has(node.id));
      node.element.setAttribute('aria-pressed', node.id === view.selected);
    }
  }
  function signalInfo(address) {
    const node = signals.get(address);
    return [writers.get(address) > 1 && 'Несколько источников', node?.unknown && 'Нет описания', node?.title]
      .filter(Boolean).join(' · ');
  }
  function wireName(edge) {
    return (edge.back ? '↶ ' : '') + edge.from.slice(2) + ' → ' + edge.to.slice(2);
  }
  function choose(edge, jump = false) {
    select(byId.has(edge.from) ? edge.from : edge.to, false, edge);
    if (jump) showWire(edge);
  }
  function select(id, jump = false, edge = null) {
    close();
    view.selected = id;
    chosen = edge;
    view.wire = edge && { from: edge.from, to: edge.to };
    if (!graph.nodes.some(node => node.id === id)) {
      if (!valid(id)) return select(graph.nodes[0].id);
      view.page = undefined;
      pages.value = '';
      view.origin = id;
      return draw();
    }
    const rule = byId.get(id);
    const address = id.slice(2);
    settings.hidden = !!view.editor || !rule || rule.unknown;
    edit.hidden = !view.edit || !rule || rule.unknown;
    remove.hidden = !(view.editor || view.edit) || !rule || rule.unknown;
    remove.textContent = edge ? 'Удалить связь' : 'Удалить блок';
    monitor.select(rule, address, edge);
    plot.hidden = !!rule || !chart?.plottable(signals.get(address));
    source.hidden = receiver.hidden = !edge;
    label.textContent = edge ? wireName(edge) : rule ? rule.title + ' · ' + rule.id :
      [address, signalInfo(address)].filter(Boolean).join(' · ');
    highlight();
    const ends = edge ? [edge.from, edge.to] : [id];
    list.replaceChildren();
    const prompt = add(list, 'option');
    prompt.value = '';
    let firstWire;
    graph.edges.forEach((item, index) => {
      const current = item === edge;
      item.path.classList.toggle('chosen', current);
      item.path.setAttribute('aria-current', current);
      item.path.setAttribute('tabindex', '-1');
      if (!ends.includes(item.from) && !ends.includes(item.to)) return;
      firstWire ??= item;
      const option = add(list, 'option', wireName(item));
      option.value = index;
      option.selected = current;
    });
    list.hidden = !firstWire;
    prompt.textContent = 'Связи на схеме · ' + (list.length - 1);
    (edge || firstWire)?.path.setAttribute('tabindex', '0');
    // Draw the selected line last, even when several rules share an output.
    overlay.setAttribute('d', edge?.d || '');
    overlay.classList.toggle('feedback', !!edge?.back);
    if (jump) center(Math.max(view.scale, 0.9));
  }

  function draw(restore = false) {
    const selected = byId.get(view.origin);
    const nearby = new Set();
    function include(rule) {
      if (nearby.size < view.limit) nearby.add(rule);
    }
    if (view.page != null) rules.slice(view.page, view.page + size).forEach(rule => nearby.add(rule));
    else if (view.limit === rules.length) rules.forEach(include);
    else {
      if (selected) include(selected);
      else adjacent.get(view.origin.slice(2)).forEach(include);
      for (const rule of nearby) {
        if (nearby.size >= view.limit) break;
        for (const address of ports(rule)) adjacent.get(address).forEach(include);
      }
      rules.forEach(include);
    }
    graph = layout(view.editor ? rules.filter(rule => nearby.has(rule)) : [...nearby], view.positions);
    const hidden = total - graph.edges.length;
    more.hidden = view.page != null || nearby.size === rules.length;
    more.textContent = 'Раскрыть · скрыто связей ' + hidden;
    world.replaceChildren();
    const svg = document.createElementNS('http://www.w3.org/2000/svg', 'svg');
    svg.setAttribute('width', graph.width);
    svg.setAttribute('height', graph.height);
    svg.innerHTML = '<defs><marker id="wire-tip" refX="12" refY="6" markerWidth="13" markerHeight="12" orient="auto" markerUnits="userSpaceOnUse"><path d="M0 0L13 6L0 12Z" fill="#245680"/></marker>' +
      '<marker id="wire-selected" refX="15" refY="8" markerWidth="16" markerHeight="16" orient="auto" markerUnits="userSpaceOnUse"><path d="M0 0L16 8L0 16Z" fill="#bd3800"/></marker></defs>';
    world.appendChild(svg);
    const hits = document.createElementNS(svg.namespaceURI, 'g');
    hits.setAttribute('aria-hidden', 'true');
    view.markers = svg.querySelectorAll('marker');
    if (view.editor) for (const marker of view.markers) marker.id += '-edit';
    svg.appendChild(hits);
    graph.edges.forEach((edge, index) => {
      const path = document.createElementNS(svg.namespaceURI, 'path');
      path.setAttribute('d', edge.d);
      const hit = path.cloneNode();
      hit.classList.add('wire-hit');
      hits.appendChild(hit);
      path.classList.add('wire');
      path.dataset.from = edge.from;
      path.dataset.to = edge.to;
      path.setAttribute('role', 'button');
      path.setAttribute('aria-label', wireName(edge));
      path.setAttribute('marker-end', view.editor ? 'url(#wire-tip-edit)' : 'url(#wire-tip)');
      if (edge.back) path.classList.add('feedback');
      svg.appendChild(path);
      edge.path = path;
      hit.onpointerenter = () => path.classList.add('hover');
      hit.onpointerleave = () => path.classList.remove('hover');
      hit.onclick = path.onclick = () => choose(edge);
      path.onkeydown = event => {
        const step = { ArrowRight: 1, ArrowDown: 1, ArrowLeft: -1, ArrowUp: -1 }[event.key];
        if (step) {
          const next = graph.edges[(index + step + graph.edges.length) % graph.edges.length];
          choose(next, true);
          next.path.focus({ preventScroll: true });
        } else if (event.key === 'Enter' || event.key === ' ') choose(edge, true);
        else return;
        event.preventDefault();
      };
    });
    const layer = document.createElementNS(svg.namespaceURI, 'g');
    overlay = document.createElementNS(svg.namespaceURI, 'path');
    overlay.classList.add('wire-overlay');
    overlay.setAttribute('marker-end', view.editor ? 'url(#wire-selected-edit)' : 'url(#wire-selected)');
    layer.appendChild(overlay);
    svg.appendChild(layer);
    for (const node of graph.nodes) {
      const { rule, address, id, x, y, w, h } = node;
      const block = button(world, '', () => select(id));
      node.element = block;
      block.className = rule ? 'processor' : 'signal';
      block.style.cssText = 'left:' + x + 'px;top:' + y + 'px;width:' + w + 'px;height:' + h + 'px';
      block.dataset.node = id;
      if (rule) {
        add(block, 'strong', (rule.feedback.length ? '↶ ' : '') + rule.title);
        add(block, 'small', rule.id);
        for (const side of ['inputs', 'outputs']) {
          const free = side === 'inputs' ? rule.emptyInputs || [] : [];
          const pins = rule[side].concat(free.map(() => ''));
          if (view.editor && !rule.unknown && !pins.length) pins.push('');
          pins.forEach((port, i) => {
            const field = free[i - rule[side].length];
            const title = { mode: '+ Вход', input2: '+ Вход 2', temp_addr: '+ Температура' }[field];
            const pin = add(block, 'span', port || title || (side === 'inputs' ? '+ Вход' : '+ Выход'), side);
            if (field) pin.dataset.field = field;
            pin.style.top = 66 + 28 * i + 'px';
            pin.title = side === 'outputs' && /^[lm].+/.test(port) && (view.edit || view.editor) ?
              port + ' · Перетащите на вход' : port;
            pin.dataset.port = port;
            pin.onclick = event => {
              event.stopPropagation();
              if (view.editor) view.editor.port(rule.id, side, port, field);
              else select('s:' + port, true);
            };
          });
        }
      } else {
        add(block, 'strong', address);
        add(block, 'small', signalInfo(address) || 'Сигнал');
      }
    }
    select(view.selected, false, graph.edges.find(edge =>
      edge.from === view.wire?.from && edge.to === view.wire?.to));
    if (restore && view.scale && view.x != null) transform();
    else if (view.scale) center(view.scale);
    else if (!query && frame.clientWidth > 640) {
      view.scale = Math.min(1, frame.clientWidth / graph.width);
      view.x = (frame.clientWidth - graph.width * view.scale) / 2;
      view.y = 0;
      transform();
    }
    else center(Math.min(1, (frame.clientWidth || 800) / 320));
  }
  if (view.editor) view.focusNode = id => select(id, true);
  if (view.positions && !view.editor) {
    const order = new Map(rules.map((rule, i) => [rule.id, view.positions[rule.id]?.row ?? i]));
    rules = rules.slice().sort((a, b) => order.get(a.id) - order.get(b.id));
  }
  draw(true);
}
