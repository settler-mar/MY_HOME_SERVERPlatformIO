var rule_list = {};
var js_after_render = false;
var base_types = {};
var tpls = {};
var tpls_queue = [];

getPost('base_types', '', function (data) {
  try {
    base_types = JSON.parse(data)
  } catch { }
});

if (window.NodeList && !NodeList.prototype.filter) {
  NodeList.prototype.filter = Array.prototype.filter;
}

var spa_page = (function () {
  var base_url = '/';
  var option = {
    all_section: false,
    def: false,
    wrapper: false,
    nav: false,
    nav_url_last: false,
    costume_function: {},
    fn: {},
  }

  function onhashchange() {
    var hash = location.hash || option.def;
    if (hash.length < 2) hash = option.def;

    var re = /#([-0-9A-Za-z]+)(\:(.+))?/;
    var match = re.exec(hash);
    hash = match[1];
    var param = match[3];
    this.fn.show(hash, param);
  }

  function show(pageName, param) {
    this.all_section = document.querySelectorAll('section');
    this.all_section.forEach(function (el) {
      el.classList.remove("show");
      content = el.getElementsByClassName('content')
      content[0].innerHTML = "";
    })

    if (!(this_page = document.getElementById(pageName))) {
      this_page = '<section id="' + pageName + '"><h2><span class="bg"></span><span class="text">' + pageName + '</span></h2><div class="content"></div></section>';
      this.wrapper.innerHTML += this_page
      this_page = document.getElementById(pageName);

      this.all_section = document.querySelectorAll('section');
    }
    getPost('pages/' + pageName + '.json', '', function (data) {
      data = JSON.parse(data)
      if (data.title) {
        var this_page_title = this_page.querySelectorAll('h2 .text')[0]
        this_page_title.innerHTML = data.title
      }

      if (data.className) {
        var this_content = this_page.getElementsByClassName('content')[0];
        if (this_content.className.indexOf(data.className) < 0) {
          this_content.className += " " + data.className;
        }
      }

      this_page.classList.add("show");

      if (data.nav && data.nav != undefined) {
        spa_page.set_menu(data.nav)
      }

      if (data['sub-menu']) {
        getPost(data['sub-menu'], '', function (json) {
          json = JSON.parse(json)
          render_sub.bind(this)(pageName, data, json, url)
        }.bind(this))
      }

      if (data.info && this_page.getElementsByClassName('info_blk').length == 0) {
        var this_content = this_page.getElementsByClassName('content')[0];
        var info_blk = document.createElement('div')
        info_blk.classList.add('info_blk')
        info_blk.innerHTML = typeof (data.info) == "string" ? data.info : data.info.join('<br>');
        this_content.parentNode.insertBefore(info_blk, this_content);
      }

      if (data.url) {
        url = data.url;
        if (param && param != undefined) url += '?' + param;
        getPost(url, '', function (json) {
          json = JSON.parse(json)
          render_blk.bind(this)(pageName, data, json, url)
        }.bind(this))
      } else {
        url = '/' + pageName;
        render_blk.bind(this)(pageName, data, {}, url)
      }
    }.bind(this), "GET")
  }

  function render_blk(pageName, data, json, url) {
    if (!data.url) data.url = '/' + pageName;
    if (data.type == "table") {
      generateTable(pageName, data.data, json)
      return;
    }

    if (data.type == "form") {
      generateForm(pageName, data.data, json, data);
      if (js_after_render) {
        eval(js_after_render);
        js_after_render = false;
      }
      return;
    }

    if (data.type == "grid") {
      generateGrid(pageName, data.data, json, data)
      return;
    }
    if (this.costume_function[data.type]) this.costume_function[data.type](pageName, data);
  }

  function render_sub(pageName, data, json, url_) {
    var url = "/#" + pageName
    var sm = document.querySelectorAll('#' + pageName + " .sub-menu");
    if (sm.length > 0) return;
    //url=(url=='/main'?'/':url);
    var content = document.querySelectorAll('#' + pageName + " .content")[0];
    var parent = content.parentNode;
    var out = "";
    for (let i = 0; i < json.length; i++) {
      var sel = (url == json[i].url ? " class='active'" : "");
      out += "<li" + sel + "><a href='" + json[i].url + "'>" + json[i].title + "</a></li>"
    }
    var el = document.createElement('ul');
    el.className = 'sub-menu';
    el.innerHTML = out
    parent.insertBefore(el, content);
  }

  function set_menu(data) {
    if (typeof (data) == "object") {
      html = '';
      var nav = document.querySelectorAll(this.nav)[0];
      for (let i = 0; i < data.length; i++) {
        html += "<a href='" + data[i].url + "'>" + data[i].title + "</a>"
      }
      nav.innerHTML = html
      return;
    }

    if (data && data != undefined && this.nav_url_last != data) {
      this.nav_url_last = data
      getPost(data, '', function (data) {
        data = JSON.parse(data)
        this.fn.set_menu(data)
      }.bind(this))
    }
  }

  function init(params) {
    base_url = '/';
    if (params) {
      if (params.nav) {
        this.nav = params.nav.parant;
        this.fn.set_menu(params.nav.url)
      }
      if (params.costume_function) {
        this.costume_function = params.costume_function;
      }
      if (!params.costume_function ||
        !params.costume_function.base_url ||
        typeof (params.costume_function.base_url) == "undefined") {
        base_url = "/";
      } else {
        base_url = params.costume_function.base_url;
        if (base_url[base_url.length - 1] != '/') {
          base_url += '/';
        }
      }
    }

    this.all_section = document.querySelectorAll('section');
    this.def = document.querySelectorAll('section[default]')[0];
    this.def = "#" + option.def.id;
    this.wrapper = document.querySelectorAll('.wrapper')[0];

    window.addEventListener("hashchange", this.fn.onhashchange);
    window.setTimeout(this.fn.onhashchange);
  }

  option.fn = {
    init: init.bind(option),
    show: show.bind(option),
    set_menu: set_menu.bind(option),
    //app:app.bind(option),
    onhashchange: onhashchange.bind(option),
  };
  return option.fn;
}())

function getXmlHttp() {
  var xmlhttp;
  try {
    xmlhttp = new ActiveXObject("Msxml2.XMLHTTP");
  } catch (e) {
    try {
      xmlhttp = new ActiveXObject("Microsoft.XMLHTTP");
    } catch (E) {
      xmlhttp = false;
    }
  }
  if (!xmlhttp && typeof XMLHttpRequest != 'undefined') {
    xmlhttp = new XMLHttpRequest();
  }
  return xmlhttp;
}

function getPost(url, data, callback, type) {
  var xmlhttp = getXmlHttp();
  if (url[0] == '/') {
    url = url.substring(1);
  }
  if (!base_url || typeof (base_url) == "undefined") {
    var base_url = "/";
  }
  xmlhttp.open(type || 'POST', base_url + url, true);
  xmlhttp.setRequestHeader('Content-Type', 'application/x-www-form-urlencoded');
  if (typeof (data) != "string") {
    data = arrayToQueryString(data);
  }
  xmlhttp.send(data);
  xmlhttp.onreadystatechange = function () {
    if (xmlhttp.readyState == 4) {
      if (xmlhttp.status == 200) {
        callback(xmlhttp.responseText);
      }
    }
  };
}

/*function loadDoc() {
  var xhttp = new XMLHttpRequest();
  xhttp.onreadystatechange = function() {
    if (this.readyState == 4 && this.status == 200) {
     document.getElementById("demo").innerHTML = this.responseText;
    }
  };
  xhttp.open("GET", "ajax_info.txt", true);
  xhttp.send();
}*/

function arrayToQueryString(array_in) {
  var out = new Array();
  for (var key in array_in) {
    if (key.length < 2) continue;
    if (typeof (array_in[key]) == "object") {
      for (var k in array_in[key]) {
        out.push(key + '[]=' + encodeURIComponent(array_in[key][k]));
      }
    } else {
      out.push(key + '=' + encodeURIComponent(array_in[key]));
    }
  }
  return out.join('&');
}

function generateTable(pageName, data, json, echo) {
  if (echo !== false) echo = true;
  var out;

  var input_blk = document.querySelectorAll('#' + pageName + " .content")[0];
  var out = "<thead><tr>";
  for (let i = 0; i < data.length; i++) {
    if (data[i].type == "btn") {
      var btn_f = data[i].fn ? data[i].fn : "";
      out += "<th type='btn' fn='" + btn_f + "'  name='" + (data[i].name || "") + "'>";
      if (typeof (json) == "string") {
        out += '<button class="refresh" onclick="refreshTable(\'' + pageName + '\',\'' + json + '\')">refresh</button>';
        js_after_render = 'refreshTable(\'' + pageName + '\',\'' + json + '\')'
      }
      out += "</th>";
      continue;
    }
    out += "<th name='" + (data[i].name || "") + "' type='" + (data[i].type || "") + "'>" + data[i].title + "</th>"
  }
  out += "</tr></thead><tbody>"

  if (typeof (json) == "string") {

  } else {
    for (var j = 0; j < json.length; j++) {
      out += "<tr>"
      for (var i = 0; i < data.length; i++) {
        out += "<td class='type_" + data[i].type + "'>";
        out += genControl(data[i], json[j]);
        out += "</td>";
      }
      out += "</tr>"
    }
  }
  out += "</tbody>";
  var table_id = typeof (json) == "string" ? " id=" + pageName : '';
  out = '<table' + table_id + '>' + out + '</table>'
  if (echo) {
    input_blk.innerHTML = out
  } else {
    return out;
  }
}

  function genItemList(data, json, id) {
    var out = "";
    if (json.data) {
      out = "<div class='grid_item grid_item-line'";
    } else {
      out = "<div class=grid_item";
    }
    if (json.tpl){
      out +=' tpl='+json.tpl+' id=blk_'+id;  
    }
    out +='>'

    if (json.tpl){
      if (tpls[json.tpl]){
        if (typeof tpls[json.tpl] ===  'function'){
          out +=tpls[json.tpl](data, json)+'</div>'
          return out
        }else
          tpls_queue.push({
            'tpl':json.tpl,
            data,
            json,
            id
          })
      }else{
        tpls[json.tpl] = 'load'
        tpls_queue.push({
          'tpl':json.tpl,
          data,
          json,
          "id": id
        })
        getPost('tpls/' + json.tpl + '.js', '', function (data) {
          tpls[this.tpl] = new Function('data','json',data)
          function update_values(data){
            if (data.code && typeof ws_values[data.code] != 'undefined'){
              data.val = ws_values[data.code]
            }
            if (typeof data.data != 'undefined'){
              for (var i = 0; i < data.length; i++) {
                data.data[i] = update_values(data.data[i])
              }
            }
            return data
          }
          let tpls_queue_new=[]
          for(var el of tpls_queue){
            if (el.tpl==this.tpl){
              if (typeof ws_values != 'undefined')
                el.json = update_values(el.json)
                document.getElementById('blk_'+el.id).innerHTML=tpls[this.tpl](el.data, el.json)
            }else{
              tpls_queue_new.push(el)
            }
          }
          console.log(data)
    
          tpls_queue = tpls_queue_new
        }.bind({
          'tpl': json.tpl
        }), "GET")
      }
    }

    for (var i = 0; i < data.length; i++) {
      if (
        (!data[i].name || typeof (json[data[i].name]) == "undefined") &&
        data[i].type != "ctrl"
      ) continue;

      if (data[i].class && data[i].class.length > 1) {
        out += "<div class=" + data[i].class + ">";
      } else {
        out += "<div>";
      }
      if (data[i].title && data[i].title.length > 0) {
        out += "<span class=title>" + data[i].title + "</span>"
      }
      if (data[i].type && data[i].type.length > 0) {
        if (data[i].type == "ctrl" && !(json.type && json.type.length > 0)) {
          if (json.data) {
            out += "<span class='type_group'>";
            for (var j = 0; j < json.data.length; j++) {
              out += genItemList(data, json.data[j]);
            }
            out += "</span>";
          }
        } else {
          out += "<span class='type_" + data[i].type + "'>"+genControl(data[i], json)+"</span>";
        }
      }
      out += "</div>"
    }
    out +="</div>"
    return out
  }
  
function generateGrid(pageName, data, json, echo) {
    if (echo !== false) echo = true;
    var out = "";
    var input_blk = document.querySelectorAll('#' + pageName + " .content")[0];
    //var out="<thead><tr>";
    //for(i=0;i<data.length;i++){
    //    out+="<th>"+data[i].title+"</th>"
    //}
    //out+="</tr></thead>"
  for (var j = 0; j < json.length; j++) {
    out += genItemList(data, json[j], j)
  }
  out = '<div class=grid_wrap>' + out + '</div>'
  if (echo) {
    input_blk.innerHTML = out
  } else {
    return out
  }
}

function generateForm(pageName, data, json, source) {
  var out;
  rule_list = {}
  url = source.url
  var input_blk = document.querySelectorAll('#' + pageName + " .content")[0];
  var out = "<form method='post' action=" + url + ">";
  for (var i = 0; i < data.length; i++) {
    json[data[i].name] = typeof (json[data[i].name]) != "undefined" ? json[data[i].name] : typeof (data[i].default) != "undefined" ? data[i].default : "";
    if (data[i].type == "table") {
      if (typeof (data[i].url != "undefined"))
        json[data[i].name] = data[i].url;
      out += generateTable(data[i].name, data[i].data, json[data[i].name], false)
      continue;
    }

    if (data[i].type == "hidden") {
      out += "<input name=" + data[i].name + " type=hidden value='" + json[data[i].name] + "'>"
      continue;
    }

    if (data[i].type != "radio" && data[i].type != "checkbox") {
      baze_tag = "label"
    } else {
      baze_tag = "div"
    }

    classList = ['label']
    if (data[i].type == 'mini_form') classList.push('mini_form_wrap')

    out += "<" + baze_tag + " class='" + classList.join(' ') + "'"
    if (data[i].title) out += " text='" + data[i].title + "'"
    if (data[i].maxLine) out += " data-max-line=" + data[i].maxLine
    out += ">"

    if (data[i].info) {
      out += "<div class=info_blk>"
      out += typeof (data[i].info) == "string" ? data[i].info : data[i].info.join('<br>');
      out += "</div>"
    }

    if (data[i].prefix) out += data[i].prefix;

    out += genControl(data[i], json, source);

    if (data[i].rule) {
      rule_list[data[i].name] = data[i].rule;
    }

    if (data[i].sufix) out += data[i].sufix;
    out += "</" + baze_tag + ">";
  }
  submitName = source.submitName || "Save";
  out += "<input type='submit' value='" + submitName + "'>"
  out += "</form>";
  input_blk.innerHTML = out

  test_rule();
  var form = input_blk.querySelectorAll('form')[0]
  form.onsubmit = function (e) {
    if (e.preventDefault) e.preventDefault()
    updateForm = true
    if (e.classList && e.classList.contains('mini_form')) {
      outs = JSON.parse(e.getAttribute('vars') || '{}')
      post = arrayToQueryString(outs);
    } else if (document.activeElement.classList.contains('mini_form')) {
      form = document.activeElement.closest('.mini_form_wrap')
      els = form.querySelector('[vars][type=submit]')
      outs = {}
      if (!!els) {
        outs = JSON.parse(els.getAttribute('vars'))
      }
      post = serialize_form(form, outs);
      // updateForm = false
    } else {
      form = this;
      post = serialize_form(form);
    }
    form.classList.add("loading");
    getPost(url, post, function (json) {
      form.classList.remove("loading");
      json = JSON.parse(json)
      if (typeof (json_alert) != "undefined") {
        json_alert.analis(json)
      } else {
        if (json.msg) {
          showAlert(json.msg);
        }
        if (json.reload) {
          location.reload();
        }
      }
      if (updateForm) generateForm(pageName, data, json, source)
    })
    return false;
  }
}

function genControl(data_, json, source) {
  var types = Object.assign({}, base_types, source ? source.types || {} : {});
  let wrap_class = typeof (data_.class) != "undefined" ? data_.class : "";

  function gen_custom_type(type_name, value, base = false, is_multi = false) {
    if (!base) {
      base = "<input name=" + data.name + " value='" + value + "' type=text>";
    }
    let tt = types[type_name];
    let json_ = {};
    json_[data.name] = value;
    let out = ""
    for (var j = 0; j < tt.length; j++) {
      if (typeof (tt[j].title) != "undefined") {
        out += '<span title="' + tt[j].title + '"';
        if (tt[j].isJson) {
          out += ' big '
        }
        if(tt[j].width){
          out += ' style="width: ' + tt[j].width
          if (!(tt[j].width.toLowerCase().indexOf('px')+tt[j].width.indexOf('%'))){
            out +='px'  
          }
          out +='" '
        }
        out += '>'
      }
      if (tt[j].type == "parent") {
        out += base;
      } else {
        tt[j].parentName = data.name;
        var n = tt[j].name;
        tt[j].name = data.name + "_" + tt[j].name;

        var val = typeof (json[tt[j].name]) != "undefined" ? json[tt[j].name] : (is_multi ? [] : "");;
        if (is_multi) {
          val = (typeof (val) == "object") && typeof (val[dop_attr.index]) != "undefined" ? val[dop_attr.index] : "";
        };
        if (tt[j].type == "checkbox") {
          tt[j].title = dop_attr ? Math.pow(2, dop_attr.index):'';
          var v = 0;
          if (typeof (json[tt[j].name]) !== "undefined") {
            if (json[tt[j].name].indexOf(tt[j].title) >= 0) {
              v = 1;
            }
          }
          tt[j].value = v;
        } else {
          json_[tt[j].name] = val;
        }
        tt[j].event = "onchange='test_multiinput(this)' onkeyup='test_multiinput(this,true)'";
        out += genControl(tt[j], json_, source);
        tt[j].name = n;
      }
      if (typeof (tt[j].title) != "undefined") {
        out += '</span>';
      }
    }
    return out
  }


  function genInput(data, json, dop_attr) {
    var is_multi = false;
    var value = 0;
    var dop = "";
    if (!dop_attr) {
      value = (typeof (json[data.name]) != 'undefined' ? json[data.name] : "");
      if (data.event) {
        dop += " " + data.event
      }
    } else {
      is_multi = true;
      value = dop_attr.value;
      dop = dop_attr.dop;
      if (dop_attr.is_multi) {
        dop += " class='multiinput' type=text onchange='test_multiinput(this)' onkeyup='test_multiinput(this,true)'";
      }
    }
    dop += " type=";
    dop += data.type && data.type != "input" ? data.type : "text";

    if (data.class) {
      dop += " class='" + data.class + "'";
    }

    if (data.placeholder) {
      dop += " placeholder='" + data.placeholder + "'";
    }

    if (data.value) {
      value = data.value;
    }

    if (data.vars) {
      dop += "vars='" + JSON.stringify(data_.vars) + "'"
    }

    if (data.onClick) {
      dop += " onclick='" + data.onClick + "(this)'"
    }

    if (data.isJson) {
      dop += " json onfocus='changeToTextArea(this)'"
    }

    if (data.update) dop += " update=" + data.update

    var out = "";
    var css = "";
    var base = "<input name=" + data.name + dop + " value='" + value + "' type=text>";
    if (data.subtype && types[data.subtype]) {
      css += "multiinput_wrap";
      out += gen_custom_type(data.subtype, value, base, is_multi)
    } else {
      out += base;
    }

    if (is_multi) {
      css += " multiline_line"
    }

    if (css.length > 4) out = "<div class=\"" + css + "\">" + out + "</div>";

    return out;
  }

  var out = '';
  var data = {};

  if (data_.type == "ctrl") {
    type = json.type.split('.');
    if (type[0] == "in") {
      data.enabled = false
    }
    if (type[1] == "analog") {
      /*if(type[0]=="in"){
        data.type="text";
      }*/
      if (typeof (json.min) != "undefined" && typeof (json.max) != "undefined") {
        data.type = "progressbar";
        data.min = json.min;
        data.max = json.max;
        data.edit = (type[0] == "out" ? true : false);
      } else {
        data.type = "text";
      }
      data.title = "";
      data.name = "val";
    }

    if (type[1] == "didgi") {
      data.type = "checkbox";
      data.state = {
        on: "ON",
        off: "off"
      };
      data.title = type[0];
    }
    if (type[1] == "flash") {
      data.type = "flash";
      data.title = type[0];
    }
    if (type[1] == "color") {
      data.type = "color";
      data.title = type[0];
    }

    if (!data.type) {
      data.type = type[1];
      if (!data.name) {
        data.name = json.code
      }
      if (!json[data.name]) {
        json[data.name] = json.val
      }
    }
    data.update = json.code;
    data.value = json.val;
  } else {
    data = data_;
  }
  if (data.name && data.name.indexOf("@parent") >= 0 && data.parentName) {
    data_.name = data_.parentName;
    data = data_;
  }

  var value = typeof (json[data.name]) != 'undefined' ? json[data.name] : data.value

  if (data.update) data.update_name = data.update;
  if (data.type == "flash") {
    var dop_attr = "update=" + data.update
    out += "<span class='flash' update='" + data.update + "'>";
    out += "</span>";
  }

  if (data.type == "color") {
    var dop_attr = "update=" + data.update
    if (data.name) {
      out += '<input type=hidden value="' + value + '" name=' + data.name + '>'
    }
    out += "<span class='color_box' update='" + data.update + "' style='background:" + colFromNum(value) + "'>";
    out += "</span>";
    if (data.enabled !== false) {
      out += getColorLine()
    }
  }
  if (data.type == "text") {
    if (data.update_name && !data.update) {
      data.update = json[data.update_name]
    }

    if (data.update) {
      var dop_attr = "update=" + data.update + " onchange=ws_test(this)"
      out += "<span " + dop_attr + ">";
      out += value;
      out += "</span>";
    } else {
      out += value;
    }
  }
  if (data.type == "progressbar") {
    if (data.update_name && !data.update) {
      data.update = json[data.update_name]
    }

    if (data.update) {
      var dop_attr = "update=" + data.update + " onchange=ws_test(this)"
      out += "<span " + dop_attr + ">";
      out += value;
      out += "</span>";
      out += "<span " + dop_attr + " class='progressbar' min=" + data.min + " max=" + data.max + ">";
      v = parseFloat(value ? value : 0);
      min = parseFloat(data.min ? data.min : 0);
      max = parseFloat(data.max ? data.max : 0);
      if (min == max) max += 100;
      v = 100 * (v - min) / (max - min);
      if (v < 0) v = 0;
      if (v > 100) v = 100;
      if (data.edit) {
        out += "<span class='ctrl'>";
        var f = 0;
        if (max - min < 50) {
          f = 2;
        }
        for (var j = 0; j <= 50; j++) {
          var val = min + (max - min) * (j / 50);
          out += "<span onclick=\"ws_test(this)\" value='" + val.toFixed(f) + "'></span>";
        }
        out += "</span>";
      }
      out += "<span style='width:" + v.toFixed(2) + "%'></span>";
      out += "</span>";
    } else {
      out += value;
    }
  }
  if (data.type == "input") {
    out += genInput(data_, json)
  }
  if (data.type == "hidden") {
    out += genInput(data_, json)
  }

  if (data.type == "mini_form") {
    for (var k = 0; k < data.elements.length; k++) {
      data_ = data.elements[k]
      data_.class = 'mini_form'
      if (data_.type == 'submit') {
        out += genInput(data_, json)
      } else if (data_.type == 'button') {
        data_.onClick = 'submitForm'
        out += genInput(data_, json)
      } else {
        out += genControl(data_, json, source)
      }
    }
  }

  if (data.type == "multiinput") {
    var value = value || "";
    if (typeof (value) != "object") {
      value = [value];
    }
    if (value.length == 0 || value[value.length - 1].length != 0) {
      if (data.maxLine && value.length >= data.maxLine) {

      } else {
        value.push("")
      }
    }
    if (typeof (data.minLine) !== "undefined" && data.minLine > value.length) {
      for (var j = value.length; j < data.minLine; j++) {
        value.push("")
      }
    }
    for (var j = 0; j < value.length; j++) {
      dop_attr = ''
      if (data.maxLine) {
        dop_attr = " data-max-line=" + data.maxLine + " "
      }
      if (data.enabled === false) {
        dop_attr += " readonly";
      }
      if (data.update_name) {
        dop_attr += " update=" + json[data.update_name] + " onchange=ws_test(this)";
      }
      dop_attr = {
        value: value[j],
        is_multi: true,
        dop: dop_attr,
        index: j
      }
      out += genInput(data, json, dop_attr);
    }
  }
  if (data.type == "password") {
    out += "<input name=" + data.name + " type=password >"
  }
  if (data.type == "control") {
    out += "<div class=remove onclick='remove_line'>" + (data.text || "Remove") + "</div>"
  }
  if (data.type == 'bites'){
    value = parseInt(value || 0)
    out+="<input name=" + data.name + " type=hidden value='"+value+"'>"
    out+="<span class=bits_checkbox>"
    for (var j in data.value) {
      j = parseInt(j);
      ch = value & (2**j)?'checked':''
      out += "<label class=radio>"
      out += "<input name=" + data.name +"_" +j+  " type=checkbox value='" + j + "'" + ch + " onchange='test_bits(this)'>"
      out += "<span>" + data.value[j] + "</span>"
      out += "</label>"
    }
    out+="</span>"
  }
  if (data.type == "radio" || data.type == "checkbox") {
    dop_to_span = '';

    if (data.width) {
      dop_to_span += "style='width:" + data.width + "' "
    }
    if (data.state) {
      dop_to_span += "on='" + data.state.on + "' "
      dop_to_span += "off='" + data.state.off + "' "
    }
    val = value;
    k = 0;

    function gen_ch(j, ch, txt) {
      ch = ch ? " checked " : "";
      if (data.enabled === false) {
        ch += " disabled";
      }
      if (data.update) {
        ch += " update=" + data.update + " onchange=ws_test(this)"
      } else if (data.update_name) {
        ch += " update=" + json[data.update_name] + '.' + k + " onchange=ws_test(this)"
      }
      k++;
      out += "<label class=radio>"
      out += "<input name=" + data.name + " type=" + data.type + " value='" + j + "'" + ch + " onchange='test_rule()'>"
      out += "<span " + dop_to_span + ">" + txt + "</span>"
      out += "</label>"
    }
    if (typeof (value) == "object") {
      for (var j in data.value) {
        j = parseInt(j);
        if (typeof (val) == "object") {
          ch = val.indexOf(j) >= 0;
        } else {
          ch = val == j;
        }

        gen_ch(j, ch, data.value[j]);
      }
    } else {
      gen_ch(data.title || "", value != 0, "");
    }
  }
  if (data.type == "href") {
    href = value
    description = ("parentName" in data ? data.parentName + "_" : "") + (data.description || "")
    txt = json[description] || href

    if (href) out += '<a href="' + href + '">'

    if (data.icon) {
      out += '<span>' + txt + '</span>';
      icon = json[data.icon];
      if (!icon) icon = "";
      out += '<i class="' + icon + '"></i>';
    } else {
      out += txt;
    }

    if (href) out += '</a>'
  }
  if (data.type == "select") {
    var value = value;
    out += "<select name=" + data.name + ">";
    if (data.variant_list && source.variant_list && source.variant_list[data.variant_list]) {
      data.variant = source.variant_list[data.variant_list]
    }
    for (var prop in data.variant) {
      out += "<option value=" + prop + (value == prop ? " selected" : "") + ">" + data.variant[prop] + "</option>";
    }
    out += "</select>";
  }
  if (data.type && data.type.substr(0, 4) == "addr") {
    var value = value;
    if (!value) {
      value = "";
    }

    data = Object.assign({}, data_);
    data.type = "hidden";
    out = genControl(data, json, source);

    if (value.length < 2) {
      value = [
        value,
        ""
      ];
    } else {
      value = [
        value[0],
        value.substr(1)
      ];
    }
    console.log(data_.type)
    data = Object.assign({}, types[data_.type][0]);
    data.name = data_['name'] + "_mode";
    if (data_.event) {
      data.event = data_.event;
    }

    json_ = {};
    json_[data_['name'] + "_mode"] = value[0];
    json_[data_['name'] + "_addr"] = value[1];

    out += genControl(data, json_, source)

    data.name = data_['name'] + "_addr";
    data.type = "input";
    
    data.class = "big_input"
    out += genControl(data, json_, source);
    out = "<div class='group-addr "+wrap_class+"'>" + out + "</div>";
  } else if (data.type && types[data.type]) {
    out += '<div class="one_line">' + gen_custom_type(data.type, value) + '</div>'
  }
  return out;
}

function showAlert(txt) {
  alert = '<div class="alert">' + txt + '</div>'
  document.querySelectorAll('header')[0].innerHTML += alert;
  setTimeout(function () {
    alert = document.querySelectorAll('.alert')[0];
    alert.remove()
  }, 2000)
}

function serialize_input_wrap(form, out, is_array = false) {
  if (is_array){
    let els = form.querySelectorAll('[type=radio]:not(:checked),[type=checkbox]:not(:checked)')
    for (let i = 0; i < els.length; i++) {
      if (els[i].name && typeof (els[i].value) != "undefined") {
        if (typeof (out[els[i].name]) == "undefined") {
          out[els[i].name] = []
        }
        out[els[i].name].push('')
      }
    }
  }
  let els = form.querySelectorAll('select,[type=text],[type=hidden],input[type=""],input:not([type]),[type=password],[type=radio]:checked,[type=checkbox]:checked')
  for (let i = 0; i < els.length; i++) {
    if (els[i].name && typeof (els[i].value) != "undefined") {
      if (is_array) {
        if (typeof (out[els[i].name]) == "undefined") {
          out[els[i].name] = []
        }
        out[els[i].name].push(els[i].value)
      } else {
        if (typeof (out[els[i].name]) != "undefined") {
          if (typeof (out[els[i].name]) != "object") {
            out[els[i].name] = [out[els[i].name]]
          }
          out[els[i].name].push(els[i].value);
        }else{
          out[els[i].name] = els[i].value
        }
      }
    }
  }
  return out
}

function is_not_empyt_form_line(line){
  let els = line.querySelectorAll('[type=text],input[type=""],input:not([type]),[type=password],[type=checkbox]:checked')
  for (let i = 0; i < els.length; i++) {
    if (typeof (els[i].value) != "undefined" && els[i].value.length > 0) {
      return true
    }
  }
  return false
}

function serialize_form(form, out_) {
  let out = out_ || {}

  let is_mini_form = form.classList.contains('mini_form_wrap')

  let els = form.children;
  for (let i = 0; i < els.length; i++) {
    let el = els[i];
    if (el.tagName == "BUTTON" || el.type=='submit' || el.type=='button') continue;
    if (is_mini_form && !el.classList.contains('mini_form')) continue;
    if (el.classList.contains('mini_form_wrap')) continue;

    if (el.name && el.name.length > 0) {
      if (el.type == "checkbox" || el.type == "radio") {
        if (el.checked) {
          if (typeof (out[el.name]) == "undefined") {
            out[el.name] = el.value;
          } else {
            if (typeof (out[el.name]) == "object") {
              out[el.name].push(el.value);
            } else {
              out[el.name] = [out[el.name], el.value]
            }
          }
        }
      } else {
        out[el.name] = el.value;
      }
      continue;
    }

    let multi_element = el.querySelectorAll('.multiinput_wrap')
    if (multi_element.length > 0) {
      for (var j = 0; j < multi_element.length; j++) {
        let line_el = multi_element[j]
        if (is_not_empyt_form_line(line_el)) out = serialize_input_wrap(line_el, out, true)
      }
    }else{
      out = serialize_input_wrap(el, out)
    }
  }

  return arrayToQueryString(out);
}

function test_rule() {
  var t_val = {}
  var t_val = {}
  for (var j in rule_list) {
    sel = true;
    for (var i in rule_list[j]) {
      if (t_val[i] == undefined) {
        t_val[i] = document.querySelectorAll('[name=' + i + ']:checked')
        t_val[i] = t_val[i].length > 0 ? t_val[i][0].value : "";
      }
      sel = sel && (t_val[i] == rule_list[j][i]);
    }
    el = document.querySelectorAll('[name=' + j + ']')[0].parentNode;
    if (!el.hasClass('label')) el = el.parentNode
    if (sel) {
      el.classList.remove("hiden");
    } else {
      el.classList.add("hiden");
    }
  }
}

function test_multiinput(el_s, not_del) {
  el = el_s.closest('.multiline_line');
  console.log(el)
  mt_arr = el.parentNode.querySelectorAll('.multiline_line:not(.anim_hide)');
  if (!not_del && el != mt_arr[mt_arr.length - 1] && el_s.value.length < 1) {
    if (!is_not_empyt_form_line(el)) {
      animateAndRemove(el, 'anim_hide')
      return;
    }
  }

  if (el == mt_arr[mt_arr.length - 1] && el_s.value.length > 0) {
    el_wr = el.parentNode;

    if (el_wr.dataset.maxLine && mt_arr.length >= el_wr.dataset.maxLine) return

    clone_el = mt_arr[0].cloneNode()
    clone_el.innerHTML = el.innerHTML;
    clone_el.classList.remove('anim_show');
    el.after(clone_el)
    clone_el.classList.add('anim_show');
    return;
  }

  if (el != mt_arr[mt_arr.length - 1] && el_s.value.length == 0 && mt_arr[mt_arr.length - 1].querySelector('input[type=text].multiinput').value.length == 0) {
    //animateAndRemove(mt_arr[mt_arr.length-1],'anim_hide')
  }
}

function addClassWithCalback(element, className, callback) {
  var ev_name = ["animationend", "animationend", "webkitAnimationEnd", "oanimationend", "MSAnimationEnd"];
  element.classList.remove(className);
  for (var i = 0; i < ev_name.length; i++) {
    element.addEventListener(ev_name[i], callback, false);
  }
  element.classList.add(className);
}

function animateAndRemove(element, className) {
  var remove_el = function () {
    this.remove()
  }
  addClassWithCalback(element, className, remove_el)
}

HTMLElement.prototype.hasClass = function (cls) {
  var i;
  var classes = this.className.split(" ");
  for (let i = 0; i < classes.length; i++) {
    if (classes[i] == cls) {
      return true;
    }
  }
  return false;
};

function ws_test(el) {
  if (!ws) return;
  par = false;
  if (el.tagName == "INPUT") {
    if (el.type == "checkbox" || el.type == "radio") {
      val = el.checked ? 255 : 0;
    } else {
      val = el.value;
    }
    addr = el.attributes['update'].value;
  } else if (el.tagName == "SPAN" || el.tagName == "DIV") {
    if (el.parentElement.parentElement.classList.value == "progressbar") {
      par = el.parentElement.parentElement
      val = el.attributes['value'].value
      addr = par.attributes['update'].value;
    }
    if (el.parentElement.classList.value == "colorLine") {
      par = el.parentElement.parentElement
      val = el.attributes['value'].value

      var box = el.parentElement.parentElement.getElementsByClassName('color_box')[0]
      addr = box.attributes['update'].value;
      box.style.backgroundColor = colFromNum(val)
    }
  } else {
    return;
  }

  if (par) {
    inputs = par.getElementsByTagName('input')
    for (let input of inputs) {
      input.value = val
    }
  }

  if (addr == 'undefined') return false;

  str = addr + "#" + val;
  ws.send(str);
}

function refreshTable(table, url) {
  this.event.preventDefault();
  var box = document.getElementById(table);
  if (box.hasClass('loading')) return false;
  box.classList.add('loading');
  box.getElementsByTagName('tbody')[0].innerHTML = '';
  getPost(url, '', function (data) {
    table = this.toString();
    var box = document.getElementById(table);
    box.classList.remove('loading');
    var cols = box.getElementsByTagName('th');
    data = JSON.parse(data);
    if (!data[table]) return;
    data = data[table];
    out = '';
    for (var i = 0; i < data.length; i++) {
      out += "<tr>";
      var t_data = JSON.stringify(data[i]);
      for (j = 0; j < cols.length; j++) {
        var col = cols[j];
        out += "<td>";
        var type = !!col.attributes.type ? col.attributes.type["value"] : "";
        var name = !!col.attributes.name ? col.attributes.name["value"] : "";
        var fn = !!col.attributes.fn ? col.attributes.fn["value"] : "";
        var val = (typeof (data[i][name]) != "undefined") ? data[i][name] : "";
        if (type == "counter") {
          out += (i + 1);
        } else if (type == "btn") {
          out += "<button class=\"refresh\" onclick='" + fn + "(" + t_data + ");'>" + name + "</button>";
        } else {
          out += val;
        }
        out += "</td>";
      }
      out += "</tr>";
    }
    box.getElementsByTagName('tbody')[0].innerHTML = out;
  }.bind(table), 'GET')
  return false;
}

document.body.onchange = function (event) {
  if (!event.srcElement.parentElement.hasClass('group-addr')) return;
  var parent = event.srcElement.parentElement;
  var els = parent.querySelectorAll('input,select');
  els[0].value = els[1].value + els[2].value
}

function submitForm(e) {
  e.closest('form').onsubmit(e)
}

function colFromNum(pos) {
  function toHex(a) {
    return (a < 16 ? '0' : '') + a.toString(16)
  }
  var r = 0;
  var g = 0;
  var b = 0;
  if (pos == 256) {
    r = 255;
    g = 255;
    b = 255;
  } else {
    pos = pos % 255;
    pos = pos * 6;
    if (pos <= 255) {
      b = pos;
      r = 255;
    } else if (pos < 510) {
      pos = 510 - pos;
      r = pos;
      b = 255;
    } else if (pos < 765) {
      pos = pos - 510;
      g = pos;
      b = 255;
    } else if (pos < 1020) {
      pos = 1020 - pos
      b = pos
      g = 255
    } else if (pos < 1275) {
      pos = pos - 1020
      r = pos
      g = 255
    } else {
      pos = 1530 - pos
      g = pos
      r = 255
    }
  }

  return ('#' + toHex(r) + toHex(g) + toHex(b)).toUpperCase()
}

function getColorLine() {
  out = '<div class="colorLine">'
  w = 98 / 257;
  for (let i = 0; i < 257; i++) {
    style = '';
    style += (i < 256) ? 'width:' + w.toFixed(3) + '%;' : 'flex-grow: 2;'
    style += 'background:' + colFromNum(i) + ';';
    out += '<div style="' + style + '" onclick=\"ws_test(this)\" value=' + i + '></div>';
  }
  out += '</div>'
  return out;
}

function changeToTextArea(el) {
  if (!el.parentNode.getElementsByTagName('textarea').length) {
    ta = document.createElement('textarea')
    ta.classList.add('popup_editor')
    el.parentNode.append(ta)
    ta.onblur = function () {
      this.parentNode.getElementsByTagName('input')[0].value = this.value
    }
  } else {
    ta = el.parentNode.getElementsByTagName('textarea')[0]
  }
  ta.value = el.value
  setTimeout(function (ta) { ta.focus() }, 200, ta)
  ta.focus()
}

function test_bits(el){
  let val=0
  el.parentNode.parentNode.querySelectorAll(':checked').forEach(function(el){
    val += 2**parseInt(el.value)
  })
  el.parentNode.parentNode.parentNode.getElementsByTagName('input')[0].value=val
}