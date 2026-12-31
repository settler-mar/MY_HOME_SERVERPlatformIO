import { getPost } from './ajax.js'
import { render_blk } from './randers/index.js'
import { render_sub } from './randers/sub_menu.js'
import ws from './ws.js';
import { renderDashboard } from './randers/dashboard.js';
import { hasDraft } from './utils.js';

class SPA {
  static instance = null;
  static getInstance() {
    if (!SPA.instance) {
      SPA.instance = new SPA();
      ws.start();
    }
    return SPA.instance;
  }

  constructor() {
    this.all_section = false;
    this.def = false;
    this.wrapper = false;
    this.nav = false;
    this.nav_url_last = false;
    this.page_request = 0;
    this.custom_function = {};
    this.fn = {};
    this.base_url = '/';
    this.base_types = {}
  }

  init(params) {
    this.base_url = '/';
    if (params) {
      if (params.nav) {
        this.nav = params.nav.parant;
        this.set_menu([]);
        this.set_menu(params.nav.url)
      }
      if (params.custom_function) {
        this.custom_function = params.custom_function;
      }
      if (!params.custom_function ||
        !params.custom_function.base_url ||
        typeof (params.custom_function.base_url) == "undefined") {
        this.base_url = "/";
      } else {
        this.base_url = params.custom_function.base_url;
        if (this.base_url[this.base_url.length - 1] != '/') {
          this.base_url += '/';
        }
      }
    }

    this.all_section = document.querySelectorAll('section');
    this.def = document.querySelectorAll('section[default]')[0];
    this.def = "#" + this.def.id;
    this.wrapper = document.querySelectorAll('.wrapper')[0];

    window.addEventListener("hashchange", this.onhashchange);
    window.addEventListener('beforeunload', event => {
      if (!hasDraft(this.wrapper)) return;
      event.preventDefault();
      event.returnValue = '';
    });
    window.setTimeout(this.onhashchange);

    getPost('base_types', '', function (data) {
      this.base_types = JSON.parse(data)
    }.bind(this), 'GET')
  }

  dashboardLinks() {
    const dashboard = document.querySelector('#main .dashboard');
    if (!dashboard) return;
    for (const [selector, hash, title] of [
      ['.dash-status', '#system', 'System'],
      ['.dash-tabs', '#diagrams', 'Схема']
    ]) {
      const row = dashboard.querySelector(selector);
      row.querySelector('a')?.remove();
      if (document.querySelector(this.nav + ' a[href="' + hash + '"]')) {
        const link = document.createElement('a');
        link.href = hash;
        link.textContent = title;
        row.append(link);
      }
    }
  }

  set_menu(data) {
    if (typeof (data) == "object") {
      let diagrams = false;
      function generate_menu_level(data) {
        let html = '';
        for (let i = 0; i < data.length; i++) {
          const url = data[i].url;
          if (/^\/?#rewriter-\d+$/.test(url)) diagrams = true;
          if (/^\/?#(status|system|signals|diagrams)$/.test(url)) continue;
          html += "<li><a href='" + data[i].url + "'>" + data[i].title + "</a>"
          if (data[i]['items']) {
            html += "<ul>" + generate_menu_level(data[i]['items']) + "</ul>"
          }
          html += "</li>"
        }
        return html
      }

      document.querySelectorAll(this.nav)[0].innerHTML = generate_menu_level(data) +
        '<li><a href="#system">System</a></li>' +
        '<li><a href="#signals">Сигналы</a></li>' +
        (diagrams ? '<li><a href="#diagrams">Схемы ReSender</a></li>' : '');
      this.dashboardLinks();
      return;
    }

    if (data && data != undefined && this.nav_url_last != data) {
      this.nav_url_last = data
      getPost(data, '', function (data) {
        data = JSON.parse(data)
        this.set_menu(data)
      }.bind(this), 'GET')
    }
  }

  // Preserve the visible block and its offset on a same-route refresh.
  keepScroll(content) {
    if (!content || !window.scrollY) return;
    const blocks = [...content.children];
    const index = blocks.findIndex(el => el.getBoundingClientRect().bottom > 0);
    const offset = index < 0 ? 0 : blocks[index].getBoundingClientRect().top;
    const y = window.scrollY;
    const style = this.wrapper.style;
    const previous = style.minHeight;
    style.minHeight = this.wrapper.offsetHeight + 'px';
    let observer, frame, timer;
    const events = ['wheel', 'touchstart', 'pointerdown', 'keydown'];
    const stop = () => {
      observer?.disconnect();
      cancelAnimationFrame(frame);
      clearTimeout(timer);
      style.minHeight = previous;
      events.forEach(name => window.removeEventListener(name, stop, true));
      this.cancelScroll = null;
    };
    this.cancelScroll = stop;
    events.forEach(name => window.addEventListener(name, stop, {capture:true, passive:true}));
    timer = setTimeout(stop, 10000);
    return next => {
      if (this.cancelScroll !== stop) return;
      style.minHeight = previous;
      const restore = () => {
        const block = next.children[index];
        window.scrollTo(0, block ? window.scrollY + block.getBoundingClientRect().top - offset : y);
        if (!next.querySelector('tbody.loading')) stop();
      };
      // Tables load after the form. Restore again when their rows arrive.
      observer = new MutationObserver(() => {
        cancelAnimationFrame(frame);
        frame = requestAnimationFrame(restore);
      });
      observer.observe(next, {subtree:true, childList:true, attributes:true, attributeFilter:['class']});
      frame = requestAnimationFrame(restore);
    };
  }

  show(pageName, param, refresh = false) {
    if (this.stopPage) {
      if (this.stopPage() === false) return false;
      this.stopPage = null;
    }
    this.cancelScroll?.();
    const restore = refresh && !['system','signals','diagrams','main'].includes(pageName) && this.keepScroll(document.getElementById(pageName)?.querySelector('.content'));
    const request = ++this.page_request;
    ws.unsubscribe()
    this.all_section = document.querySelectorAll('section');
    this.all_section.forEach(function (el) {
      el.classList.remove("show");
      let content = el.getElementsByClassName('content')
      if (content.length > 0) {
        content[0].innerHTML = "";
      }
    })

    let this_page = document.getElementById(pageName);
    if (!this_page) {
      this_page = document.createElement('section');
      this_page.id = pageName;
      const h2 = document.createElement('h2');
      const bg = document.createElement('span');
      bg.className = 'bg';
      const txt = document.createElement('span');
      txt.className = 'text';
      txt.innerText = pageName;
      h2.appendChild(bg);
      h2.appendChild(txt);
      const content = document.createElement('div');
      content.className = 'content';
      this_page.appendChild(h2);
      this_page.appendChild(content);
      this.wrapper.appendChild(this_page);

      this.all_section = document.querySelectorAll('section');
    }
    let this_content = this_page.getElementsByClassName('content')[0];
    if (!this_content) {
      this_content = document.createElement('div');
      this_content.className = 'content';
      this_page.appendChild(this_content);
    }

    function addContent(parent, content) {
      if (typeof (content) == "string") {
        parent.append(content);
        return;
      }
      if (Array.isArray(content)) {
        for (let i = 0; i < content.length; i++) {
          addContent(parent, content[i])
        }
        return;
      }
      if (typeof (content) == "object") {
        parent.appendChild(content)
        return;
      }
    }

    const render = (data, values, url) => {
      addContent(this_content, render_blk.bind(this)(pageName, data, values, url));
      if (restore) restore(this_content);
    };

    if (pageName === 'system') {
      this_page.querySelector('h2 .text').textContent = 'Система';
      this_page.classList.add('show');
      this_content.textContent = 'Загрузка…';
      import(/* webpackChunkName: "system" */ './randers/system.js')
        .then(module => {
          if (request === this.page_request) this.stopPage = module.renderSystem(this_content);
        })
        .catch(() => {
          if (request === this.page_request) this_content.textContent = 'Не удалось загрузить страницу.';
        });
      return;
    }

    if (pageName === 'signals' || pageName === 'diagrams') {
      const diagrams = pageName === 'diagrams';
      this_page.querySelector('h2 .text').textContent = diagrams ? 'Схемы ReSender' : 'Сигналы';
      this_page.classList.add('show');
      this_content.textContent = 'Загрузка…';
      const current = () => request === this.page_request;
      import(/* webpackChunkName: "signals" */ './randers/signals.js')
        .then(module => {
          if (current()) this.stopPage = module.renderSignals(this_content, current, diagrams);
        })
        .catch(() => {
          if (current()) this_content.textContent = 'Не удалось загрузить страницу.';
        });
      return;
    }

    getPost('pages/' + pageName + '.json', '', function (data) {
      if (request !== this.page_request) return;
      data = JSON.parse(data)
      if (data.title) {
        var this_page_title = this_page.querySelectorAll('h2 .text')[0]
        this_page_title.innerHTML = data.title
      }

      if (data.className) {
        if (this_content.className.indexOf(data.className) < 0) {
          this_content.className += " " + data.className;
        }
      }

      this_page.classList.add("show");

      if (data.nav && data.nav != undefined) {
        this.set_menu(data.nav)
      }

      if (data['sub-menu']) {
        getPost(data['sub-menu'], '', function (json) {
          if (request !== this.page_request) return;
          json = JSON.parse(json)
          render_sub.bind(this)(this_page, json)
        }.bind(this), 'GET')
      }

      if (data.info && this_page.getElementsByClassName('info_blk').length == 0) {
        var info_blk = document.createElement('div')
        info_blk.classList.add('info_blk')
        info_blk.innerHTML = typeof (data.info) == "string" ? data.info : data.info.join('<br>');
        this_content.parentNode.insertBefore(info_blk, this_content);
      }
      this_content.innerHTML = "";
      if (data.url) {
        let url = data.url;
        if (param && param != undefined) url += '?' + param;
        if (pageName === 'main' && data.type === 'grid') {
          this_page.querySelector('h2 .text').textContent = 'Главная';
          this.stopPage = renderDashboard(this_content, data, url);
          this.dashboardLinks();
          return;
        }
        const signalForm = process.env.NODE_ENV !== 'development' && (data.ports ||
          /^\/rewriter-\d+/.test(data.url) || ['/floor_heating','/boiler_ctrl','/my_home_link','/clock'].includes(data.url));
        const retrySignals = (status, response) => {
          if (request !== this.page_request) return;
          const retry = document.createElement('button');
          retry.textContent = 'Reload signals';
          retry.onclick = () => this.onhashchange();
          if (status === 409) {
            try {
              const reason = JSON.parse(response).err;
              if (typeof reason === 'string' && reason) {
                const message = document.createElement('p');
                message.textContent = reason;
                this_content.replaceChildren(message, retry);
                return;
              }
            } catch { /* Keep the ordinary retry for invalid responses. */ }
          }
          this_content.replaceChildren(retry);
        };
        getPost(url, '', function (json) {
          if (request !== this.page_request) return;
          if (process.env.NODE_ENV === 'development' && data.ports) {
            return require('./dev/device').formValues(data, JSON.parse(json)).then(values => {
              if (request === this.page_request)
                render(data, values, url)
            })
          }
          if (signalForm) {
            const { prepareSignals, formPorts, ruleContext } = require('./form-ports.mjs');
            let values, needsPorts;
            try {
              values = JSON.parse(json);
              needsPorts = prepareSignals(data,values,this.base_types);
            } catch {
              return retrySignals();
            }
            if (needsPorts) {
              const read = path => new Promise((resolve, reject) => {
                getPost(path, '', text => {
                  try { resolve(JSON.parse(text)); } catch (error) { reject(error); }
                }, 'GET', (status, response) => reject({status, response}));
              });
              return formPorts(read, location.host, ws, ruleContext(data.url,values), values)
                .then(ports => {
                  if (request !== this.page_request) return;
                  values.ports = ports;
                  render(data, values, url);
                }).catch(error => retrySignals(error?.status, error?.response));
            }
          }
          render(data, JSON.parse(json), url)
        }.bind(this),
          'GET', signalForm ? retrySignals : undefined)
      } else {
        const url = '/' + pageName;
        render(data, {}, url)
      }
    }.bind(this), "GET")
  }

  onhashchange() {
    const raw = location.hash;
    const previous = spa_page.activeHash;
    const cancel = () => history.replaceState(history.state, '', location.pathname + location.search + (previous || ''));
    if (previous !== undefined && hasDraft(spa_page.wrapper) &&
        !confirm('Есть несохранённые изменения. Отменить их и продолжить?')) {
      cancel();
      return;
    }
    var hash = raw;
    if (process.env.NODE_ENV === 'development' && hash === '#settings') {
      location.replace('#main');
      return;
    }
    if (!hash || hash == "#" || hash == "#/") hash = spa_page.def;

    var re = /#([-_0-9A-Za-z]+)(\:(.+))?/;
    var match = re.exec(hash);
    if (!match) {
      hash = spa_page.def;
      match = re.exec(hash);
    }
    // Старые ссылки на статус должны работать без /pages/status.json.
    hash = match[1] === 'status' ? 'system' : match[1];
    var param = match[3];
    if (spa_page.show(hash, param, raw === previous) === false) {
      cancel();
      return;
    }
    spa_page.activeHash = raw;
  }
}

const spa_page = SPA.getInstance();
export default spa_page;
