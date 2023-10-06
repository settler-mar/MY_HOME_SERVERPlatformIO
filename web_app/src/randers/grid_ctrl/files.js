export function files_ctl(parent, el) {
  let wrap = document.createElement('ul')
  wrap.className = 'file_list'
  for (let item of el.values) {
    let file_name = item.split('/')
    file_name = file_name[file_name.length - 1]
    if (file_name == '.txt' || file_name == '_.txt') continue
    let li = document.createElement('li')
    li.innerText = file_name
    wrap.appendChild(li)

    li.addEventListener('click', function () {
      window.open(item, '_blank')
    })
  }
  parent.appendChild(wrap)
}