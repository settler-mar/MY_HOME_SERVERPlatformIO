import './fpm.css';
import './port-fields.css';
import {arrayToQueryString, serialize_form, formSnapshot, buttonColor, addClassWithCalback} from '../utils.js'
import {getPost} from '../ajax.js'
import spa_page from '../spa.js';
import {color_check} from './custom_elements/color_check.js';

const linkAlert = message => window.showAlert ? window.showAlert(message) : window.alert(message);

const form_element_map = {
  "text": (root, el, values) => {
    let val = values[el.name];
    if (el._index !== undefined) val = val?.[el._index];
    root.innerHTML = val ?? '';
  },
  "hidden": (root, el, values) => {
    let input = document.createElement('input');
    input.type = "hidden";
    input.dataset.draftIgnore = "";
    input.name = el.name;
    let val = values[el.name];
    if (el._index !== undefined) val = val[el._index] ?? '';
    input.value = val;
    root.appendChild(input);
    root.classList.add('hidden');
    return input;
  },
  "input": (root, el, values) => {
    let input = document.createElement('input');
    if (el.number) {
      input.type = 'number';
      for (const key of ['min', 'max', 'step']) {
        if (el.number[key] !== undefined) input[key] = el.number[key];
      }
      if (el.number.required) input.required = true;
    }
    input.name = el.name;
    let val = values[el.name] ?? '';
    if (el._index !== undefined) val = val[el._index] ?? '';
    input.value = el.isJson && typeof val === 'object' ? JSON.stringify(val) : val;
    if (el.class) input.classList.add(el.class);
    root.appendChild(input);

    if (el.placeholder) input.placeholder = el.placeholder;

    if (el.isJson) {
      let textarea = null;
      root.classList.add('json');
      input.onfocus = function () {
        if (!textarea) {
          textarea = document.createElement('textarea');
          textarea.name = el.name;
          textarea.classList.add('popup_editor');
          root.appendChild(textarea);
          textarea.oninput = textarea.onblur = function () {
            input.value = this.value;
          }
          textarea.onfocusout = textarea.onblur;
        }
        textarea.value = this.value;
        setTimeout(function (textarea) {
          textarea.focus()
        }, 200, textarea)
        textarea.focus();
      }
    }
    return input;
  },
  "checkbox": (root, el, values) => {
    let val_list = el.value || 1;
    if (typeof (val_list) != "object") {
      val_list = [val_list];
    }
    let val = values[el.name];
    if (el._index !== undefined) val = val[el._index] ?? '';

    let out = [];
    let index = 0;
    for (let v in val_list) {
      let label = document.createElement('label');
      label.className = 'radio';
      root.appendChild(label);
      let input = document.createElement('input');
      input.type = "checkbox";
      input.name = el.name;
      if (el.enabled === false) input.disabled = true;
      input.value = v;
      input.checked = (val.indexOf(v) >= 0 || val.indexOf(parseInt(v)) >= 0);
      let span = document.createElement('span');
      if (process.env.NODE_ENV === 'development' && values.id === 'gpio') {
        index = Math.log2(Number(v));
        span.dataset.gpio = String(index);
        if (input.disabled) input.removeAttribute('name');
      }
      if (el.update_name) input.setAttribute('update', el.update_name + '.' + index);
      label.appendChild(input);
      span.setAttribute('on', el.state.on || 'ON');
      span.setAttribute('off', el.state.off || 'OFF');
      span.style.width = el.width || '40px';
      label.appendChild(span);

      out.push(input);
      index++;
    }

    return out;
  },
  "select": (root, el, values) => {
    let select = document.createElement('select');
    if (el.class) select.classList.add(el.class);
    select.name = el.name;
    root.appendChild(select);
    let val_list = el.variant || {};
    let val = values[el.name];
    if (el._index !== undefined && val) val = val[el._index] ?? '';
    for (let v in val_list) {
      let option = document.createElement('option');
      option.value = v;
      option.innerHTML = val_list[v];
      if (val == v) option.selected = true;
      select.appendChild(option);
    }
    return select;
  },
  "href": (root, el, values) => {
    // <a href="#rewriter-0-11:id=0">config</a>
    let a = document.createElement('a');
    let val = values[el.name];
    if (el._index !== undefined) val = val[el._index] ?? '';

    a.href = val;
    let description = values[el.description ? (el.vals_sufix || '') + el.description : el.name];
    if (el._index !== undefined) description = description[el._index] || '';

    a.innerHTML = description;
    root.appendChild(a);
    return a;
    // root.innerHTML = '<a href="' + values[el.name] + '">' + values[el.name] + '</a>';
  },
  "submit": (root, el, values) => {
    let input = document.createElement('input');
    input.type = "submit";
    buttonColor(input, el.color);
    input.value = el.title || el.value || 'Save';
    if (el.class) input.classList.add(el.class);
    root.appendChild(input);
    if (el.vars) {
      input.onclick = function (e) {
        form_submit.bind(root.closest('form'))(e, JSON.parse(JSON.stringify(el.vars)), el.draft !== false)
      }
    }
    return input;
  },
  "button": (root, el, values) => {
    let input = document.createElement('input');
    input.type = el.actionGroup ? "button" : "submit";
    buttonColor(input, el.color);
    input.value = el.title || el.value || 'Save';
    if (el.class) input.classList.add(el.class);
    root.appendChild(input);
    if (el.vars) {
      input.onclick = function (e) {
        if (el.actionGroup && !input.form.reportValidity()) {
          e.preventDefault();
          return;
        }
        form_submit.bind(input.form)(e, JSON.parse(JSON.stringify(el.vars)), el.draft !== false)
      }
    }
    return input;
  },
  "color": (root, el, values) => {
    let input = document.createElement('input');
    input.type = 'hidden';
    input.name = el.name;
    let val = values[el.name] ?? '';
    if (el._index !== undefined) val = val[el._index] ?? '';
    input.value = val;
    root.appendChild(input);

    color_check(root, val, function (color) {
      input.value = color;
    });
    return input;
  },
  "bites": (root, el, values) => {
    let input = document.createElement('input');
    input.type = 'hidden';
    input.name = el.name;
    let val = values[el.name] || 0;
    if (el._index !== undefined) val = val[el._index] || 0;
    input.value = val;
    root.appendChild(input);

    let wrap = document.createElement('div');
    wrap.className = 'bits_checkbox';
    root.appendChild(wrap);

    let vals = parseInt(val).toString(2)
    let l = vals.length - 1;

    let result = [];
    for (let index in el.value) {
      let item = el.value[index];
      let label = document.createElement('label');
      label.className = 'radio';
      wrap.appendChild(label);
      let inp_ch = document.createElement('input');
      inp_ch.type = "checkbox";
      result.push(vals[l - index] == '1')
      inp_ch.checked = result[index];
      label.appendChild(inp_ch);
      let val_el = document.createElement('span');
      val_el.innerHTML = item;
      label.appendChild(val_el);

      inp_ch.addEventListener('change', function () {
        result[index] = this.checked;
        let calc_v = 0;
        for (let i = 0; i < result.length; i++) {
          if (result[i]) {
            calc_v += Math.pow(2, i);
          }
        }
        input.value = calc_v;
      })

    }
    return input;
  },
  "temperature_channels": (root, el, values) => {
    const parsed_count = parseInt(values.channel_count, 10);
    const channel_count = Number.isFinite(parsed_count) ? Math.max(1, Math.min(parsed_count, 8)) : 7;
    const mask_input = document.createElement('input');
    mask_input.type = 'hidden';
    mask_input.name = 'channel_mask';
    mask_input.value = parseInt(values.channel_mask, 10) || 0;
    root.appendChild(mask_input);

    const bits = document.createElement('div');
    bits.className = 'bits_checkbox';
    root.appendChild(bits);
    for (let channel = 0; channel < channel_count; channel++) {
      const label = document.createElement('label');
      label.className = 'radio';
      const checkbox = document.createElement('input');
      checkbox.type = 'checkbox';
      checkbox.checked = (parseInt(mask_input.value, 10) & (1 << channel)) !== 0;
      const caption = document.createElement('span');
      caption.innerHTML = 'CH' + (channel + 1);
      label.appendChild(checkbox);
      label.appendChild(caption);
      bits.appendChild(label);
      checkbox.addEventListener('change', () => {
        let mask = 0;
        bits.querySelectorAll('input[type=checkbox]').forEach((item, index) => {
          if (item.checked) mask |= 1 << index;
        });
        mask_input.value = mask;
      });
    }

    const interval = document.createElement('input');
    interval.name = 'poll_interval';
    interval.value = values.poll_interval || '';
    interval.placeholder = '1-3600 seconds';
    root.appendChild(interval);

    for (let channel = 0; channel < channel_count; channel++) {
      const correction = document.createElement('input');
      correction.name = 'correction_' + (channel + 1);
      correction.value = values['correction_' + (channel + 1)] || '0.0';
      correction.placeholder = '-50.0 … 50.0';
      root.appendChild(correction);
    }
  },
  "multiinput": multiinput,
  "command_form": render_command_form,
}

function groupFormFields(form, sections, fields) {
  const labels = Array.from(form.children);
  for (const section of sections) {
    const members = [];
    for (const name of section.fields) {
      fields.forEach((field, index) => {
        if (field.name !== name || !labels[index]) return;
        members.push(labels[index]);
        labels[index] = null;
      });
    }
    if (!members.length) continue;
    const collapsible = typeof section.collapsed === 'boolean';
    const block = document.createElement(collapsible ? 'details' : 'fieldset');
    block.className = 'form-section';
    if (section.compact) block.classList.add('compact-fields');
    const heading = document.createElement(collapsible ? 'summary' : 'legend');
    heading.textContent = section.title;
    if (collapsible) {
      block.open = !section.collapsed;
      block.addEventListener('invalid', () => { block.open = true; }, true);
    }
    form.insertBefore(block, members[0]);
    block.append(heading, ...members);
  }
}

// JSON visibility rules are UI-only. Hidden controls retain their submitted values.
function bindFieldVisibility(form, fields) {
  if (!fields.length) return;
  const refresh = () => {
    for (const {row, rule, controls} of fields) {
      const target = form.contains(row) ? row : controls[0]?.element;
      if (!target) continue;
      const visible = Object.entries(rule).every(([name, expected]) => {
        const source = form.elements.namedItem(name);
        if (!source) return false;
        const value = source.type === 'checkbox' && !source.checked ? '' : source.value;
        const allowed = Array.isArray(expected) ? expected : [expected];
        return allowed.some(item => String(item) === value);
      });
      target.hidden = !visible;
      // Disable native validation, not serialization, while the field is hidden.
      for (const control of controls) {
        if (!visible && !control.hidden) {
          control.disabled = control.element.disabled;
          control.element.disabled = true;
        } else if (visible && control.hidden) {
          control.element.disabled = control.disabled;
        }
        control.hidden = !visible;
      }
    }
  };
  form.addEventListener('input', refresh);
  form.addEventListener('change', refresh);
  refresh();
}

function fixedAddress(field, path) {
  const {name, type} = field;
  if ((path === '/clock' || path === '/time') && (type === 'text' || type === 'addr_out') &&
      /^(time|time_short|date|datetime|timestamp|temp)_addr$/.test(name)) return true;
  if (type !== 'text') return false;
  if (/^local_name(_|$)/.test(name) || ['addr_analog','addr_d','addr_counter','addr_reacalc','out_addr','addr_send'].includes(name))
    return true;
  if (name === 'address') return /^\/ads1115(-|$)/.test(path);
  if (name === 'code') return /^\/(analog|bh1750|bme280)(-|$)/.test(path);
  return ['pump_addr','valve_addr'].includes(name) || /^(out|state|feedback)_.*_addr$/.test(name);
}

export function render_form(pageName, data, values, url) {
  let form = document.createElement('form');
  form.method = "post";
  if (data.guardDrafts) form.guardDrafts = data.guardDrafts;
  form.action = /^\/rewriter-\d+-\d+$/.test(data.url) && values?.id != null ? data.url : url;
  if (/\/my_home_link(?:[?#]|$)/.test(form.action)) {
    form.action = '/my_home_link';
    form.linkConfig = values || {};
  }
  if (values?.bus_revision != null) form.dataset.busRevision = values.bus_revision;
  form.onsubmit = (e) => {
    e.preventDefault()
    if (data.submit === false) return
    form_submit.bind(form)(e, {})
  }

  let types = data.types || {};

  const path = (url || data.url || '').split('?')[0];
  const fields = (data.data || []).filter(field => !fixedAddress(field, path));
  const conditionalFields = [];
  if (fields.length) {
    for (let el of fields) {
      // Ранние шаблоны RS-485 не задают группу команд режима.
      if (url === '/my_485' && el.type === 'button' && !el.actionGroup &&
          el.vars?.command === 0 && [0, 1].includes(el.vars.mode)) {
        el = {...el, title:false, actionGroup:'Bus mode', value:el.vars.mode ? 'Discovery' : 'Normal'};
      }
      let label = document.createElement('label');
      label.className = 'label';
      if (el.submit === undefined && el.title != null && el.title !== false) {
        label.setAttribute('text', el.title);
      } else {
        label.classList.add('no_title');
      }
      form.appendChild(label);

      render_el(label, el, values, types);
      if (el.visibleWhen && Object.keys(el.visibleWhen).length) {
        const controls = [...label.querySelectorAll("input, select, textarea, button")]
          .map(element => ({element, hidden:false, disabled:element.disabled}));
        conditionalFields.push({row:label, rule:el.visibleWhen, controls});
      }
      if (((el.actionGroup || process.env.NODE_ENV === 'development') && el.type === 'button' &&
          el.vars && !el.vars.save_settings && !el.vars.save_devices) ||
          (el.actionGroup && el.type === 'input'))
        label.dataset.actionGroup = el.actionGroup || '';
    }
  }

  if (data.layout && require('./fpm').layoutFpm(form, data, values) === false) {
    form.onsubmit = event => event.preventDefault();
    form.replaceChildren('Incomplete settings. Reload the page.');
    return form;
  }
  if (data.sections?.length) groupFormFields(form, data.sections, fields);
  if (!data.layout && form.querySelector('[data-action-group]'))
    require('./actions').groupActions(form);

  if (data.submit !== false) {
    let submit = document.createElement('input');
    submit.type = "submit";
    buttonColor(submit, data.color);
    submit.value = "Save";
    form.appendChild(submit);
  }

  if (process.env.NODE_ENV === 'development' && data.ports)
    require('./port-fields').configurePorts(form, data, values);
  bindFieldVisibility(form, conditionalFields);
  if (data.draft ?? (data.type !== 'command_form')) form.draftBaseline = formSnapshot(form);
  return form;
}

export function render_command_form(root, el, values, url) {
  // В группе первый аргумент содержит имя страницы. Вложенное поле получает узел DOM.
  if (typeof root === 'string')
    return render_form(root, el, values, url);

  let form = document.createElement('form');
  form.method = "post";
  form.action = el.url || root.closest('form').action;
  form.classList.add('mini_form');
  root.appendChild(form);
  form.classList.add('mini_form_wrap');

  if (el.submit !== undefined && el.submit === false) {
    form.onsubmit = function (e) {
      e.preventDefault()
    }
  }

  for (let els_data of el.data) {
    els_data.class = 'mini_form'
    render_el(form, els_data, values, el.types || {});
  }
  return form;
}


function render_el(root, el_data, values, types) {
  if (el_data.info) {
    let info = document.createElement('div');
    info.className = 'info_blk';
    info.innerHTML = Array.isArray(el_data.info) ? el_data.info.join('<br>') : el_data.info;
    root.appendChild(info);
  }
  if (el_data.maxLine !== el_data.minLine) {
    if (el_data.maxLine) {
      root.setAttribute('data-max-line', el_data.maxLine);
    }
    if (el_data.minLine) {
      root.setAttribute('data-min-line', el_data.minLine);
    }
  }

  if (el_data.type.startsWith('addr_')) {
    // Схема маршрутов загружается отдельно. Сохраняем полный адрес и до её получения.
    if (!spa_page.base_types[el_data.type]) return form_element_map.input(root,el_data,values);
    let wrap = document.createElement('div');
    wrap.className = 'group-addr';
    root.appendChild(wrap);

    let el_tpl = JSON.parse(JSON.stringify(spa_page.base_types[el_data.type]));
    let vals = {};
    const raw = values[el_data.name];
    const val = String((el_data._index == null ? raw : raw?.[el_data._index]) ?? '');
    const prefix = /^[lmne]/.test(val) ? val[0] : '';

    let inp = document.createElement('input');
    inp.type = 'hidden';
    inp.name = el_data.name;
    inp.value = val;
    wrap.appendChild(inp);

    vals[el_data.name + '_mode'] = prefix;
    vals[el_data.name + '_addr'] = val.slice(prefix.length);
    el_tpl[0].name = el_data.name + '_mode';
    el_tpl[1].name = el_data.name + '_addr';
    el_tpl[1].type = 'input';
    let els = render_cosum_el(wrap, el_tpl, el_data, vals, types);
    if (val && els[0].value !== prefix)
      els[0].add(new Option(prefix ? 'Saved · ' + prefix : 'As saved',prefix,true,true));
    for (let el of els) {
      el.removeAttribute('name')
      el.onchange = function () {
        let val = "";
        for (let el of els) {
          val += el.value;
        }
        inp.value = val;
      }
      el.oninput = el.onchange;
    }
    return inp;
  }

  if (el_data.type === 'signal')
    return require('./port-fields').signalSelect(root, el_data, values);

  const el_render = form_element_map[el_data.type]
  if (el_render) {
    const control = el_render(root, el_data, values, types);
    if (el_data.readback) {
      const readback = document.createElement('small');
      readback.textContent = values[el_data.readback] ?? '—';
      root.appendChild(readback);
    }
    return control;
  }

  el_data.subtype = el_data.subtype || el_data.type;
  let this_types = types[el_data.subtype] || spa_page.base_types[el_data.subtype];
  if (this_types) {
    root.classList.add('one_line');
    this_types = JSON.parse(JSON.stringify(this_types));
    for (let el of this_types) {
      const ruleGroup = ['diff', 'output_values'].includes(el_data.type);
      if (el.type == 'parent' || el.name == '@parent') {
        el.name = el_data.name;
        if (!ruleGroup || el.type === 'parent') el.type = 'input';
      } else {
        el.name = el_data.name + '_' + el.name;
      }
      if (ruleGroup && el_data._index !== undefined) el._index = el_data._index;
    }
    return render_cosum_el(root, this_types, el_data, values, types);
  }

  let r = document.createElement('div');
  r.innerHTML = JSON.stringify(el_data);
  root.appendChild(r);
}

function linkChannelsPost(form) {
  const source = form.linkConfig;
  const slots = source.channel_slot;
  const fields = ['channel', 'channel_channel_id', 'channel_direction', 'channel_value_type', 'channel_address'];
  if (source.channel_bridge_address) fields.push('channel_bridge_address', 'channel_command_address');
  const table = form.querySelector('#channel');
  if (!table || !Array.isArray(slots) || slots.length > 24 || new Set(slots).size !== slots.length ||
      slots.some(slot => !Number.isInteger(slot) || slot < 0 || slot >= 24) ||
      fields.some(name => !Array.isArray(source[name]) || source[name].length !== slots.length)) {
    linkAlert('Список каналов неполный. Обновите страницу.');
    return;
  }

  const changes = [];
  const rows = [];
  const removed = new Set(slots.keys());
  const key = i => [source.channel[i], source.channel_channel_id[i], source.channel_direction[i]].join('/');
  for (const row of table.tBodies[0].rows) {
    if (row.classList.contains('anim_hide')) continue;
    const values = {};
    for (const name of fields) {
      const input = row.querySelector('[name="' + name + '"]');
      if (!input) {
        linkAlert('Поля формы не совпадают с настройками Link. Обновите страницу.');
        return;
      }
      values[name] = input.value.trim();
    }
    if (!values.channel_address && /^[1-9]\d*$/.test(values.channel) &&
        /^[1-9]\d*$/.test(values.channel_channel_id) && ['0','1'].includes(values.channel_direction))
      values.channel_address = 'llink.' + values.channel + '.' + values.channel_channel_id +
        (values.channel_direction === '1' ? '.tx' : '.rx');
    const i = row.linkIndex;
    if (i == null) {
      if (!values.channel && !values.channel_channel_id && !values.channel_address &&
          !values.channel_bridge_address && !values.channel_command_address) continue;
      rows.push({channel_slot: 'new', channel_action: 'add', ...values});
    } else {
      removed.delete(i);
      if ([values.channel, values.channel_channel_id, values.channel_direction].join('/') !== key(i)) {
        linkAlert('Чтобы сменить узел, номер или направление канала ' + key(i) +
          ', удалите исходную строку и добавьте новую.');
        return;
      }
      const edit = fields.some(name => values[name] !== String(source[name][i]));
      if (edit) changes.push('Изменить ' + key(i));
      rows.push({channel_slot: slots[i], channel_action: edit ? 'edit' : 'keep', ...values});
    }
  }

  let mask = 0;
  for (const i of removed) {
    mask |= 1 << slots[i];
    changes.push('Удалить ' + key(i));
  }
  if (!rows.length && !mask) return;
  if (changes.length && !confirm((rows.length ? 'Сохранить изменения?' : 'Удалить все каналы?') +
      '\nУзел / канал / направление\n' + changes.join('\n'))) return;
  const header = {command: 7, link_revision: source.link_revision, row_count: rows.length,
    operation: rows.length ? 'replace' : 'clear', deleted_mask: mask};
  return [header, ...rows].map(arrayToQueryString).join('&');
}

function form_submit(e, outs = {}, saveDraft = true) {
  if (e.preventDefault) e.preventDefault()
  let updateForm = true
  let post = ''
  let url = this.action
  let form = this;
  if (form.classList.contains('loading')) return false;
  if (form.guardDrafts?.some(id => [...document.getElementById(id)?.querySelectorAll('input:not([type=hidden])') || []].some(field => field.value))) {
    linkAlert('Save or remove pending rows before continuing.');
    return false;
  }
  if (form.dataset.busRevision != null) outs.bus_revision = form.dataset.busRevision;
  if (form.linkConfig && !form.linkConfig.link_revision) {
    linkAlert('Плата не передала ревизию Link. Запись отменена.');
    return false;
  }
  if (form.linkConfig && form.querySelector('#channel')) {
    post = linkChannelsPost(form);
    if (!post) return false;
  } else {
    if (form.linkConfig && outs.save_settings) outs.link_revision = form.linkConfig.link_revision;
    post = serialize_form(form, outs);
    if (form.hadConditions && !outs.if_v1) post += '&clear_conditions=1';
    if (outs.save_sources && post === 'save_sources=1') {
      if (!form.querySelector('table#source') || !confirm('Удалить все источники котла?')) return false;
      post += '&clear_sources=1';
    }
  }

  const sent = !saveDraft || form.draftBaseline === undefined ? undefined : formSnapshot(form);
  form.classList.add("loading");
  getPost(url, post, function (json) {
    form.classList.remove("loading");
    json = JSON.parse(json)
    if (!json.err && sent !== undefined) form.draftBaseline = sent;
    if (json.slots != null && form.slotList)
      form.slotList.textContent = json.slots;
    if (form.isConnected && process.env.NODE_ENV === 'development' && json.openBus === '#my_485') location.hash = json.openBus;
    if (form.isConnected && process.env.NODE_ENV === 'development' && json.openRule && /^#rewriter-0-\d+:id=\d+$/.test(json.openRule))
      location.hash = json.openRule;
    if (form.linkConfig && json.err) return linkAlert(json.err);
    if (form.linkConfig && outs.save_settings && json.link_revision)
      form.linkConfig = {...form.linkConfig, link_revision: json.link_revision};
    if (!json.err && json.ports_revision != null && form.elements.namedItem('ports_revision')) {
      form.elements.namedItem('ports_revision').value = json.ports_revision;
      form.dispatchEvent(new Event('change'));
    }
    const mqttRevision = form.elements.namedItem('mqtt_revision');
    if (!json.err && mqttRevision && json.mqtt_revision != null) mqttRevision.value = json.mqtt_revision;
    const revision = form.elements.namedItem('rs_revision');
    if (!json.err && form.hadConditions !== undefined) form.hadConditions = !!outs.if_v1;
    if (!json.err && revision && json.rs_revision != null) revision.value = json.rs_revision;
    if (!json.err && json.bus_revision != null && form.dataset.busRevision != null)
      form.dataset.busRevision = json.bus_revision;
    if (typeof (json_alert) != "undefined") {
      json_alert.analis(json)
    } else {
      if (json.err) showAlert(json.err);
      if (json.msg) {
        if (form.linkConfig) linkAlert(json.msg);
        else showAlert(json.msg);
      }
      if (!json.err && form.isConnected && json.reload) {
        location.reload();
      }
      if (!json.err && form.isConnected && json.refresh) {
        spa_page.onhashchange();
      }
    }
  }, 'POST', code => {
    form.classList.remove("loading");
    if (form.linkConfig) return linkAlert(code === 409 ? 'Конфликт ревизий Link. Черновик сохранён на странице.' :
      'Запись Link не подтверждена. Проверьте настройки.');
    showAlert(code === 409 ? 'Конфликт настроек. Обновите страницу.' :
      'Сохранение не подтверждено. ' + (code ? 'HTTP ' + code : 'Нет связи'));
  }, 0)
  return false;
}


function multiinput(root, el_data, value, types) {
  let this_types = types[el_data.subtype] || spa_page.base_types[el_data.subtype];
  if (!this_types) {
    root.innerHTML = 'multiinput: no types for subtype ' + el_data.subtype;
    return;
  }
  this_types = JSON.parse(JSON.stringify(this_types));

  let table = document.createElement('table');
  table.className = 'multiinput';
  if (el_data.class_name) table.classList.add(el_data.class_name);
  table.id = el_data.name;
  if (!['source','if'].includes(table.id) &&
      this_types.some(col => col.type === 'signal' || col.type?.startsWith('addr_')))
    table.dataset.addressRows = el_data.subtype;
  root.appendChild(table);

  let highlighted_row = [];
  function clear_highlighted_row() {
    for (let cell of highlighted_row) cell.classList.remove('parameter-row-hover');
    highlighted_row = [];
  }
  function highlight_parameter_row(target) {
    let cell = target.closest('th,td');
    if (!cell || !table.contains(cell)) return;
    let row_index = Array.prototype.indexOf.call(cell.parentNode.children, cell);
    if (row_index < 0) return;
    clear_highlighted_row();
    for (let column of table.querySelectorAll('thead tr, tbody tr')) {
      if (column.children[row_index]) {
        column.children[row_index].classList.add('parameter-row-hover');
        highlighted_row.push(column.children[row_index]);
      }
    }
  }
  table.addEventListener('mouseover', function (e) {
    highlight_parameter_row(e.target);
  });
  table.addEventListener('focusin', function (e) {
    highlight_parameter_row(e.target);
  });
  table.addEventListener('mouseleave', clear_highlighted_row);
  table.addEventListener('focusout', function (e) {
    if (!table.contains(e.relatedTarget)) clear_highlighted_row();
  });

  let thead = document.createElement('thead');
  table.appendChild(thead);
  let tr = document.createElement('tr');
  thead.appendChild(tr);

  let tbody = document.createElement('tbody');
  table.appendChild(tbody);

  let th_counter = document.createElement('th');
  th_counter.innerHTML = '#';
  tr.appendChild(th_counter);
  let th_action = document.createElement('th');
  th_action.className = 'action';
  tr.appendChild(th_action);

  for (let col of this_types) {
    let th = document.createElement('th');
    th.innerHTML = col.title || '';
    tr.appendChild(th);

    if (col.type == 'parent' || col.name == '@parent') {
      col.name = el_data.name;
      if (col.type !== 'signal') col.type = 'input';
    } else {
      col.name = el_data.name + '_' + col.name;
      col.vals_sufix = el_data.name + '_';
    }
    if (col.type == 'hidden') th.className = 'hidden';
  }

  function remove_row(el) {
    if (el_data.minLine) {
      if (tbody.childNodes.length == el_data.minLine) {
        tbody.classList.add('has_min_line');
        return
      } else {
        tbody.classList.remove('has_min_line');
      }
    }
    if (el.querySelector('[data-port]')) {
      for (const input of el.querySelectorAll('[name]')) input.removeAttribute('name');
      el.dispatchEvent(new Event('change', { bubbles: true }));
    }
    el.classList.remove('anim_show')
    animateAndRemove(el, test_end_line);
    let last = tbody.getElementsByClassName('is_last')
    if (last.length > 0) {
      last[0].classList.remove('is_last');
    }
  }

  function test_end_line() {
    let max_index = tbody.childNodes.length - 1;
    if (max_index >= el_data.maxLine || !el_data.maxLine) return;
    if (test_input_line(tbody.childNodes[max_index])) {
      let new_line = add_row(-1)
      new_line.classList.add('anim_show');
      setTimeout(function () {
        new_line.classList.remove('anim_show');
      }, 1500)
    }
  }

  function add_row(i) {
    if (i >= el_data.maxLine) return
    let tr = document.createElement('tr');
    if (el_data.name === 'channel' && value.channel_slot?.[i] != null) tr.linkIndex = i;
    tbody.appendChild(tr);

    let td_counter = document.createElement('td');
    td_counter.className = 'counter';
    tr.appendChild(td_counter);

    let td_action = document.createElement('td');
    td_action.className = 'action';
    tr.appendChild(td_action);
    if (tr.rowIndex == el_data.maxLine) {
      td_action.classList.add('is_last');
    }

    let btn_del = document.createElement('span');
    btn_del.className = 'del';
    btn_del.innerHTML = 'del';
    td_action.appendChild(btn_del);
    btn_del.onclick = function (e) {
      if (e.preventDefault) e.preventDefault()
      if (e.eventPreventDefault) e.eventPreventDefault()
      remove_row(tr);
    }

    for (let col of this_types) {
      let td = document.createElement('td');
      col._index = i;
      let els = render_el(td, col, value, types);
      if (els) {
        if (!Array.isArray(els)) els = [els];
        for (let el of els) {
          if (col.code) el.setAttribute('code', col.code);
          el.onchange = function () {
            let line = this.closest('tr');
            let max_index = line.parentNode.childNodes.length;
            if (this.value.length > 0) {
              if (line.rowIndex == max_index && (max_index < el_data.maxLine || !el_data.maxLine)) {
                let new_line = add_row(-1)
                new_line.classList.add('anim_show');
                setTimeout(function () {
                  new_line.classList.remove('anim_show');
                }, 1500)
              }
            } else {
              if (line.linkIndex == null && max_index > 1 && line.rowIndex != max_index && !test_input_line(line)) {
                remove_row(line);
              }
            }
          }
          el.oninput = el.onchange;
        }
      }
      tr.appendChild(td);
    }
    let device_type = tr.querySelector('[name="' + el_data.name + '_device_type"]');
    if (device_type) {
      let update_supported_params = function () {
        for (let col_index = 0; col_index < this_types.length; col_index++) {
          let device_mask = this_types[col_index].device_mask;
          if (device_mask === undefined) continue;
          let td = tr.children[col_index + 2];
          td.classList.toggle('unsupported', (device_mask & (1 << parseInt(device_type.value))) == 0);
        }
      }
      device_type.addEventListener('change', update_supported_params);
      update_supported_params();
    }
    if (el_data.minLine) {
      if (tr.rowIndex == el_data.minLine) {
        tbody.classList.add('has_min_line');
      } else {
        tbody.classList.remove('has_min_line');
      }
    }
    return tr;
  }

  if (el_data.subtype === 'if_input') {
    const count = value.if_v1?.length || 0;
    table.closest('form').hadConditions = count > 0;
    for (let i = 0; i <= count && i < el_data.maxLine; i++) add_row(i);
    return;
  }
  let row_cnt = (value[el_data.name] || []).length + 1
  if (row_cnt < el_data.minLine) row_cnt = el_data.minLine;
  if (row_cnt > el_data.maxLine && el_data.maxLine) row_cnt = el_data.maxLine;

  for (let i = 0; i < row_cnt + 1; i++) {
    add_row(i)
  }
}

function render_cosum_el(root, el_tpl, el_data, value, types) {
  if (!el_tpl) return;
  let out = []
  for (let el of el_tpl) {
    out.push(render_el(root, el, value, types));
  }
  return out;
}

function test_input_line(line) {
  if ([...line.querySelectorAll('select[data-port]')].some(input => input.value)) return true;
  let els = line.querySelectorAll('[type=text],input[type=""],input:not([type]),[type=password]')
  for (let i = 0; i < els.length; i++) {
    if (typeof (els[i].value) != "undefined" && els[i].value.length > 0) {
      return true
    }
  }
  return false
}

function animateAndRemove(element, callback, className = "anim_hide") {
  if (element.classList.contains(className)) return;
  var remove_el = function () {
    this.remove()
    callback();
  }
  addClassWithCalback(element, className, remove_el)
}
