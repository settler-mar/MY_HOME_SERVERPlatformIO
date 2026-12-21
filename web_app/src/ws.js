class WS {
  static instance;

  constructor() {
    this.ws = null;
    this.timer = null;
    this.animationEnd = 'webkitAnimationEnd mozAnimationEnd MSAnimationEnd oanimationend animationend';
    this.error = 0
    this.values = {}
    this.listeners = new Set()
    this.session = 0
    this.received = Object.create(null)
    this.subscribers = {}
    this.pending = {}
  }

  static getInstance() {
    if (!WS.instance) {
      WS.instance = new WS();
    }
    return WS.instance;
  }

  set_value(key, value) {
    this.values[key] = value;
  }

  start() {
    this.session++;
    this.onTrace?.(null);
    this.received = Object.create(null);
    if (this.ws) {
      this.ws.close();
      this.ws.onclose = function () { };
      this.ws.onopen = function () { };
      this.ws.onerror = function () { };
      this.ws.onmessage = function () { };
      if (this.ws.terminate) ws.terminate()
      console.log('kill ws')
    }
    this.ws = process.env.NODE_ENV === 'development'
      ? require('./dev/device').openSocket()
      : new WebSocket('ws://' + location.hostname + ':81');
    //this.timer=setInterval(ws_start,2000);

    this.ws.onopen = function () {
      console.log('WebSocket Connect');
      ws.error = 0;
      clearTimeout(ws.timer);
      clearInterval(ws.timer);
      ws.timer = null;
      ws.onConnection?.(true);
      const pending = Object.entries(ws.pending);
      ws.pending = {};
      for (const [addr, val] of pending) {
        try {
          if (ws.ws && ws.ws.readyState === WebSocket.OPEN)
            ws.ws.send(addr + '#' + val);
        } catch (error) {
          ws.pending[addr] = val;
        }
      }
    };

    this.ws.onerror = function (error) {
      console.log('WebSocket Error ', error);
      ws.error++
      if (ws.error > 600) ws.error = 600
      clearTimeout(ws.timer);
      clearInterval(ws.timer);
      ws.timer = null;
      if (ws.ws) ws.ws.close();
      //this.timer=setInterval(ws_start,1000+ws.error*100);
    };

    this.ws.onclose = function () {
      console.log('WebSocket connection closed');
      ws.received = Object.create(null);
      ws.onTrace?.(null);
      ws.onConnection?.(false);
      ws.error++
      if (ws.ws) ws.ws.close();
      if (ws.error > 600) ws.error = 600
      clearTimeout(ws.timer);
      clearInterval(ws.timer);
      ws.timer = null;
      if (!ws.timer) {
        const delay = Math.min(5000, 500 + ws.error * 250);
        ws.timer = setTimeout(function () {
          ws.timer = null;
          ws.start();
        }, delay);
      }
    };

    this.ws.onmessage = function (e) {
      if (typeof e.data === 'string' && e.data.startsWith('!rs {')) {
        ws.onTrace?.(e.data.slice(4));
        return;
      }
      console.log('Server: ', e.data);
      var t = e.data.split('#');
      var command = t.shift();
      t = t.join('#');
      var val = parseFloat(t);
      if (!isFinite(t) || isNaN(val)) {
        val = t;
      }

      ws.error = 0
      /*
            if (command == "console") {
              let console_ = document.getElementById('console');
              if (!document.getElementById('console')) {
                let console_wrap = document.createElement('div');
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
              }
      
              function tz(v, n) {
                v += "";
                if (v.length < 2) v = "0" + v;
                if (n == 3 && v.length < 3) v = "0" + v;
                return v;
              }
      
              let d = new Date();
              let ts = d.getHours() + ":" + tz(d.getMinutes()) + ":" + tz(d.getSeconds()) + "." + tz(d.getMilliseconds(), 3)
              let console_li = document.createElement('div');
              console_li.innerHTML = '<span>' + ts + '</span>' + val;
              //console_.appendChild(console_li);
              console_.insertBefore(console_li, console_.firstChild)
              return;
            }
      */
      ws.received[command] = Date.now();
      ws.values[command] = val
      for (const listener of ws.listeners) listener(command, val, ws.received[command], ws.session);
      ws.send_to_subscribers(command, val)
      /*var els = document.querySelectorAll('[update="' + command + '"]');
      for (var i = 0; i < els.length; i++) {
        let el = els[i];
        let el_type = el.getAttribute('type') || '';
        if (el.tagName == "SPAN") {
          if (el.classList.contains('progressbar')) {
            let min = el.getAttribute('min');
            let max = el.getAttribute('max');
            let v = 100 * (val - min) / (max - min);
            if (v < 0) v = 0;
            if (v > 100) v = 100;
            if (el.children[0].classList.value == 'ctrl') {
              el.children[1].style.width = v.toFixed(2) + "%";
            } else {
              el.children[0].style.width = v.toFixed(2) + "%";
            }
          } else if (el.classList.contains('flash')) {
            let span = document.createElement('span');
            function removeEl() {
              this.remove();
            }
            span.addEventListener(animationEnd, removeEl, false);
            el.append(span);
          } else if (el.classList.contains('color_box')) {
            el.style.background = colFromNum(val)
          } else if (el_type == 'persent') {
            let min = el.getAttribute('min');
            let max = el.getAttribute('max');
            v = 100 * (val - min) / (max - min);
            if (v < 0) v = 0;
            if (v > 100) v = 100;
            el.innerText = v.toFixed(el.getAttribute('fixed') || 0);
          } else if (el_type == 'height' || el_type == 'width') {
            let min = el.getAttribute('min');
            let max = el.getAttribute('max');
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
      }*/
    }
  }

  test(e) {
    let el = e.target || e;
    if (!ws) return;
    let par = false;
    let val = null;
    let addr = null;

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

  unsubscribe() {
    this.subscribers = {}
  }

  subscribe(addr, callback) {
    if (!this.subscribers[addr]) this.subscribers[addr] = []
    this.subscribers[addr].push(callback)
  }

  send_to_subscribers(addr, val) {
    if (!this.subscribers[addr]) return
    for (let callback of this.subscribers[addr]) {
      callback(val)
    }
  }

  send(addr, val) {
    let str = addr + "#" + val;
    if (!ws.ws || ws.ws.readyState !== WebSocket.OPEN) {
      // Keep the latest requested state for each output while reconnecting.
      ws.pending[addr] = String(val);
      return false;
    }
    try {
      ws.ws.send(str);
      return true;
    } catch (error) {
      ws.pending[addr] = String(val);
      return false;
    }
  }
}

const ws = WS.getInstance();
export default ws;
