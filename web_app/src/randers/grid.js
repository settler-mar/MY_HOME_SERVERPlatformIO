import {analog_ctrl} from './grid_ctrl/analog.js'
import {didgi_ctrl} from './grid_ctrl/didgi.js'
import {color_ctl} from './grid_ctrl/color.js';
import {files_ctl} from './grid_ctrl/files.js';
import ws from '../ws.js';
import {getPost} from '../ajax.js';

let tpls_collection = {}

const grid_el = {
  "in.text"(parent, el) {
    parent.innerText = el.val ?? '—';
    if (el.code) {
      parent.setAttribute('update', el.code)
      ws.subscribe(el.code, function (val) {
        parent.innerText = val;
      })
    }
  },
  "out.text"(parent, el) {
    let input = document.createElement('input');
    input.type = 'text';
    input.value = el.val;

    if (el.code) {
      parent.setAttribute('update', el.code)
      ws.subscribe(el.code, function (val) {
        input.value = val;
      })
    }
    input.onchange = function () {
      ws.send(el.code, input.value);
    }
    parent.appendChild(input);
  },
  "out.number"(parent, el) {
    const input = document.createElement('input');
    input.type = 'number';
    input.min = el.min;
    input.max = el.max;
    input.step = 'any';
    input.value = el.val ?? '';
    input.setAttribute('aria-label', el.title || el.code);
    input.onchange = () => {
      if (input.reportValidity() && (input.value !== "" || el.optional))
        ws.send(el.code, input.value || "-");
    };
    parent.appendChild(input);
    ws.subscribe(el.code, val => {
      if (document.activeElement !== input) input.value = val;
    });
    if (el.readback_code) {
      const status = document.createElement('small');
      status.textContent = el.readback ?? '—';
      parent.appendChild(status);
      ws.subscribe(el.readback_code, val => { status.textContent = val; });
    }
  },
  "out.int"(parent, el) {
    let input = document.createElement('input');
    input.type = 'number';
    input.value = el.val;
    if (el.min !== undefined) input.setAttribute('min', el.min);
    if (el.max !== undefined) input.setAttribute('max', el.max);
    if (el.step !== undefined) input.setAttribute('step', el.step);
    if (el.code) {
      parent.setAttribute('update', el.code)
      ws.subscribe(el.code, function (val) {
        input.value = val;
      })
    }
    input.onchange = function () {
      ws.send(el.code, input.value);
    }
    parent.appendChild(input);
  },
  "in.int"(parent, el) {
    parent.innerText = el.val ?? '—';
    if (el.code) {
      parent.setAttribute('update', el.code)
      ws.subscribe(el.code, function (val) {
        parent.innerText = val;
      })
    }
  },
  // Keep compatibility with both the historical typo (*.didgi) and the
  // canonical digital type emitted by newer firmware.
  "in.digital"(parent, el) {
    grid_el["in.didgi"](parent, el);
  },
  "out.digital"(parent, el) {
    grid_el["out.didgi"](parent, el);
  },
  "out.list"(parent, el) {
    let select = document.createElement('select');
    for (let i in el.list) {
      let option = document.createElement('option');
      option.value = i;
      option.innerText = el.list[i];
      if (i == el.val) option.selected = true;
      select.appendChild(option);
    }
    if (el.code) {
      // parent.setAttribute('update', el.code)
      ws.subscribe(el.code, function (val) {
        select.value = val;
      })
    }
    select.onchange = function () {
      ws.send(el.code, select.value);
    }
    parent.appendChild(select);
  },
  'in.list'(parent, el) {
    parent.innerText = el.list[el.val];
    if (el.code) {
      parent.setAttribute('update', el.code)
      ws.subscribe(el.code, function (val) {
        parent.innerText = el.list[val];
      })
    }
  },
  "in.analog": analog_ctrl,
  "out.analog": analog_ctrl,
  'in.didgi': didgi_ctrl,
  'out.didgi': didgi_ctrl,
  'in.color': color_ctl,
  'out.color': color_ctl,
  'file_list': files_ctl,
}

export function render_grid(pageName, data, values, url) {
  // Older firmware versions may return module groups as nested arrays. The
  // dashboard renders one flat list of groups regardless of firmware mix.
  values = values.flat ? values.flat(Infinity) : values.reduce((out, item) =>
    out.concat(Array.isArray(item) ? item : [item]), []);
  let wrapper = document.createElement('div');
  wrapper.className = 'grid_wrap';

  let head = document.getElementById(pageName).getElementsByTagName('h2')[0];
  head.querySelectorAll('.head_btn, #i2c_list, #info_list').forEach(function (el) {
    el.remove();
  });
  let head_btn = document.createElement('span');
  head_btn.className = 'head_btn';
  head_btn.innerHTML = 'i2c';


  let i2c_list = document.createElement('div');
  i2c_list.id = 'i2c_list';

  head_btn.addEventListener('click', function () {
    if (head_btn.classList.contains('loading')) {
      return;
    }
    i2c_list.innerHTML = '';
    head_btn.classList.add('loading');

    let btn_close = document.createElement('span');
    btn_close.className = 'close';
    btn_close.addEventListener('click', function () {
      i2c_list.innerHTML = '';
      i2c_list.classList.remove('show');
    })
    i2c_list.appendChild(btn_close);

    getPost('/i2c', '', function (json) {
      head_btn.classList.remove('loading');
      json = JSON.parse(json)
      let tbl_head = document.createElement('thead');
      let tr = document.createElement('tr');
      tbl_head.appendChild(tr);
      let th = document.createElement('th');
      th.innerText = 'addr';
      tr.appendChild(th);
      th = document.createElement('th');
      th.innerText = 'status';
      tr.appendChild(th);
      th = document.createElement('th');
      th.innerText = 'dev_id';
      tr.appendChild(th);
      th = document.createElement('th');
      th.innerText = 'dev_name';
      tr.appendChild(th);

      let out = document.createElement('table');
      out.appendChild(tbl_head);
      for (let el of json) {
        let tr = document.createElement('tr');
        out.appendChild(tr);
        let td = document.createElement('td');
        td.innerText = el.addr;
        tr.appendChild(td);
        td = document.createElement('td');
        td.innerText = el.status;
        tr.appendChild(td);
        td = document.createElement('td');
        td.innerText = el.dev_id;
        tr.appendChild(td);
        td = document.createElement('td');
        td.innerText = el.dev_name;
        tr.appendChild(td);
      }

      i2c_list.appendChild(out);
      i2c_list.classList.add('show');
    }, 'GET')

  })
  head.appendChild(head_btn);
  head.appendChild(i2c_list);


  let info_btn = document.createElement('span');
  info_btn.className = 'head_btn';
  info_btn.innerHTML = 'info';

  let info_list = document.createElement('div');
  info_list.id = 'info_list';

  info_btn.addEventListener('click', function () {
    if (info_btn.classList.contains('loading')) {
      return;
    }
    info_list.innerHTML = '';
    info_btn.classList.add('loading');

    let btn_close = document.createElement('span');
    btn_close.className = 'close';
    btn_close.addEventListener('click', function () {
      info_list.innerHTML = '';
      info_list.classList.remove('show');
    })
    info_list.appendChild(btn_close);

    getPost('/info', '', function (json) {
      info_btn.classList.remove('loading');
      json = JSON.parse(json)

      let tbl_head = document.createElement('thead');
      let tr = document.createElement('tr');
      tbl_head.appendChild(tr);
      let th = document.createElement('th');
      th.innerText = 'key';
      tr.appendChild(th);
      th = document.createElement('th');
      th.innerText = 'value';
      tr.appendChild(th);

      let out = document.createElement('table');
      out.appendChild(tbl_head);
      function addRow(key, value) {
        let tr = document.createElement('tr');
        out.appendChild(tr);
        let td = document.createElement('td');
        td.innerText = key;
        tr.appendChild(td);
        td = document.createElement('td');
        td.innerText = value;
        tr.appendChild(td);
      }
      function addWifiRows(status) {
        const channel = Number(status.wifi_channel || json.wifi_channel);
        const mode = status.wifi_phy_mode || json.wifi_phy_mode;
        const source = status.wifi_phy_mode ? status.wifi_phy_source : json.wifi_phy_source;
        if (Number.isInteger(channel) && channel > 0 && channel <= 196) {
          addRow('Канал Wi-Fi', channel);
        }
        if (/^802\.11(?:a|b|g|n|ac|ax)$/.test(mode)) {
          const label = source === 'configured' ? 'Настроенный режим PHY Wi-Fi' :
            source === 'negotiated' ? 'Согласованный режим PHY Wi-Fi' : 'Режим PHY Wi-Fi';
          addRow(label, mode);
        }
      }

      for (const key of Object.keys(json)) {
        if (key !== 'wifi_channel' && key !== 'wifi_phy_mode' && key !== 'wifi_phy_source') {
          addRow(key, json[key]);
        }
      }
      info_list.appendChild(out);
    info_list.classList.add('show');
      if (json.wifi_phy_mode && json.wifi_channel) {
        addWifiRows({});
      } else if (json.ssid) {
        getPost('/status', '', function (text) {
          let status;
          try {
            status = JSON.parse(text);
          } catch {
            status = {};
          }
          addWifiRows(status || {});
        }, 'POST', () => addWifiRows({}), 0);
      } else {
        addWifiRows({});
      }
    }, 'GET')

  })
  head.appendChild(info_btn);
  head.appendChild(info_list);


  for (let el of values) {
    if (!el) continue;
    let blk = document.createElement('div');
    blk.className = 'grid_item';

    let item_title = document.createElement(el.href ? 'a' : 'div');
    blk.appendChild(item_title);
    item_title.className = 'item_title';
    item_title.innerHTML = el.title;
    if (el.href) {
      item_title.href = el.href;
    }

    if (el.tpl) {
      blk.classList.add('grid_item-line', 'grid_item--tpl');
      wrapper.appendChild(blk);
      const params = {blk, el, grid_el, ws}
      if (tpls_collection[el.tpl]) {
        if (typeof (tpls_collection[el.tpl]) == 'function') {
          tpls_collection[el.tpl](params);
        } else {
          tpls_collection[el.tpl].push(params);
        }
        continue
      }
      tpls_collection[el.tpl] = [params]
      getPost('/tpls/' + el.tpl + '.js', '', function (tpl) {
        tpl = new Function('item', tpl)
        for (let item of tpls_collection[el.tpl]) {
          if (!item.blk.isConnected) continue;
          const star = item.blk.querySelector('.dash-star');
          tpl(item)
          if (star) item.blk.prepend(star);
        }
        tpls_collection[el.tpl] = tpl
      }, 'GET')
      continue
    }

    let item_control = document.createElement('div');
    item_control.className = 'item_control';
    blk.appendChild(item_control);

    if (Array.isArray(el.data)) {
      let wrap = document.createElement('div');
      wrap.className = 'type_group';
      item_control.appendChild(wrap);
      blk.classList.add('grid_item-line');
      for (let sub_el of el.data) {
        let type_ctrl = document.createElement('div');
        type_ctrl.className = 'grid_item';
        wrap.appendChild(type_ctrl);
        let item_control = document.createElement('div');
        item_control.className = 'item_control';
        type_ctrl.appendChild(item_control);

        let sub_type_ctrl = document.createElement('span');
        sub_type_ctrl.className = 'type_ctrl';
        item_control.appendChild(sub_type_ctrl);

        if (grid_el[sub_el.type]) {
          grid_el[sub_el.type](sub_type_ctrl, sub_el);
        } else {
          sub_type_ctrl.innerText = 'not found type: ' + sub_el.type;
        }

        let local_icon = document.createElement('div');
        local_icon.className = 'local_icon';
        type_ctrl.appendChild(local_icon);
        if (sub_el.code)
          local_icon.innerHTML = sub_el.code;
      }
    } else {
      let type_ctrl = document.createElement('span');
      type_ctrl.className = 'type_ctrl';
      item_control.appendChild(type_ctrl);
      if (grid_el[el.type]) {
        grid_el[el.type](type_ctrl, el);
      }
    }


    let local_icon = document.createElement('div');
    local_icon.className = 'local_icon';
    blk.appendChild(local_icon);
    if (el.code)
      local_icon.innerHTML = el.code;

    wrapper.appendChild(blk);
  }
  return wrapper;
}
