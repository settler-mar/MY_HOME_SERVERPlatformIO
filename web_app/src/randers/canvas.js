import { layout } from '../layout.mjs'
import { openSettings } from './settings.js'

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

export function renderCanvas(parent, rules, signals, routes, matches, query, view, renderDiagram) {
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
  const screen = button(tools, 'На весь экран', () => {
    if (document.fullscreenElement === panel) document.exitFullscreen();
    else if (panel.classList.contains('expanded')) toggle();
    else if (panel.requestFullscreen) panel.requestFullscreen().catch(() => toggle());
    else toggle();
  });
  function toggle() {
    if (panel.classList.toggle('expanded')) {
      if (panel.showPopover) {
        panel.setAttribute('popover', 'manual');
        panel.showPopover();
      }
    } else panel.removeAttribute('popover');
    resize();
  }
  function resize() {
    screen.textContent = document.fullscreenElement === panel || panel.classList.contains('expanded') ?
      'Свернуть' : 'На весь экран';
    fit();
  }
  panel.onfullscreenchange = resize;
  const more = button(tools, '', () => {
    view.limit = Math.min(rules.length, view.limit + 20);
    draw();
  });
  const frame = add(panel, 'div', '', 'viewport');
  const world = add(frame, 'div', '', 'world');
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
  function close() {
    details.replaceChildren();
    details.hidden = true;
    properties.textContent = 'Свойства';
  }

  let graph, chosen, overlay;
  function transform() {
    world.style.transform = 'translate(' + view.x + 'px,' + view.y + 'px) scale(' + view.scale + ')';
    scale.textContent = Math.round(view.scale * 100) + ' %';
  }
  function center(value) {
    const node = graph.nodes.find(item => item.id === view.selected);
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
    drag = { x: event.clientX, y: event.clientY, left: view.x, top: view.y };
  };
  frame.onpointermove = event => {
    if (!drag || !event.isPrimary || !event.buttons) return;
    const dx = event.clientX - drag.x, dy = event.clientY - drag.y;
    if (Math.abs(dx) + Math.abs(dy) < 5) return;
    frame.setPointerCapture(event.pointerId);
    view.x = drag.left + dx;
    view.y = drag.top + dy;
    transform();
  };
  frame.onpointerup = frame.onpointercancel = () => { drag = null; };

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
      view.origin = id;
      return draw();
    }
    const rule = byId.get(id);
    const address = id.slice(2);
    settings.hidden = !rule || rule.unknown;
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
    if (view.limit === rules.length) rules.forEach(include);
    else {
      if (selected) include(selected);
      else adjacent.get(view.origin.slice(2)).forEach(include);
      for (const rule of nearby) {
        if (nearby.size >= view.limit) break;
        for (const address of ports(rule)) adjacent.get(address).forEach(include);
      }
      rules.forEach(include);
    }
    graph = layout([...nearby]);
    const hidden = total - graph.edges.length;
    more.hidden = nearby.size === rules.length;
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
      path.setAttribute('marker-end', 'url(#wire-tip)');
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
    overlay.setAttribute('marker-end', 'url(#wire-selected)');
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
          rule[side].forEach((port, i) => {
            const pin = add(block, 'span', port, side);
            pin.style.top = 66 + 28 * i + 'px';
            pin.title = port;
            pin.onclick = event => {
              event.stopPropagation();
              select('s:' + port, true);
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
  draw(true);
}
