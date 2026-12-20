import ws from '../../ws.js';

export function didgi_ctrl(parent, el) {
  let label = document.createElement('label');
  label.className = 'radio';
  parent.appendChild(label);
  let input = document.createElement('input');
  // input.name = 'undefined';
  input.type = 'checkbox';
  // input.value = el.value;
  input.checked = el.val != null && el.val != '0';
  input.indeterminate = el.val == null;
  input.disabled = el.type == 'in.didgi' ? true : false;
  ws.subscribe(el.code, function (val) {
    input.checked = val != '—' && val != '0';
    input.indeterminate = val === '—';
  });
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
