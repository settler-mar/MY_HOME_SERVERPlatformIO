const { blk, el, grid_el, ws } = item

let title = blk.getElementsByClassName('item_title')[0]
blk.innerHTML = ''
blk.appendChild(title)

let rows = {}
let cols = []
for (let item of el['data']) {
  let row_index = item['row']
  if (!rows[row_index]) {
    rows[row_index] = {
      'name': item['title'],
      'items': {}
    }
  }
  if (cols.indexOf(item['column']) === -1) {
    cols.push(item['column'])
  }
  if (rows[row_index]['items'][item['column']] == undefined) {
    rows[row_index]['items'][item['column']] = item
  }
}
let rows_keys = Object.keys(rows).sort((a, b) => a - b)
let cols_keys = cols.sort((a, b) => a - b)

let table = document.createElement('table')
let thead = document.createElement('thead')
let tbody = document.createElement('tbody')
let tr = document.createElement('tr')
let th = document.createElement('th')
th.innerHTML = ''
tr.appendChild(th)
for (let col of cols_keys) {
  let th = document.createElement('th')
  th.innerHTML = col
  tr.appendChild(th)
}
thead.appendChild(tr)
table.appendChild(thead)
for (let row of rows_keys) {
  let tr = document.createElement('tr')
  let th = document.createElement('th')
  th.innerHTML = rows[row]['name']
  tr.appendChild(th)
  for (let col of cols_keys) {
    let td = document.createElement('td')
    if (rows[row]['items'][col]) {
      // td.innerHTML = rows[row]['items'][col]['val']
      let el = rows[row]['items'][col]

      let type_ctrl = document.createElement('span')
      type_ctrl.className = 'item_control'
      td.appendChild(type_ctrl)

      if (grid_el[el.type]) grid_el[el.type](type_ctrl, el)
      if (el.code) {
        let local_icon = document.createElement('div')
        local_icon.className = 'local_icon'
        td.appendChild(local_icon)
        local_icon.innerHTML = el.code
      }
      if (el['unit']) {
        console.log('unit', el['unit'], type_ctrl)
        type_ctrl.setAttribute('unit', el['unit'])
      }
    }
    tr.appendChild(td)
  }
  tbody.appendChild(tr)
}
table.appendChild(tbody)
blk.appendChild(table)