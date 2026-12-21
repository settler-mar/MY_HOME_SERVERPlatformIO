import ws from '../../ws.js';

export function didgi_ctrl(parent, el) {
  let label = document.createElement('label');
  label.className = 'radio';
  parent.appendChild(label);
  let input = document.createElement('input');
  // input.name = 'undefined';
  input.type = 'checkbox';
  // input.value = el.value;
  input.disabled = el.type.startsWith('in.');
  function update(val) {
    input.indeterminate = val == null || val === '' || val === '—';
    input.checked = !input.indeterminate && val != '0';
  }
  update(el.val);
  ws.subscribe(el.code, update);
  if (el.type.indexOf('out') == 0) {
    input.onchange = function () {
      ws.send(el.code, input.checked ? '1' : '0');
    }
  }
  label.appendChild(input);
  let span = document.createElement('span');
  span.setAttribute('on', el.on || 'ON');
  span.setAttribute('off', el.off || 'OFF');
  label.appendChild(span);
}
