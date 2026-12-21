import ws from '../../ws.js';
import {prittyFloat} from '../../utils.js'

export function analog_ctrl(parent, el) {
  let span = document.createElement('span')
  span.setAttribute('update', el.code)

  function update(val) {
    span.textContent = Number.isFinite(parseFloat(val)) ? prittyFloat(val) : '—';
  }
  update(el.val);
  ws.subscribe(el.code, update);
  parent.appendChild(span)

  if (el.min !== undefined && el.max !== undefined) {
    let progressbar = document.createElement('span')
    progressbar.className = 'progressbar'
    progressbar.setAttribute('min', el.min)
    progressbar.setAttribute('max', el.max)
    progressbar.setAttribute('update', el.code)

    let ctrl = document.createElement('span')
    ctrl.className = 'ctrl'
    progressbar.appendChild(ctrl)

    const el_count = 40
    if (el.type.indexOf('out') == 0) {
      for (let i = 0; i < el_count; i++) {
        let ctrl_el = document.createElement('span')
        ctrl_el.onclick = function () {
          let v = el.min + (el.max - el.min) * i / el_count
          ws.send(el.code, v)
        }
        ctrl.appendChild(ctrl_el)
      }
    }
    let bar = document.createElement('span')
    function updateBar(val) {
      const v = (parseFloat(val) - el.min) / (el.max - el.min) * 100;
      bar.hidden = !Number.isFinite(v);
      if (!bar.hidden) bar.style.width = Math.max(0, Math.min(100, v)).toFixed(2) + '%';
    }
    updateBar(el.val);
    ws.subscribe(el.code, updateBar);
    progressbar.appendChild(bar)

    parent.appendChild(progressbar)
  }

  return
}
