const { blk, el, grid_el, ws } = item


let title = blk.getElementsByClassName('item_title')[0]
blk.innerHTML = ''
blk.appendChild(title)

let checkbox_wrap = document.createElement('label')
title.appendChild(checkbox_wrap)
let checkbox_filter = document.createElement('input')
checkbox_filter.type = 'checkbox'
checkbox_filter.checked = true;
checkbox_wrap.appendChild(checkbox_filter)
let checkbox_view = document.createElement('span')
checkbox_view.setAttribute('OFF', 'filter')
checkbox_view.setAttribute('ON', 'filter')
checkbox_view.className = 'slim'
checkbox_wrap.appendChild(checkbox_view)

let group_box = document.createElement('div')
group_box.className = 'type_group'
blk.appendChild(group_box)


let json_data = {
  'ch': {},
  'out': {},
  'other': []
}
for (let item of el.data) {
  if (item.ch) {
    if (!json_data.ch[item.group]) json_data.ch[item.group] = {}
    if (!json_data.ch[item.group][item.ch]) json_data.ch[item.group][item.ch] = []
    json_data.ch[item.group][item.ch].push(item)
  } else if (item.out) {
    if (!json_data.out[item.group]) json_data.out[item.group] = {}
    if (!json_data.out[item.group][item.out]) json_data.out[item.group][item.out] = []
    json_data.out[item.group][item.out].push(item)
  } else {
    json_data.other.push(item)
  }
}


for (let el of json_data.other) {
  let item_control = document.createElement('span')
  item_control.className = 'grid_item'
  group_box.appendChild(item_control)
  let type_ctrl = document.createElement('span')
  type_ctrl.className = 'item_control'
  item_control.appendChild(type_ctrl)

  if (grid_el[el.type]) grid_el[el.type](type_ctrl, el)

  let local_icon = document.createElement('div')
  local_icon.className = 'local_icon'
  item_control.appendChild(local_icon)
  if (el.code) local_icon.innerHTML = el.code
}

let wrap = document.createElement('div')
group_box.appendChild(wrap)
for (let key in json_data.ch) {
  let gr_wraper = document.createElement('div')
  gr_wraper.className = 'type_group_wrap'
  wrap.appendChild(gr_wraper)
  let gr_title = document.createElement('span')
  gr_title.className = 'title'
  gr_wraper.appendChild(gr_title)
  let gr_box = document.createElement('div')
  gr_box.className = 'type_group_box'
  gr_wraper.appendChild(gr_box)

  for (let id in json_data.ch[key]) {
    let el = json_data.ch[key][id]
    let item_control = document.createElement('span')
    item_control.className = 'grid_item'
    gr_box.appendChild(item_control)

    let addr = ''
    let box_wrap = document.createElement('div')
    box_wrap.className = 'grid_item'
    item_control.appendChild(box_wrap)
    let box_title = document.createElement('span')
    box_title.className = 'title'
    box_title.innerHTML = id
    box_wrap.appendChild(box_title)

    for (let param of el) {
      if (param.addr) addr = param.addr

      param.val = parseFloat(param.val)
      let v = 100 * (param.val - param.min) / (param.max - param.min)
      let ctrl_wrap = document.createElement('span')
      ctrl_wrap.className = 'type_ctrl'
      box_wrap.appendChild(ctrl_wrap)

      let ctrl_txt = document.createElement('span')
      ctrl_txt.setAttribute('update', param.code)
      ctrl_txt.setAttribute('unit_name', param.unit_name)
      ctrl_txt.setAttribute('unit', param.unit)
      ctrl_txt.innerHTML = param.val.toFixed(2)
      ctrl_wrap.appendChild(ctrl_txt)

      let ctrl_pb = document.createElement('span')
      ctrl_pb.className = 'progressbar'
      ctrl_pb.setAttribute('update', param.code)
      ctrl_pb.setAttribute('min', param.min)
      ctrl_pb.setAttribute('max', param.max)
      ctrl_wrap.appendChild(ctrl_pb)

      let ctrl_pb_in = document.createElement('span')
      ctrl_pb_in.style.width = v.toFixed(2) + '%'
      ctrl_pb.appendChild(ctrl_pb_in)

      let ctrl_code = document.createElement('span')
      ctrl_code.className = 'type_text'
      ctrl_code.innerHTML = param.code
      ctrl_wrap.appendChild(ctrl_code)
      ws.subscribe(ctrl_code, function (val) {
        val = parseFloat(val)
        ctrl_txt.innerHTML = val.toFixed(2)
        let v = 100 * (param.val - param.min) / (param.max - param.min)
        ctrl_pb_in.style.width = v.toFixed(2) + '%'
      });
    }
    gr_title.innerHTML = `${key}(0x${addr})`
  }
}

wrap = document.createElement('div')
group_box.appendChild(wrap)

for (let key in json_data.out) {
  let gr_wraper = document.createElement('div')
  gr_wraper.className = 'type_group_wrap'
  wrap.appendChild(gr_wraper)
  let gr_title = document.createElement('span')
  gr_title.className = 'title'
  gr_title.innerHTML = key
  gr_wraper.appendChild(gr_title)
  let gr_box = document.createElement('div')
  gr_box.className = 'type_group_box'
  gr_wraper.appendChild(gr_box)


  for (let id in json_data.out[key]) {
    let el = json_data.out[key][id]
    let out_ch = document.createElement('div')
    out_ch.className = 'grid_item grid_item_x1_5'
    out_ch.style.height = '130px'
    gr_box.appendChild(out_ch)
    let title = document.createElement('span')
    title.className = 'title'
    title.innerHTML = id
    out_ch.appendChild(title)
    let ctrl_box = document.createElement('div')
    ctrl_box.className = 'ctrl_box'
    out_ch.appendChild(ctrl_box)

    let out_didgit = []
    for (let param of el) {
      if (param.type != 'in.didgi') continue
      let ctrl = document.createElement('input')
      ctrl.setAttribute('name', param.code)
      ctrl.setAttribute('type', 'checkbox')
      ctrl.setAttribute('value', 'out')
      ctrl.setAttribute('update', param.code)
      if (param.val != '0') ctrl.setAttribute('checked', '')
      out_didgit.push(ctrl)

      let led = document.createElement('span')
      led.className = 'led'
      led.setAttribute('title', param.code)
      out_didgit.push(led)
      ws.subscribe(param.code, function (val) {
        if (val != '0') {
          ctrl.setAttribute('checked', '')
        } else {
          ctrl.removeAttribute('checked')
        }
      });
    }

    for (let param of el) {
      if (param.unit_name != 'level') continue
      param.val = parseFloat(param.val)
      let v = (100 * (param.val - param.min) / (param.max - param.min)).toFixed(0)
      let battary = document.createElement('div')
      battary.className = 'battary ctrl_left'
      ctrl_box.appendChild(battary)
      let battary_lines = document.createElement('span')
      battary_lines.className = 'battary_lines'
      battary.appendChild(battary_lines)
      let battary_text = document.createElement('span')
      battary_text.className = 'battary_text'
      battary_text.setAttribute('type', 'persent')
      battary_text.setAttribute('fixed', 0)
      battary_text.setAttribute('update', param.code)
      battary_text.setAttribute('min', param.min)
      battary_text.setAttribute('max', param.max)
      battary_text.innerHTML = v
      battary.appendChild(battary_text)
      let battary_value = document.createElement('span')
      battary_value.className = 'battary_value'
      battary_value.setAttribute('style', `height:${v}%`)
      battary_value.setAttribute('type', 'height')
      battary_value.setAttribute('update', param.code)
      battary.appendChild(battary_value)
      let battary_lines2 = document.createElement('span')
      battary_lines2.className = 'battary_lines'
      battary_value.appendChild(battary_lines2)
      let battary_text2 = document.createElement('span')
      battary_text2.className = 'battary_text'
      battary_text2.setAttribute('type', 'persent')
      battary_text2.setAttribute('fixed', 0)
      battary_text2.setAttribute('update', param.code)
      battary_text2.innerHTML = v
      battary_value.appendChild(battary_text2)
      let battary_indicator = document.createElement('span')
      battary_indicator.className = 'battary_indicator'
      battary.appendChild(battary_indicator)
      for (let item of out_didgit) battary_indicator.appendChild(item)
      ws.subscribe(param.code, function (val) {
        val = parseFloat(val)
        let v = (100 * (val - param.min) / (param.max - param.min)).toFixed(0)
        battary_text.innerHTML = v
        battary_value.setAttribute('style', `height:${v}%`)
        battary_text2.innerHTML = v
      });
    }

    let description = document.createElement('div')
    description.className = 'ctrl_right description'
    ctrl_box.appendChild(description)
    for (let param of el) {
      if (param.type == 'in.didgi') continue
      if (param.unit_name == 'level') continue
      param.val = parseFloat(param.val)
      let type_ctrl = document.createElement('span')
      type_ctrl.className = 'type_ctrl'
      description.appendChild(type_ctrl)
      let ctrl_txt = document.createElement('span')
      ctrl_txt.setAttribute('update', param.code)
      ctrl_txt.setAttribute('unit_name', param.unit_name)
      ctrl_txt.setAttribute('unit', param.unit)
      ctrl_txt.innerHTML = param.val.toFixed(2)
      type_ctrl.appendChild(ctrl_txt)
      let ctrl_code = document.createElement('span')
      ctrl_code.className = 'type_text'
      ctrl_code.innerHTML = param.code
      type_ctrl.appendChild(ctrl_code)
      ws.subscribe(param.code, function (val) {
        val = parseFloat(val)
        if (checkbox_filter.checked && ctrl_txt.innerHTML != '') {
          let old_val = parseFloat(ctrl_txt.innerHTML)
          val = old_val + (val - old_val) / 5
        }
        ctrl_txt.innerHTML = val.toFixed(2)
      });
    }
  }
}