import { getPost } from '../ajax.js'
import { arrayToQueryString } from '../utils.js'

export function render_table(pageName, data, values, url, level = 0) {
  let wrapper = document.createElement('table');
  wrapper.id = data.name;
  wrapper.title = data.title;
  let thead = document.createElement('thead');
  wrapper.appendChild(thead);
  let tr = document.createElement('tr');
  thead.appendChild(tr);

  for (let el of data['data']) {
    let th = document.createElement('th');
    th.innerHTML = el.title || '';
    if (el.type == 'btn_action' && data.url) {
      let btn = document.createElement('button');
      btn.className = 'refresh';
      btn.innerHTML = el.thead || 'reload';
      btn.onclick = function () {
        load_data(tbody, data, url);
      }
      th.appendChild(btn);
    }
    tr.appendChild(th);
  }

  let tbody = document.createElement('tbody');
  wrapper.appendChild(tbody);

  if (!data.url) {
    render_tbody(tbody, values, data, url);
  } else {
    load_data(tbody, data, url);
  }

  return wrapper
}

function load_data(tbody, data, url) {
  tbody.classList.add('loading');
  getPost(data.url, '', (values) => {
    render_tbody(tbody, JSON.parse(values), data, url);
  }, 'GET')
}

function render_tbody(tbody, values, data, url) {
  tbody.classList.remove('loading');
  tbody.innerHTML = '';

  if (!Array.isArray(values)) {
    values = values[data.name];
  }
  if (!values) {
    return;
  }

  for (let row of values) {
    let tr = document.createElement('tr');

    for (let el of data['data']) {
      let td = document.createElement('td');
      switch (el.type) {
        case 'input':
          let input = document.createElement('input');
          input.name = el.name;
          input.value = row[el.name] || '';
          if (el.placeholder) input.placeholder = el.placeholder;
          td.appendChild(input);
          break;
        case 'button':
          let command = document.createElement('button');
          command.type = 'button';
          command.innerHTML = el.value || el.title || 'Send';
          td.appendChild(command);
          command.onclick = function () {
            let params = Object.assign({}, row, el.vars || {});
            for (let field of tr.querySelectorAll('input[name],select[name]')) {
              params[field.name] = field.value;
            }
            tbody.classList.add('loading');
            getPost(el.url || data.url || url, arrayToQueryString(params), function (json) {
              let response = JSON.parse(json);
              if (typeof (json_alert) != "undefined") {
                json_alert.analis(response);
              } else if (response.msg) {
                showAlert(response.msg);
              }
              render_tbody(tbody, response, data, url);
            })
          }
          break;
        case 'href':
          let a = document.createElement('a');
          a.href = row[el.name] || '#';
          a.innerHTML = row[el.description || el.name] || el.title || row[el.name] || '';
          td.appendChild(a);
          break;
        case 'btn_action':
          let btn = document.createElement('button');
          btn.className = 'add';
          btn.innerHTML = el.name || 'add';
          td.appendChild(btn);
          btn.onclick = function () {
            let target = document.getElementById(el.target || data.name);
            let lines = target.getElementsByTagName('tr')
            let line = lines[lines.length - 1];
            for (let items of line.querySelectorAll('[name]')) {
              items.value = row[items.getAttribute('code')] || row[items.name] || ''
              items.onchange();
            }
          }
          break;
        case 'status': {
          const status = el.variant[row[el.name]] || el.variant.unknown;
          const icon = document.createElement('span');
          icon.textContent = status[0];
          icon.setAttribute('aria-hidden', 'true');
          td.appendChild(icon);
          const remaining = row[el.remaining];
          td.append(' ' + status[1] + (Number.isFinite(remaining) && remaining > 0 ? ' · ' + remaining + ' с' : ''));
          break;
        }
        case 'counter':
          td.className = 'counter';
          break;
        default:
          td.innerHTML = row[el.name] || '';
      }
      tr.appendChild(td);
    }
    tbody.appendChild(tr);
  }
}
