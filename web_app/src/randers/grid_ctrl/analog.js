import ws from '../../ws.js';
import {prittyFloat} from '../../utils.js'

export function analog_ctrl(parent, el) {
  let span = document.createElement('span')
  span.setAttribute('update', el.code)

  span.innerHTML = prittyFloat(el.val)
  ws.subscribe(el.code, function (val) {
    span.innerHTML = prittyFloat(val)
  })
  parent.appendChild(span)

  if (el.min !== undefined && el.max !== undefined) {
    let v = (parseFloat(el.val) - parseFloat(el.min)) / (parseFloat(el.max) - parseFloat(el.min)) * 100
    if (v < 0) v = 0
    if (v > 100) v = 100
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
    bar.style.width = v.toFixed(2) + '%'

    ws.subscribe(el.code, function (val) {
      let v = (parseFloat(val) - parseFloat(el.min)) / (parseFloat(el.max) - parseFloat(el.min)) * 100
      if (v < 0) v = 0
      if (v > 100) v = 100
      bar.style.width = v.toFixed(2) + '%'
    })
    progressbar.appendChild(bar)

    parent.appendChild(progressbar)
  }

  return
}
