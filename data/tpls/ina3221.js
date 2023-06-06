console.log('ina3221')
out = `<div class="item_title"><span class="title">📝</span>
          <span class="type_href"><a href="${json.href}">${json.title}</a></span>
      </div><div class=type_group>`

json_data = {
  'ch':{},
  'out':{},
  'other':[]
}
for (let i =0; i<json.data.length; i++){
  let el = json.data[i]
  if (el.ch){
    if(!json_data.ch[el.group])json_data.ch[el.group]={}
    if(!json_data.ch[el.group][el.ch])json_data.ch[el.group][el.ch]=[]
    json_data.ch[el.group][el.ch].push(el)
  }else if(el.out){
    if(!json_data.out[el.group])json_data.out[el.group]={}
    if(!json_data.out[el.group][el.out])json_data.out[el.group][el.out]=[]
    json_data.out[el.group][el.out].push(el)
  }else{
    json_data.other.push(el)
  }
}

for(let el of json_data.other){
  out+=genItemList(data, el)
}

out+='<div>'
for (let key in json_data.ch){
  let addr = ''
  let out_ch = ''
  for (let id in json_data.ch[key]){
    let el =  json_data.ch[key][id]
    out_ch+=`<span class=grid_item><span class='title'>${id}</span>`
    for(let param of el){
      if (param.addr)addr = param.addr
      param.val = parseFloat(param.val)
      let v = 100*(param.val - param.min)/(param.max-param.min)
      out_ch+=`<span class=type_ctrl>
                  <span update="${param.code}" unit_name="${param.unit_name}" unit="${param.unit}">
                      ${param.val}
                  </span>
                  <span update="${param.code}" class="progressbar" min="${param.min}" max="${param.max}">
                    <span style="width:${v.toFixed(2)}%"></span>
                  </span>
                  <span class="type_text">${param.code}</span>
                </span>`
    }
    out_ch+='</span>'
  }
  out+=`<div class=type_group_wrap>
        <span class='title'>${key}(0x${addr})</span>
        <div class=type_group_box>${out_ch}</div>
      </div>`
}
out+='</div>'

out+='<div>'
for (let key in json_data.out){
  let out_ch = ''
  for (let id in json_data.out[key]){
    let el =  json_data.out[key][id]

    out_ch+=`<div class="grid_item grid_item_x1_5" style="height: 130px;"><span class='title'>${id}</span><div class=ctrl_box>`
    
    out_didgit=''
    for(let param of el){
      if (param.type != 'in.didgi') continue
      out_didgit+=`
        <input name="${param.code}" type="checkbox" value="out" update="${param.code}" ${param.val ? " checked " : ""}>
        <span class="led" title=${param.code}>`
    }

    for(let param of el){
      if (param.unit_name != 'lavel') continue
      param.val=parseFloat(param.val)
      let v = (100*(param.val - param.min)/(param.max-param.min)).toFixed(0)
      let code = `update="${param.code}" min="${param.min}" max="${param.max}"` 
      out_ch+=`
      <div class='battary ctrl_left'>
        <span class=battary_lines></span>
        <span class=battary_text ${code} type='persent' fixed=0>${v}</span>
        <span class=battary_value ${code} style='height:${v}%' type='height'>
          <span class=battary_lines></span>
          <span class=battary_text ${code} type='persent' fixed=0>${v}</span>
        </span>
        <span class=battary_indicator>${out_didgit}</span>
      </div>`
    }
    out_ch+='<div class="ctrl_right description">'
    
    for(let param of el){
      if (param.type == 'in.didgi') continue
      if (param.unit_name == 'lavel') continue
      param.val=parseFloat(param.val)
      out_ch+=`<span class=type_ctrl>
                  <span update="${param.code}" unit_name="${param.unit_name}" unit="${param.unit}">
                      ${param.val.toFixed(2)}
                  </span>
                  <span class="type_text">${param.code}</span>
                </span>`
    }
    
    out_ch+='</div></div></div>'
  }
  
  out+=`<div class=type_group_wrap>
        <span class='title'>${key}</span>
        <div class=type_group_box>${out_ch}</div>
      </div>`
}
out+='</div>'
out+='</div>'
return out