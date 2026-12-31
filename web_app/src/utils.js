// arrayToQueryString, serialize_form
export function serialize_form(form, outs, include) {
  let out = outs || {}


  // Обрабатываем каждую строку отдельно, даже если рядом есть multiinput.
  const els = Array.from(form.children).flatMap(el =>
    el.classList.contains('form-section') ? Array.from(el.children).slice(1) : [el]);
  for (let i = 0; i < els.length; i++) {
    let el = els[i];
    if (el.tagName == "BUTTON" || el.type == 'submit' || el.type == 'button') continue;

    if (el.name && el.name.length > 0) {
      if (include && !include(el)) continue;
      if (el.type == "checkbox" || el.type == "radio") {
        if (el.checked) {
          if (typeof (out[el.name]) == "undefined") {
            out[el.name] = el.value;
          } else {
            if (typeof (out[el.name]) == "object") {
              out[el.name].push(el.value);
            } else {
              out[el.name] = [out[el.name], el.value]
            }
          }
        }
      } else {
        out[el.name] = el.value;
      }
      continue;
    }

    const table = el.querySelector('table[data-address-rows]');
    if (table) {
      const rows = [...table.tBodies[0].rows].filter(row => !row.classList.contains('anim_hide'));
      const channels = table.dataset.addressRows === 'interrupts_vals';
      // У канала ReSender метод и значение по умолчанию равны нулю.
      const active = channels ? row => [...row.querySelectorAll('[name=values],[name=values_out]')]
        .some(control => control.value) : is_not_empyt_form_line;
      // Один пустой канал очищает старый список. Пропуск массива сохраняет его.
      const buttonInputs = table.id === 'input' && table.dataset.addressRows === 'input';
      const clear = channels || table.id === 'monitor' || table.id === 'btn' || buttonInputs;
      const end = Math.max(clear ? 1 : 0, rows.findLastIndex(active) + 1);
      if (table.id === 'btn' && !rows.length) out.btn = [''];
      if (buttonInputs && !rows.length) {
        out.input = [''];
        out.input_off_st = [''];
      }
      if (table.id === 'vars' && table.dataset.addressRows === 'vars' && !end) out.clear_vars = '1';
      if (table.id === 'pid_temp_in_mqtt' && !end) out.clear_pid_inputs = '1';
      if (table.id === 'mode' && table.dataset.addressRows === 'progress_mode' && !end) out.clear_progress_modes = '1';
      for (const row of rows.slice(0,end)) serialize_input_wrap(row,out,true,include);
      continue;
    }
    let multi_element = el.querySelectorAll('.multiinput_wrap, table#source > tbody > tr, table#if > tbody > tr')
    if (multi_element.length > 0) {
      for (var j = 0; j < multi_element.length; j++) {
        let line_el = multi_element[j]
        if (is_not_empyt_form_line(line_el)) out = serialize_input_wrap(line_el, out, true, include)
      }
    } else {
      out = serialize_input_wrap(el, out, false, include)
    }
  }

  return arrayToQueryString(out);
}

// JSON button palette. Missing or invalid colors use the common default.
export function buttonColor(button, color) {
  if (['green', 'blue', 'red', 'gray', 'orange'].includes(color))
    button.dataset.buttonColor = color;
}

// Compare only editable values that belong to this form, not revisions or live data.
export function formSnapshot(form) {
  return serialize_form(form, {}, el => el.form === form && el.name &&
    !el.disabled && !el.readOnly && !el.closest('[update]') && !el.hasAttribute('data-draft-ignore') &&
    !['button', 'submit', 'reset'].includes(el.type));
}

export function hasDraft(root) {
  return [...root.querySelectorAll('form')].some(form =>
    form.draftBaseline !== undefined && form.draftBaseline !== formSnapshot(form));
}

function serialize_input_wrap(form, out, is_array = false, include) {
  if (is_array) {
    let els = form.querySelectorAll('[type=radio]:not(:checked),[type=checkbox]:not(:checked)')
    for (let i = 0; i < els.length; i++) {
      if (!els[i].closest('.anim_hide') && (!include || include(els[i])) && els[i].name && typeof (els[i].value) != "undefined") {
        if (typeof (out[els[i].name]) == "undefined") {
          out[els[i].name] = []
        }
        out[els[i].name].push('')
      }
    }
  }
  let els = form.querySelectorAll('select,[type=text],[type=number],[type=hidden],input[type=""],input:not([type]),[type=password],[type=radio]:checked,[type=checkbox]:checked')
  for (let i = 0; i < els.length; i++) {
    if (!els[i].closest('.anim_hide') && (!include || include(els[i])) && els[i].name && typeof (els[i].value) != "undefined") {
      if (is_array) {
        if (typeof (out[els[i].name]) == "undefined") {
          out[els[i].name] = []
        }
        out[els[i].name].push(els[i].value)
      } else {
        if (typeof (out[els[i].name]) != "undefined") {
          if (typeof (out[els[i].name]) != "object") {
            out[els[i].name] = [out[els[i].name]]
          }
          out[els[i].name].push(els[i].value);
        } else {
          out[els[i].name] = els[i].value
        }
      }
    }
  }
  return out
}

export function test_rule() {
  var t_val = {}
  var t_val = {}
  for (var j in rule_list) {
    sel = true;
    for (var i in rule_list[j]) {
      if (t_val[i] == undefined) {
        t_val[i] = document.querySelectorAll('[name=' + i + ']:checked')
        t_val[i] = t_val[i].length > 0 ? t_val[i][0].value : "";
      }
      sel = sel && (t_val[i] == rule_list[j][i]);
    }
    el = document.querySelectorAll('[name=' + j + ']')[0].parentNode;
    if (!el.hasClass('label')) el = el.parentNode
    if (sel) {
      el.classList.remove("hiden");
    } else {
      el.classList.add("hiden");
    }
  }
}

export function addClassWithCalback(element, className, callback) {
  var ev_name = ["animationend", "animationend", "webkitAnimationEnd", "oanimationend", "MSAnimationEnd"];
  element.classList.remove(className);
  for (var i = 0; i < ev_name.length; i++) {
    element.addEventListener(ev_name[i], callback, false);
  }
  element.classList.add(className);
}

export function is_not_empyt_form_line(line) {
  if (line.classList.contains('anim_hide')) return false;
  if ([...line.querySelectorAll('select[data-port]')].some(input => input.value)) return true;
  let els = line.querySelectorAll('[type=text],input[type=""],input:not([type]),[type=password],[type=checkbox]:checked')
  for (let i = 0; i < els.length; i++) {
    if (typeof (els[i].value) != "undefined" && els[i].value.length > 0) {
      return true
    }
  }
  return false
}


export function arrayToQueryString(array_in) {
  var out = new Array();
  for (var key in array_in) {
    if (key.length < 2) continue;
    if (typeof (array_in[key]) == "object") {
      for (var k in array_in[key]) {
        out.push(key + '[]=' + encodeURIComponent(array_in[key][k]));
      }
    } else {
      out.push(key + '=' + encodeURIComponent(array_in[key]));
    }
  }
  return out.join('&');
}

export function colFromNum(pos) {
  function toHex(a) {
    return (a < 16 ? '0' : '') + a.toString(16)
  }
  var r = 0;
  var g = 0;
  var b = 0;
  if (pos == 256) {
    r = 255;
    g = 255;
    b = 255;
  } else {
    pos = pos % 255;
    pos = pos * 6;
    if (pos <= 255) {
      b = pos;
      r = 255;
    } else if (pos < 510) {
      pos = 510 - pos;
      r = pos;
      b = 255;
    } else if (pos < 765) {
      pos = pos - 510;
      g = pos;
      b = 255;
    } else if (pos < 1020) {
      pos = 1020 - pos
      b = pos
      g = 255
    } else if (pos < 1275) {
      pos = pos - 1020
      r = pos
      g = 255
    } else {
      pos = 1530 - pos
      g = pos
      r = 255
    }
  }

  return ('#' + toHex(r) + toHex(g) + toHex(b)).toUpperCase()
}

export function prittyFloat(val) {
  if (val == null || val === undefined) return '';
  if (typeof (val) == "string") {
    val = parseFloat(val)
  }

  let v = parseFloat(val) || 0
  if (v > 2000) v = v.toFixed(0)
  else if (v > 200) v = v.toFixed(1)
  else if (v > 20) v = v.toFixed(2)
  else if (v > 2) v = v.toFixed(3)
  else if (v > 0.2) v = v.toFixed(4)
  else if (v > 0.02) v = v.toFixed(5)
  else v = v.toFixed(6)

  if (v.indexOf('.') > 0) {
    while (v[v.length - 1] == '0') {
      v = v.substr(0, v.length - 1)
    }
    if (v[v.length - 1] == '.') {
      v = v.substr(0, v.length - 1)
    }
  }
  return v
}
