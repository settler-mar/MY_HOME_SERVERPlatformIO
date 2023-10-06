import { colFromNum } from '../../utils.js'
import ws from '../../ws.js';

export function color_check(root, color, callback, only_read = false, code = undefined) {
  let color_box = document.createElement('span')
  color_box.classList.add('color_box')
  color_box.style.background = colFromNum(color)
  if (code !== undefined) {
    color_box.setAttribute('update', code)
    ws.subscribe(code, function (val) {
      color_box.style.background = colFromNum(val)
    })
  }
  root.appendChild(color_box)

  if (!only_read) {
    let color_line = document.createElement('div')
    color_line.classList.add('colorLine')
    let w = (98 / 257).toFixed(3) + '%'

    for (let i = 0; i < 257; i++) {
      let color_line_item = document.createElement('div')
      if (i == 256) {
        color_line_item.style.flexGrow = 2
      } else {
        color_line_item.style.width = w
      }
      color_line_item.style.background = colFromNum(i)
      color_line_item.setAttribute('value', i)
      color_line_item.onclick = function () {
        if (code !== undefined) {
          ws.send(code, i)
        } else {
          color_box.style.background = colFromNum(i)
        }
        if (callback) callback(i)
      }
      color_line.appendChild(color_line_item)
    }

    root.appendChild(color_line)
  }


  return '123'
}