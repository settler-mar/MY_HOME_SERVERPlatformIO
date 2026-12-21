import {arrayToQueryString, serialize_form, addClassWithCalback} from '../utils.js'
import {getPost} from '../ajax.js'
import spa_page from '../spa.js';
import {color_check} from './custom_elements/color_check.js';

const form_element_map = {
  "text": (root, el, values) => {
    let val = values[el.name];
    if (el._index !== undefined) val = val[el._index] || '';
    root.innerHTML = val;
  },
  "hidden": (root, el, values) => {
    let input = document.createElement('input');
    input.type = "hidden";
    input.name = el.name;
    let val = values[el.name];
    if (el._index !== undefined) val = val[el._index] || '';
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
          textarea.onblur = function () {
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
    if (el._index !== undefined) val = val[el._index] || '';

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
      if (el.update_name) input.setAttribute('update', el.update_name + '.' + index);
      label.appendChild(input);
      let span = document.createElement('span');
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
    if (el._index !== undefined && val) val = val[el._index] || '';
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
    if (el._index !== undefined) val = val[el._index] || '';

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
    input.value = el.title || el.value || 'Save';
    if (el.class) input.classList.add(el.class);
    root.appendChild(input);
    if (el.vars) {
      input.onclick = function (e) {
        console.log('submit', root)
        form_submit.bind(root.closest('form'))(e, JSON.parse(JSON.stringify(el.vars)))
      }
    }
    return input;
  },
  "button": (root, el, values) => {
    let input = document.createElement('input');
    input.type = "submit";
    input.value = el.title || el.value || 'Save';
    if (el.class) input.classList.add(el.class);
    root.appendChild(input);
    if (el.vars) {
      input.onclick = function (e) {
        form_submit.bind(root.closest('form'))(e, JSON.parse(JSON.stringify(el.vars)))
      }
    }
    return input;
  },
  "color": (root, el, values) => {
    let input = document.createElement('input');
    input.type = 'hidden';
    input.name = el.name;
    let val = values[el.name] || '';
    if (el._index !== undefined) val = val[el._index] || '';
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

export function render_form(pageName, data, values, url) {
  let form = document.createElement('form');
  form.method = "post";
  form.action = url;
  form.onsubmit = (e) => {
    e.preventDefault()
    form_submit.bind(form)(e, {})
  }

  let types = data.types || {};

  if (data['data']) {
    for (let el of data['data']) {
      let label = document.createElement('label');
      label.className = 'label';
      if (((typeof (el.submit) === "undefined") ||
          (el.submit && (typeof (el.title) === "undefined" || (el.title === '')))) &&
        (el.title !== false)) {
        label.setAttribute('text', el.title);
      } else {
        label.classList.add('no_title');
      }
      form.appendChild(label);

      render_el(label, el, values, types);
    }
  }

  if (data.submit !== false) {
    let submit = document.createElement('input');
    submit.type = "submit";
    submit.value = "Save";
    form.appendChild(submit);
  }

  return form;
}

export function render_command_form(root, el, values) {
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

  if (el_data.type.indexOf('addr_') === 0 && spa_page.base_types[el_data.type]) {
    let wrap = document.createElement('div');
    wrap.className = 'group-addr';
    root.appendChild(wrap);

    let el_tpl = JSON.parse(JSON.stringify(spa_page.base_types[el_data.type]));
    let vals = {};
    let val = values[el_data.name] || '';
    if (el_data._index !== undefined) val = val[el_data._index] || '';

    let inp = document.createElement('input');
    inp.type = 'hidden';
    inp.name = el_data.name;
    inp.value = val;
    wrap.appendChild(inp);

    vals[el_data.name + '_mode'] = val[0];
    vals[el_data.name + '_addr'] = val.substr(1);
    el_tpl[0].name = el_data.name + '_mode';
    el_tpl[1].name = el_data.name + '_addr';
    el_tpl[1].type = 'input';
    let els = render_cosum_el(wrap, el_tpl, el_data, vals, types);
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
      if (el.type == 'parent' || el.name == '@parent') {
        el.name = el_data.name;
        el.type = 'input';
      } else {
        el.name = el_data.name + '_' + el.name;
      }
    }
    return render_cosum_el(root, this_types, el_data, values, types);
  }

  let r = document.createElement('div');
  r.innerHTML = JSON.stringify(el_data);
  root.appendChild(r);
}

function form_submit(e, outs = {}) {
  if (e.preventDefault) e.preventDefault()
  let updateForm = true
  let post = ''
  let url = this.action
  let form = this;
  post = serialize_form(form, outs);

  form.classList.add("loading");
  console.log('form_submit', url, post)
  getPost(url, post, function (json) {
    form.classList.remove("loading");
    json = JSON.parse(json)
    if (typeof (json_alert) != "undefined") {
      json_alert.analis(json)
    } else {
      if (json.msg) {
        showAlert(json.msg);
      }
      if (json.reload) {
        location.reload();
      }
      if (json.refresh) {
        spa_page.onhashchange();
      }
    }
    // if (updateForm) generateForm(pageName, data, json, source)
  })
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
      col.type = 'input';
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
      console.log('btn_del', e, this, tr)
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
              if (max_index > 1 && line.rowIndex != max_index && !test_input_line(line)) {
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
  console.log('test_input_line', line);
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
