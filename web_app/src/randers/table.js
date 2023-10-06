import { getPost } from '../ajax.js'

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
        load_data(tbody, data);
      }
      th.appendChild(btn);
    }
    tr.appendChild(th);
  }

  let tbody = document.createElement('tbody');
  wrapper.appendChild(tbody);

  if (!data.url) {
    render_tbody(tbody, values, data);
  } else {
    load_data(tbody, data);
  }

  return wrapper
}

function load_data(tbody, data) {
  tbody.classList.add('loading');
  getPost(data.url, '', (values) => {
    render_tbody(tbody, JSON.parse(values), data);
  }, 'GET')
}

function render_tbody(tbody, values, data) {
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