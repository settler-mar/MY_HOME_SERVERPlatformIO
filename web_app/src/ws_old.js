export default ws = function () {

  var ws = false;
  var ws_timer = false;
  var animationEnd = 'webkitAnimationEnd mozAnimationEnd MSAnimationEnd oanimationend animationend';
  let ws_error = 0
  var ws_values = {}

  function ws_start() {
    if (ws) {
      ws.close();
      ws.onclose = function () { };
      ws.onopen = function () { };
      ws.onerror = function () { };
      ws.onmessage = function () { };
      if (ws.terminate) ws.terminate()
      console.log('kill ws')
    }

    ws = new WebSocket('ws://' + location.hostname + ':81');
    //ws_timer=setInterval(ws_start,2000);

    ws.onopen = function () {
      console.log('WebSocket Connect');
      clearInterval(ws_timer);
    };

    ws.onerror = function (error) {
      console.log('WebSocket Error ', error);
      ws_error++
      if (ws_error > 600) ws_error = 600
      clearInterval(ws_timer);
      ws.close();
      //ws_timer=setInterval(ws_start,1000+ws_error*100);
    };

    ws.onclose = function () {
      console.log('WebSocket connection closed');
      ws_error++
      ws.close();
      if (ws_error > 600) ws_error = 600
      clearInterval(ws_timer);
      //ws_timer=setInterval(ws_start,1000+ws_error*100);
    };

    ws.onmessage = function (e) {
      console.log('Server: ', e.data);
      var t = e.data.split('#');
      var command = t.shift();
      t = t.join('#');
      var val = parseFloat(t);
      if (!isFinite(t) || isNaN(val)) {
        val = t;
      }

      ws_error = 0

      if (command == "console") {
        var console_ = document.getElementById('console');
        if (!console_) {
          console_wrap = document.createElement('div');
          console_wrap.id = 'console_wrap';
          document.getElementsByTagName('body')[0].appendChild(console_wrap);

          console_ = document.createElement('div');
          console_.id = 'console';
          console_wrap.appendChild(console_);

          console_ = document.createElement('div');
          console_.id = 'console_ctrl';
          console_wrap.appendChild(console_);
          console_.addEventListener("click", function () {
            console_wrap = document.getElementById('console_wrap');
            if (console_wrap.classList.contains("active")) {
              console_wrap.classList.remove("active")
            } else {
              console_wrap.classList.add("active")
            }
          });

          console_ = document.getElementById('console');
        }

        function tz(v, n) {
          v += "";
          if (v.length < 2) v = "0" + v;
          if (n == 3 && v.length < 3) v = "0" + v;
          return v;
        }

        var d = new Date();
        ts = d.getHours() + ":" + tz(d.getMinutes()) + ":" + tz(d.getSeconds()) + "." + tz(d.getMilliseconds(), 3)
        console_li = document.createElement('div');
        console_li.innerHTML = '<span>' + ts + '</span>' + val;
        //console_.appendChild(console_li);
        console_.insertBefore(console_li, console_.firstChild)
        return;
      }

      ws_values[command] = val
      var els = document.querySelectorAll('[update="' + command + '"]');
      for (var i = 0; i < els.length; i++) {
        el = els[i];
        let el_type = el.getAttribute('type') || '';
        if (el.tagName == "SPAN") {
          if (el.hasClass('progressbar')) {
            min = el.getAttribute('min');
            max = el.getAttribute('max');
            v = 100 * (val - min) / (max - min);
            if (v < 0) v = 0;
            if (v > 100) v = 100;
            if (el.children[0].classList.value == 'ctrl') {
              el.children[1].style.width = v.toFixed(2) + "%";
            } else {
              el.children[0].style.width = v.toFixed(2) + "%";
            }
          } else if (el.hasClass('flash')) {
            var span = document.createElement('span');
            function removeEl() {
              this.remove();
            }
            span.addEventListener(animationEnd, removeEl, false);
            el.append(span);
          } else if (el.hasClass('color_box')) {
            el.style.background = colFromNum(val)
          } else if (el_type == 'persent') {
            min = el.getAttribute('min');
            max = el.getAttribute('max');
            v = 100 * (val - min) / (max - min);
            if (v < 0) v = 0;
            if (v > 100) v = 100;
            el.innerText = v.toFixed(el.getAttribute('fixed') || 0);
          } else if (el_type == 'height' || el_type == 'width') {
            min = el.getAttribute('min');
            max = el.getAttribute('max');
            v = 100 * (val - min) / (max - min);
            if (v < 0) v = 0;
            if (v > 100) v = 100;
            el.style[el_type] = v.toFixed(2) + "%";
          } else {
            el.innerText = val;
          }
        }
        if (el.tagName == "INPUT") {
          if (el.type == "checkbox" || el.type == "radio") {
            el.checked = (val != 0);
          } else {
            el.value = val;
          }
        }
      }
    };
  }

  function ws_test(el) {
    console.log('ws_test', el)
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

  return {
    ws_start: ws_start,
    ws_test: ws_test
  }
}
/*
function add_wifi(data) {
  this.event.preventDefault();
  var networks = document.querySelectorAll('[name=network]');
  for (var i = 0; i < networks.length; i++) {
    var network = networks[i];
    if (network.value == data.ssid) {
      showAlert("SSID already listed");
      return;
    }
    if (network.value.trim().length == 0) {
      network.value = data.ssid;
      network.onchange();
      return;
    }
  }
}
*/