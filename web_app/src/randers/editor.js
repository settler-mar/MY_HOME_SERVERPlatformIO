import { layoutKey, readLayout } from '../layout.mjs'
import { matchesSignal, description, picker } from './signal-search.js'
import { project, addressOK, ruleTypeAvailable } from '../editor.mjs'
import { operations, handlers, logic } from '../diagrams.mjs'

function add(parent, tag, text = '', click) {
  const element = document.createElement(tag);
  element.textContent = text;
  if (tag === 'button') {
    element.type = 'button';
    element.onclick = click;
  }
  parent.appendChild(element);
  return element;
}

export function openEditor(parent, profile, canvas, card, reload, initial, action, target, source, chart) {
  const selected = target?.id || initial.selected;
  let group = profile.rules.find(g => selected?.startsWith('r:' + g.id + '-')) || profile.rules[0];
  let model = project(profile, group);
  const dialog = document.createElement('div');
  dialog.className = 'automation-editor';
  dialog.innerHTML = `
    <div class="tools">
      <strong>Черновик</strong><select aria-label="Группа"></select>
      <button>Библиотека</button><button>Отменить</button><button>Повторить</button>
      <button>Авто</button><button>Параметры</button><button>Проверить</button>
      <button>Завершить</button>
    </div>
    <output role="status"></output>
    <div class="workspace">
      <div class="library"><input type="search" placeholder="Блок, устройство, тип, адрес" aria-label="Блок или сигнал"><div></div></div>
      <div class="drawing"></div><div class="inspector"></div>
    </div><datalist id="editor-addresses"></datalist>`;
  const [left, undo, redo, arrange, right, preview, close] = dialog.querySelectorAll('button');
  const [library, drawing, inspector] = dialog.querySelector('.workspace').children;
  const [search, items] = library.children;
  const suggestions = dialog.querySelector('datalist');
  const selector = dialog.querySelector('select');
  const notice = dialog.querySelector('output');
  const narrow = () => window.innerWidth <= 760;
  let pending, fieldsDirty, saved = false, view = { ...initial, selected }, busy = false;
  let diagrams, catalog, signals, ids, store;
  for (const item of profile.rules) selector.add(new Option(item.id, item.id));
  selector.value = group.id;
  selector.hidden = profile.rules.length === 1;
  function restore() {
    if (process.env.NODE_ENV === 'production') {
      store = require('../editor-save.mjs').openStore(model.snapshot())
        .then(write => ({ write }), error => ({ error: error.message }));
    }
    try {
      model.restore(readLayout(group.id));
    } catch { notice.textContent = 'Раскладка недоступна'; }
  }
  function status(message = '') {
    undo.disabled = !model.canUndo;
    redo.disabled = !model.canRedo;
    notice.textContent = [fieldsDirty ? 'Примените параметры к копии' :
      model.dirty() ? 'Есть несохранённые изменения' : 'Без изменений',
      pending && 'Выберите вход для ' + pending, message, 'Правил на схеме · ' + diagrams.length].filter(Boolean).join(' · ');
  }
  function discard(all = false) {
    return !busy && ((!fieldsDirty && !(all && model.dirty())) || confirm('Отменить несохранённые изменения?'));
  }
  function panel(target, show) {
    target.hidden = !show;
    if (show && narrow()) (target === library ? inspector : library).hidden = true;
    if (inspector.hidden) inspector.querySelector('.confirmation button')?.click();
    left.setAttribute('aria-pressed', !library.hidden);
    right.setAttribute('aria-pressed', !inspector.hidden);
  }
  left.onclick = () => panel(library, library.hidden);
  right.onclick = () => panel(inspector, inspector.hidden);
  function finish() {
    cleanup();
    if (!model.dirty() && !initial.filterActive) {
      Object.assign(initial, { selected: view.selected, wire: view.wire, page: view.page,
        x: view.x, y: view.y, scale: view.scale, positions: view.positions });
    }
    reload(saved);
  }
  close.onclick = () => { if (discard(true)) finish(); };
  dialog.onkeydown = event => {
    if (event.key !== 'Escape' || document.fullscreenElement || event.target.type === 'search') return;
    event.preventDefault();
    const cancel = inspector.querySelector('.confirmation button');
    if (cancel) cancel.click();
    else if (pending) { pending = null; highlight(); if (!fieldsDirty) draw(view.selected, true); }
    else close.onclick();
  };
  selector.onchange = () => {
    const next = profile.rules.find(item => item.id === selector.value);
    selector.value = group.id;
    if (!discard(true)) return;
    try {
      model = project(profile, next);
      group = next;
      selector.value = next.id;
      view = {};
      pending = null;
      restore();
      draw();
    } catch (error) { status(error.message); }
  };
  function history(action) {
    if (!discard()) return;
    action();
    pending = null;
    draw();
  }
  undo.onclick = () => history(() => model.undo());
  redo.onclick = () => history(() => model.redo());
  arrange.onclick = () => history(() => { model.arrange(); view = {}; });
  function create(type, operation) {
    if (!discard()) return;
    try {
      const id = model.create(type, operation);
      pending = null;
      panel(inspector, true);
      draw('r:' + id);
    } catch (error) { status(error.message); }
  }
  function libraryList() {
    items.replaceChildren();
    const query = search.value.toLowerCase().trim();
    const matches = title => title.toLowerCase().includes(query);
    add(items, 'strong', 'Добавить блок');
    for (const type of [1, 2]) if (ruleTypeAvailable(group, type) && matches(handlers[type]))
      add(items, 'button', '+ ' + handlers[type], () => create(type));
    logic.forEach((title, i) => {
      if (ruleTypeAvailable(group, 16) && matches(title)) add(items, 'button', '+ ' + title, () => create(16, i));
    });
    operations.forEach((title, i) => {
      if (ruleTypeAvailable(group, 15) && matches(title)) add(items, 'button', '+ ' + title, () => create(15, i));
    });
    add(items, 'strong', 'На схеме');
    function focus(id) {
      if (narrow()) panel(library, false);
      view.focusNode?.(id);
    }
    for (const item of diagrams.filter(rule => matches(rule.title + ' ' + rule.id)).slice(0, 40))
      add(items, 'button', item.title + ' · ' + item.id, () => focus('r:' + item.id));
    add(items, 'strong', 'Сигналы · первые 40');
    for (const node of catalog.nodes.filter(node => matchesSignal(node, query)).slice(0, 40)) {
      add(items, 'button', node.address + ' · ' + description(node), () => {
        if (!discard()) return;
        fieldsDirty = false;
        pending = node.address;
        if (narrow()) panel(library, false);
        if (ids.has('s:' + pending)) focus('s:' + pending);
        highlight();
      });
    }
  }
  search.oninput = libraryList;
  function highlight() {
    for (const pin of drawing.querySelectorAll('.inputs'))
      pin.classList.toggle('compatible', !!pending && addressOK('mode', pending) &&
        editable(pin.closest('button').dataset.node.slice(2)));
    status();
  }
  function editable(id) {
    return id.startsWith(group.id + '-') && !diagrams.find(item => item.id === id)?.unknown;
  }
  function inspect(rule, address, edge) {
    if (fieldsDirty) {
      status('Завершите редактирование или сбросьте поля');
      return;
    }
    inspector.replaceChildren();
    if (edge && action !== 'remove') panel(inspector, true);
    if (!rule) {
      add(inspector, 'strong', address);
      add(inspector, 'p', signals.get(address)?.title);
      add(inspector, 'button', 'Соединить с входом', () => {
        pending = address;
        highlight();
        if (narrow()) panel(inspector, false);
      });
      return;
    }
    add(inspector, 'strong', rule.title);
    add(inspector, 'small', rule.id);
    if (!editable(rule.id)) {
      add(inspector, 'p', rule.unknown ? 'Неизвестный тип · только чтение' : 'Выберите группу этого правила');
      return;
    }
    const route = catalog.routes.find(item => item.id === rule.id);
    const { params, type } = route;
    const index = model.row(rule.id);
    if (index < 0) return status('Правило отсутствует в группе');
    const form = add(inspector, 'form');
    const fields = [];
    function field(key, title, value, kind = 'text', channel) {
      const own = channel == null ? route.localOutputs[key] : route.localOutputs[key]?.[channel];
      if (own) {
        add(form,'code',own).className = 'fixed-output';
        if (value === own) value = '';
      }
      const label = add(form, 'label', own ? 'Дополнительный маршрут' : title);
      const el = add(label, kind === 'select' ? 'select' : 'input');
      if (kind === 'select') (type === 16 ? logic : operations).forEach((text, i) => el.add(new Option(text, i)));
      else el.type = kind === 'address' ? 'text' : kind;
      if (kind === 'address') el.setAttribute('list', suggestions.id);
      if (kind === 'number') { el.step = 'any'; el.required = true; }
      el.name = key;
      el.value = value ?? '';
      if (kind === 'readonly') {
        el.disabled = el.readOnly = true;
        return;
      }
      fields.push({ key, el, channel, original: el.value, kind, own });
      if (kind !== 'address') return;
      const incoming = ['mode','temp_addr','input2','values'].includes(key);
      picker(form, el, signals, incoming);
      if (edge && (incoming ? edge.from : edge.to) === 's:' + value) label.className = 'wire-field';
      const actions = add(form, 'div');
      if (incoming && pending) {
        const source = pending;
        add(actions, 'button', '← ' + source, () => { el.value = source; form.oninput(); });
      }
      if (!incoming && value) add(actions, 'button', 'Соединить →', () => {
        if (fieldsDirty) return status('Примените параметры');
        pending = value;
        highlight();
        if (narrow()) panel(inspector, false);
      });
      add(actions, 'button', 'Отсоединить', () => { el.value = ''; form.oninput(); });
    }
    field('mode', 'Вход · l / m', route.address, 'address');
    field('addr_out', 'Выход · l / m / n / e', params.addr_out, 'address');
    if (type === 10 || type === 16) field('input2', 'Второй вход', params.input2, 'address');
    if (type === 10) {
      field('out_left', 'Левый выход', params.out_left, 'address');
      field('out_right', 'Правый выход', params.out_right, 'address');
    }
    if (type === 12) field('temp_addr', 'Температура', params.temp_addr, 'address');
    if (type === 9 && 'rs_next' in group) {
      add(form, 'p', 'Для изменения каналов откройте обычную форму.');
      const ids = group.rs_channels[rule.id.split('=')[1]];
      let channel = 0;
      params.values_out?.forEach((out, i) => {
        if (!out) return;
        const slot = ids[channel++];
        if ([1,2].includes(Number(params.values_method?.[i])))
          field('values', 'Вход ' + slot, params.values[i], 'readonly');
        field('values_out', 'Выход ' + slot, out, 'readonly', i);
      });
    } else if (type === 9 && Array.isArray(params.values_out)) params.values_out.forEach((value, i) => {
      if ([1,2].includes(Number(params.values_method?.[i])) && Array.isArray(params.values))
        field('values', 'Вход ' + i, params.values[i], 'address', i);
      field('values_out', 'Выход ' + i, value, 'address', i);
    });
    if (type === 15 || type === 16) field('operation', 'Операция', params.operation ?? 0, 'select');
    if (type === 15) {
      field('interval_ms', 'Интервал, мс', params.interval_ms ?? 1000, 'number');
      field('low', 'Нижний порог', params.low ?? 0, 'number');
      field('high', 'Верхний порог', params.high ?? 1, 'number');
    } else {
      field('check', 'Проверка входа', params.check);
      field('val', 'Подстановка', params.val);
      if (![5,8].includes(type)) field('delay', 'Задержка, мс', params.delay ?? 0, 'number');
    }
    if (type === 15) {
      const op = form.elements.namedItem('operation');
      function relevant() {
        const value = Number(op.value);
        for (const name of ['low', 'high', 'interval_ms']) {
          const input = form.elements.namedItem(name);
          input.disabled = name === 'interval_ms' ? [0,4,5].includes(value) : value !== 0;
          input.parentNode.hidden = input.disabled;
        }
      }
      op.onchange = relevant;
      relevant();
    }
    const submit = add(form, 'button', 'Применить к копии');
    submit.type = 'submit';
    add(form, 'button', 'Сбросить поля', () => { fieldsDirty = false; draw('r:' + rule.id); });
    form.oninput = () => { fieldsDirty = true; status(); };
    form.onsubmit = event => {
      event.preventDefault();
      const changes = {};
      let source = route.address;
      for (const { key, el, channel, original, kind, own } of fields) {
        if (el.disabled || original === el.value) continue;
        if (key === 'mode') source = el.value;
        else if (channel != null) (changes[key] ??= [...params[key]])[channel] = el.value || own || '';
        else if (own) changes[key] = el.value || own;
        else changes[key] = ['number','select'].includes(kind) ? Number(el.value) : el.value;
      }
      try {
        model.update(index, source, changes);
        pending = null;
        draw('r:' + rule.id, true);
        status('Изменена только копия');
      } catch (error) { status(error.message); }
    };
    if (!model.dirty() && index < group.mode.length && /^rewriter-\d+-\d+:id=\d+$/.test(rule.id)) {
      add(inspector, 'button', 'Открыть обычную форму', () => {
        if (!discard(true)) return;
        finish();
        location.hash = process.env.NODE_ENV === 'development' && type < 15 ? group.id : rule.id;
      });
    }
  }
  function move(id, next, dx) {
    if (!discard()) return;
    const order = diagrams.map(item => item.id).filter(key => key !== id);
    model.move(order, id, next ? order.indexOf(next) : order.length, (view.positions[id]?.x || 0) + dx);
    draw('r:' + id, true);
  }
  function port(id, side, address, field) {
    if (!editable(id)) return status('Выберите группу этого правила');
    if (!discard()) return;
    fieldsDirty = false;
    if (side === 'outputs' && !address) {
      fieldsDirty = false;
      view.focusNode('r:' + id);
      panel(inspector, true);
      inspector.querySelector('[name=addr_out]')?.focus();
      return;
    }
    if (side === 'outputs') {
      pending = address;
      highlight();
      return;
    }
    fieldsDirty = false;
    panel(inspector, true);
    view.focusNode('r:' + id);
    if (!editable(id)) return;
    if (!pending) {
      inspector.querySelector('[name=' + (field || 'mode') + ']')?.focus();
      return;
    }
    if (!addressOK('mode', pending)) return status('Вход принимает только l или m');
    const fields = [...inspector.querySelectorAll('input:not(:disabled)')].filter(el =>
      field ? el.name === field : ['mode','input2','values','temp_addr'].includes(el.name) && el.value === address);
    if (fields.length !== 1) return status('Выберите вход в параметрах');
    fields[0].value = pending;
    fields[0].dispatchEvent(new Event('input', { bubbles: true }));
  }
  function remove(id, edge) {
    if (!discard() || !editable(id.slice(2))) return status('Проверьте группу и параметры');
    try {
      const index = model.row(id.slice(2));
      if (index < 0) return status('Правило отсутствует в группе');
      if (edge) model.disconnect(index, edge);
      else model.remove(index);
      pending = null;
      draw(id, true);
      if (narrow()) panel(inspector, false);
      status(edge ? 'Связь удалена' : 'Блок удалён');
    } catch (error) { status(error.message); }
  }
  function connect(target, address) {
    if (!editable(target.id.slice(2))) return status('Выберите группу этого правила');
    if (!discard()) return;
    fieldsDirty = false;
    pending = address;
    port(target.id.slice(2), 'inputs', target.port, target.field);
    if (fieldsDirty) inspector.querySelector('form').requestSubmit();
    if (!fieldsDirty && narrow()) panel(inspector, false);
  }
  function draw(focus, retain = false, wire) {
    fieldsDirty = false;
    ({ diagrams, catalog } = model.graph());
    const routes = new Map(catalog.routes.map(item => [item.id, item]));
    for (const rule of diagrams) {
      if (rule.unknown) continue;
      const { address, type, params } = routes.get(rule.id);
      rule.emptyInputs = [];
      if (!address || /^[lm]$/.test(address)) rule.emptyInputs.push('mode');
      if ([10,16].includes(type) && !params.input2) rule.emptyInputs.push('input2');
      if (type === 12 && !params.temp_addr) rule.emptyInputs.push('temp_addr');
    }
    signals = new Map(catalog.nodes.map(node => [node.address, node]));
    ids = new Set(diagrams.flatMap(rule => ['r:' + rule.id, ...[...rule.inputs, ...rule.outputs].map(a => 's:' + a)]));
    suggestions.replaceChildren();
    for (const node of catalog.nodes.slice(0, 500)) suggestions.appendChild(new Option(description(node), node.address));
    drawing.replaceChildren();
    inspector.replaceChildren();
    libraryList();
    const selected = focus || view.selected;
    const positions = model.positions();
    try { if (!model.dirty()) localStorage.setItem(layoutKey(group.id), JSON.stringify(positions)); }
    catch { add(inspector, 'small', 'Позиции сохраняются только до закрытия'); }
    view = { positions, editor: { select: inspect, move, port, remove, connect }, scale: view.scale,
      page: focus && !retain && !action ? undefined : view.page, wire,
      limit: retain && diagrams.length > 30 ? view.limit : undefined,
      selected: ids.has(selected) ? selected : diagrams.length ? 'r:' + diagrams[0].id : null,
      x: retain ? view.x : undefined, y: view.y };
    if (diagrams.length) canvas(drawing, diagrams, signals, catalog.routes, diagrams, '', view, card, chart);
    else add(drawing, 'p', 'Выберите блок в библиотеке');
    highlight();
  }
  preview.onclick = async () => {
    if (fieldsDirty) return status('Сначала примените параметры к копии');
    panel(inspector, true);
    inspector.replaceChildren();
    const { errors, changes, warnings, chains } = model.preview();
    add(inspector, 'strong', 'Изменено правил · ' + changes.length);
    for (const message of errors) add(inspector, 'p', message);
    for (const message of warnings) add(inspector, 'p', 'Внимание · ' + message);
    const summary = add(inspector, 'div');
    if (changes.length) {
      for (const chain of chains) add(summary, 'p', chain);
      const details = add(summary, 'details');
      add(details, 'summary', 'Технические детали');
      add(details, 'pre', changes.join('\n'));
    }
    add(inspector, 'button', 'Экспорт копии JSON', () => {
      const a = document.createElement('a');
      a.download = group.id + '.json';
      a.href = URL.createObjectURL(new Blob([JSON.stringify(model.snapshot(), null, 2)], { type: 'application/json' }));
      a.click();
      setTimeout(() => URL.revokeObjectURL(a.href), 1000);
    });
    let write;
    if (process.env.NODE_ENV === 'development') {
      if (group.id !== 'rewriter-0' || document.querySelector('aside select')?.value !== 'normal') {
        add(inspector, 'p', 'Запись доступна только для rewriter-0 в штатном режиме');
        return;
      }
      write = require('../dev/device').applyCopy;
    } else {
      const note = add(inspector, 'p', 'Проверка версии группы…');
      const result = await store;
      if (!note.isConnected) return;
      if (!result.write) {
        note.textContent = 'Запись на ESP недоступна. ' + result.error;
        return;
      }
      write = result.write;
      note.textContent = 'Запись перезапустит правила этой группы. ' +
        ('rs_next' in group ? 'После удаления сохранённого блока откат недоступен.' :
          profile.rules.length === 1 ? 'Откат доступен до смены группы или закрытия редактора.' :
          'Откат доступен для изменений параметров до смены группы или закрытия редактора.');
    }
    const apply = async rollback => {
      if (busy || fieldsDirty || !summary.isConnected) return;
      busy = dialog.inert = true;
      try {
        await model.save(write, rollback);
        Object.assign(group, model.snapshot());
        saved = true;
        draw();
        const result = process.env.NODE_ENV === 'development' ? 'Сохранено на стенде' : 'Сохранено и проверено на ESP';
        status(rollback ? 'Копия восстановлена' : result +
          (model.canRestore ? ' · Для отката нажмите «Проверить» → «Вернуть предыдущую копию»' : ''));
      } catch (error) { status(error.message); }
      finally { busy = dialog.inert = false; }
    };
    function actionButton(title, rollback) {
      const button = add(inspector, 'button', title, () => {
        if (process.env.NODE_ENV === 'development') return apply(rollback);
        if (busy || fieldsDirty || inspector.hidden || !button.isConnected || button.disabled) return;
        button.disabled = true;
        const prompt = add(inspector, 'div');
        prompt.className = 'confirmation';
        prompt.setAttribute('role', 'group');
        add(prompt, 'strong', (rollback ? 'Вернуть предыдущую копию ' : 'Записать изменения ') + group.id + ' на ESP?');
        const cancel = add(prompt, 'button', 'Отмена', () => {
          prompt.remove();
          button.disabled = false;
          button.focus();
        });
        add(prompt, 'button', rollback ? 'Подтвердить откат' : 'Подтвердить запись', event => {
          if (busy || fieldsDirty || !prompt.isConnected || inspector.hidden || event.detail > 1) return;
          prompt.remove();
          button.disabled = false;
          apply(rollback);
        });
        cancel.focus();
      });
    }
    if (model.dirty() && changes.length && !errors.length)
      actionButton(process.env.NODE_ENV === 'development' ? 'Записать на стенде' : 'Записать на ESP', false);
    if (model.canRestore) actionButton('Вернуть предыдущую копию', true);
  };
  dialog.setAttribute('aria-label', 'Редактор ReSender');
  panel(library, action === 'add');
  panel(inspector, action === 'inspect');
  const media = window.matchMedia?.('(max-width: 760px)');
  function resize() {
    panel(library, !narrow());
    panel(inspector, !narrow());
    if (view.selected) view.focusNode?.(view.selected);
  }
  function unload(event) {
    if (fieldsDirty || model.dirty()) { event.preventDefault(); event.returnValue = ''; }
  }
  function cleanup() {
    if (process.env.NODE_ENV === 'production') inspector.replaceChildren();
    dialog.dispatchEvent(new Event('close'));
    media?.removeEventListener('change', resize);
    window.removeEventListener('beforeunload', unload);
  }
  dialog.leave = () => {
    if (!discard(true)) return false;
    cleanup();
    return true;
  };
  restore();
  const old = [...parent.childNodes];
  parent.replaceChildren(dialog);
  try {
    draw(selected, action !== 'inspect', target ? null : initial.wire);
    if (action === 'remove') remove(selected, initial.wire);
    if (action === 'connect') connect(target, source);
    action = null;
  } catch (error) {
    parent.replaceChildren(...old);
    throw error;
  }
  if (process.env.NODE_ENV === 'development') require('../dev/simulation-panel').attachClock(dialog);
  media?.addEventListener('change', resize);
  window.addEventListener('beforeunload', unload);
}
