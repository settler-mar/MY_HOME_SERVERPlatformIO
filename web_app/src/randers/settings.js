import { picker, description } from './signal-search.js'
import { getPost } from '../ajax.js'
import { operations, logic } from '../diagrams.mjs'

const labels = {
  operation: 'Операция', interval_ms: 'Интервал, мс', low: 'Нижний порог', high: 'Верхний порог',
  addr_out: 'Адрес выхода', temp_addr: 'Адрес температуры', input2: 'Второй вход',
  check: 'Проверка входа', val: 'Подстановка', delay: 'Задержка, мс',
  publish_value: 'Публикация результата', unit: 'Единица измерения',
  connect: 'Подключение NTC', vcc: 'Напряжение питания, В', r_bals: 'Сопротивление, Ом',
  depth: 'Размер окна', interval: 'Интервал', out_left: 'Левый выход', out_right: 'Правый выход',
  if_v1: 'Левая часть', if_mode: 'Сравнение', if_v2: 'Правая часть',
  values: 'Вход канала', values_out: 'Выход канала', values_mode: 'Режим канала'
};
const options = {
  connect: ['К питанию', 'К земле'], publish_value: ['Нет', 'Значения и WebSocket'],
  interval_type: ['Секунды', 'События'], is_or: ['0', '1'],
  values_mode: ['Изменение → покой', 'Покой → изменение', 'Оба перехода'],
  values_method: ['Нет', 'Значение', 'Разность', 'Константа']
};

const operands = ['A', 'B', 'B − A', 'A − B', 'A + B'];
const addresses = ['addr_out', 'temp_addr', 'input2', 'out_left', 'out_right', 'values_out', 'values'];
const limits = ['in_min', 'in_max', 'out_min', 'out_max'];
const floats = ['low', 'high', 'vcc', 'r_bals', 'val_a', 'val_b', 'val_c', 'var_a', 'var_b', 'var_c', 'var_d'];

function request(path, body = '') {
  return new Promise((resolve, reject) => {
    getPost(path, body, text => {
      try { resolve(JSON.parse(text)); }
      catch { reject(new Error('Неверный ответ устройства')); }
    }, body ? 'POST' : 'GET', code => reject(new Error(code ? 'HTTP ' + code : 'Нет связи')), 0);
  });
}

function equal(a, b) {
  return JSON.stringify(a) === JSON.stringify(b);
}

export function openSettings(panel, route, view, signals) {
  const match = /^(rewriter-\d+)-(\d+):id=(\d+)$/.exec(route.id);
  const dialog = document.createElement('dialog');
  dialog.className = 'rule-settings';
  panel.appendChild(dialog);
  dialog.innerHTML = `
    <div class="tools"><strong>Настройки блока</strong><button type="button">Закрыть</button></div>
    <p></p><form><fieldset></fieldset><output role="status"></output>
    <div class="tools"><button type="button" hidden>Изменить</button>
    <button type="submit" disabled>Проверить изменения</button></div></form>`;
  const form = dialog.querySelector('form');
  const fields = form.querySelector('fieldset');
  const status = form.querySelector('output');
  const [close, edit, submit] = dialog.querySelectorAll('button');
  const title = dialog.querySelector('p');
  title.textContent = route.id + ' · Вход ' + (route.address || 'не задан');
  let busy = false;
  close.onclick = () => dialog.close();
  dialog.oncancel = event => { if (busy) event.preventDefault(); };
  dialog.onclose = () => dialog.remove();
  dialog.showModal();

  if (!match || Number(match[2]) !== route.type || Number(match[3]) > 255) {
    status.textContent = 'Не удалось определить номер блока. Изменения недоступны.';
    return;
  }
  const [, group, type, index] = match;
  const original = route.params;
  const defaults = { addr_out: '', check: '', val: '', publish_value: 0, unit: '' };
  if (![5, 8].includes(route.type)) defaults.delay = 0;
  if (route.type === 16) Object.assign(defaults, { operation: 0, input2: '' });
  if (route.type === 15) Object.assign(defaults, { operation: 0, interval_ms: 1000, low: 0, high: 1 });
  const controls = [];
  const values = { ...defaults, ...original };
  const readonly = process.env.NODE_ENV === 'development' &&
    ['branches', 'chain', 'empty'].includes(document.querySelector('aside select')?.value);
  if (process.env.NODE_ENV !== 'development') {
    const link = document.createElement('a');
    link.href = '#' + route.id;
    link.textContent = 'Открыть полную форму';
    title.append(document.createElement('br'), link);
  }

  const suggestions = document.createElement('datalist');
  suggestions.id = 'rule-addresses';
  for (const signal of signals.values()) suggestions.appendChild(new Option(description(signal), signal.address));
  dialog.appendChild(suggestions);
  const variants = { ...options };
  if (route.type === 16) variants.operation = logic;
  if (route.type === 15) variants.operation = operations;
  if (route.type === 10) Object.assign(variants, { mode: ['−', '/'], mode_v1: operands, mode_v2: operands });
  if (route.type === 9) Object.assign(variants, { mode: options.values_mode, mehod: options.values_method });
  if (route.type === 6) variants.mode = ['ax³ + bx² + cx + d', 'a / (bx + c) + d'];

  function field(name, value, i) {
    const label = document.createElement('label');
    const text = (labels[name] || name) + (i == null ? '' : ' [' + i + ']');
    label.textContent = text;
    const choices = variants[name];
    const input = document.createElement(choices ? 'select' : 'input');
    if (choices) {
      choices.forEach((item, key) => input.add(new Option(item, key)));
      if (!choices[value]) input.add(new Option(String(value), value));
    } else if (typeof value === 'number' || limits.includes(name)) {
      input.type = 'number';
      input.step = floats.includes(name) || limits.includes(name) ? 'any' : '1';
      input.required = true;
      if (name === 'delay' || name === 'interval_ms' || name === 'depth') {
        input.step = 1;
        input.min = name === 'depth' ? 1 : 0;
        input.max = name === 'depth' ? 30 : 2147483647;
      }
      if (['vcc', 'r_bals'].includes(name)) input.min = 0.000001;
    }
    if (addresses.includes(name)) input.setAttribute('list', suggestions.id);
    if (name === 'values_out' && value) input.required = true;
    if (name.startsWith('trim_') || name === 'values_method_fix_value') input.min = 0;
    if (name === 'values_method_fix_value') input.max = 255;
    if (name === 'if_mode' || (name === 'mode' && !choices) ||
        (route.type === 9 && i != null && !original.values_out?.[i])) input.disabled = true;
    input.name = name + (i == null ? '' : '[]');
    input.value = value;
    label.appendChild(input);
    fields.appendChild(label);
    if (!input.disabled && addresses.includes(name) && !choices)
      picker(fields, input, signals, ['temp_addr','input2','values'].includes(name));
    controls.push({ name, value, i, input, text });
  }
  for (const [name, value] of Object.entries(values)) {
    const items = Array.isArray(value) ? value : [value];
    if (!/^[a-zA-Z][a-zA-Z0-9_]*$/.test(name) || ['id', 'type', 'plain'].includes(name) ||
        items.some(v => typeof v !== 'string' && typeof v !== 'number')) {
      fields.disabled = true;
      status.textContent = 'Неизвестный формат параметров. Доступен только просмотр.';
      return;
    }
    items.forEach((item, i) => field(name, item, Array.isArray(value) ? i : null));
  }
  if (readonly) {
    fields.disabled = true;
    status.textContent = 'Тестовый набор доступен для просмотра. Для изменения выберите штатный режим.';
    return;
  }

  async function current() {
    // Reading the group without id also checks the input address.
    const block = await request('/' + group);
    if (block.id !== group || block.mode?.[index] !== route.address ||
        Number(block.mode_type?.[index]) !== route.type) throw new Error('Правило изменилось');
    const raw = block.mode_param?.[index];
    return typeof raw === 'string' ? JSON.parse(raw) : raw;
  }

  const changed = () => controls.filter(c => String(c.value) !== c.input.value);
  form.oninput = () => {
    submit.disabled = !changed().length;
    status.textContent = submit.disabled ? '' : 'Есть несохранённые изменения';
    close.textContent = submit.disabled ? 'Закрыть' : 'Отменить изменения';
  };
  edit.onclick = () => {
    fields.disabled = false;
    edit.hidden = true;
    submit.textContent = 'Проверить изменения';
    form.oninput();
  };
  form.onsubmit = async event => {
    event.preventDefault();
    const changes = changed();
    if (busy || !changes.length) return;
    if (!fields.disabled) {
      const number = key => Number(fields.elements.namedItem(key)?.value);
      if (route.type === 16 && !/^[lm]\S+$/.test(fields.elements.namedItem('input2').value)) {
        status.textContent = 'Для второго входа нужен адрес l или m с именем.';
        return;
      }
      if (route.type === 16 && fields.elements.namedItem('input2').value.startsWith('m') &&
          new TextEncoder().encode(fields.elements.namedItem('input2').value.slice(1)).length < 4) {
        status.textContent = 'Тема MQTT должна содержать не менее 4 байт.';
        return;
      }
      if (route.type === 15 && (!Number.isFinite(Math.fround(number('low'))) ||
          !Number.isFinite(Math.fround(number('high'))) || !(Math.fround(number('low')) < Math.fround(number('high'))))) {
        status.textContent = 'Проверьте нижний и верхний пороги.';
        return;
      }
      if (route.type === 3) {
        for (const side of ['in', 'out']) {
          if (side + '_min' in original && !(Math.fround(number(side + '_min')) < Math.fround(number(side + '_max')))) {
            status.textContent = 'Минимум должен быть меньше максимума.';
            return;
          }
        }
      }
      if (route.type === 14 && number('trim_lo') + number('trim_hi') >= number('depth')) {
        status.textContent = 'Оставьте хотя бы один отсчёт в окне.';
        return;
      }
      const invalid = controls.find(c => {
        if (!addresses.includes(c.name)) return false;
        if (c.name === 'values') {
          const method = controls.find(item => item.name === 'values_method' && item.i === c.i);
          if (![1, 2].includes(Number(method?.input.value))) return false;
          if (!c.input.value) return true;
        }
        return changes.includes(c) && c.input.value && !/^[lmne].+/.test(c.input.value);
      });
      if (invalid) {
        status.textContent = 'Укажите адрес с префиксом l, m, n или e.';
        invalid.input.focus();
        return;
      }
      status.textContent = changes.map(c => c.text + '   ' + JSON.stringify(c.value) + ' → ' +
        JSON.stringify(c.input.value)).join('\n') + (process.env.NODE_ENV === 'development' ?
        '\nЗапись только в этой вкладке.' : '\nИзменения сразу повлияют на устройство.');
      fields.disabled = true;
      edit.hidden = false;
      submit.textContent = 'Сохранить';
      status.scrollIntoView({ block: 'nearest' });
      return;
    }
    busy = close.disabled = edit.disabled = submit.disabled = true;
    status.textContent = 'Проверка исходных настроек…';
    let sent = false;
    try {
      const before = await current();
      if (!dialog.isConnected) return;
      if (!equal(before, original)) throw new Error('Настройки изменились. Обновите схему');
      const body = new URLSearchParams({ id: index, type });
      for (const c of controls) {
        if (Object.hasOwn(original, c.name) || changes.includes(c))
          body.append(c.input.name, c.input.value);
      }
      if (route.type === 11) body.set('preset', '0');
      sent = true;
      status.textContent = 'Запись и повторное чтение…';
      const reply = await request('/' + group + '-' + type, body.toString());
      if (String(reply.id) !== index || String(reply.type) !== type) throw new Error('Ответ другого блока');
      const after = await current();
      for (const c of controls) {
        const actual = c.i == null ? after[c.name] ?? defaults[c.name] : after[c.name]?.[c.i];
        if (String(actual) === c.input.value) continue;
        if (floats.includes(c.name) && Math.fround(actual) === Math.fround(c.input.value)) continue;
        if (limits.includes(c.name) && Number(actual) === Number(Math.fround(c.input.value).toFixed(6))) continue;
        if (!(typeof actual === 'number' && actual === Number(c.input.value)))
          throw new Error('Расхождение в поле «' + c.text + '»');
      }
      if (!dialog.isConnected) return;
      status.textContent = process.env.NODE_ENV === 'development' ? 'Изменения подтверждены в этой вкладке.' :
        'Текущие параметры подтверждены. Запись во флеш-память не проверена.';
      submit.hidden = edit.hidden = true;
      close.textContent = 'Вернуться к схеме';
      dialog.onclose = () => {
        dialog.remove();
        if (panel.isConnected) view.reload(route.id);
      };
    } catch (error) {
      status.textContent = (sent ? 'Запись не подтверждена. ' : 'Запись отменена. ') + error.message;
      if (sent) {
        edit.hidden = submit.hidden = true;
        close.textContent = 'Обновить схему';
        dialog.onclose = () => {
          dialog.remove();
          if (panel.isConnected) view.reload(route.id);
        };
      } else edit.disabled = submit.disabled = false;
    } finally {
      busy = close.disabled = false;
    }
  };
}
