import { getPost } from './ajax.js'
import { render_blk } from './randers/index.js'
import { render_sub } from './randers/sub_menu.js'
import ws from './ws.js';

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
    this.costume_function = {};
    this.fn = {};
    this.base_url = '/';
    this.base_types = {}
  }

  init(params) {
    this.base_url = '/';
    if (params) {
      if (params.nav) {
        this.nav = params.nav.parant;
        this.set_menu(params.nav.url)
      }
      if (params.costume_function) {
        this.costume_function = params.costume_function;
      }
      if (!params.costume_function ||
        !params.costume_function.base_url ||
        typeof (params.costume_function.base_url) == "undefined") {
        this.base_url = "/";
      } else {
        this.base_url = params.costume_function.base_url;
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
    window.setTimeout(this.onhashchange);

    getPost('base_types', '', function (data) {
      this.base_types = JSON.parse(data)
    }.bind(this), 'GET')
  }

  set_menu(data) {
    if (typeof (data) == "object") {
      function generate_menu_level(data) {
        let html = '';
        for (let i = 0; i < data.length; i++) {
          html += "<li><a href='" + data[i].url + "'>" + data[i].title + "</a>"
          if (data[i]['items']) {
            html += "<ul>" + generate_menu_level(data[i]['items']) + "</ul>"
          }
          html += "</li>"
        }
        return html
      }

      document.querySelectorAll(this.nav)[0].innerHTML = generate_menu_level(data)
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

  show(pageName, param) {
    ws.unsubscribe()
    this.all_section = document.querySelectorAll('section');
    this.all_section.forEach(function (el) {
      el.classList.remove("show");
      let content = el.getElementsByClassName('content')
      content[0].innerHTML = "";
    })

    let this_page = document.getElementById(pageName);
    if (!this_page) {
      this_page = '<section id="' + pageName + '"><h2><span class="bg"></span><span class="text">' + pageName + '</span></h2><div class="content"></div></section>';
      this.wrapper.innerHTML += this_page
      this_page = document.getElementById(pageName);

      this.all_section = document.querySelectorAll('section');
    }
    let this_content = this_page.getElementsByClassName('content')[0];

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

    getPost('pages/' + pageName + '.json', '', function (data) {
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
        getPost(url, '', function (json) {
          addContent(this_content, render_blk.bind(this)(pageName, data, JSON.parse(json), url))
        }.bind(this),
          'GET')
      } else {
        url = '/' + pageName;
        addContent(this_content, render_blk.bind(this)(pageName, data, {}, url))
      }
    }.bind(this), "GET")
  }

  onhashchange() {
    var hash = location.hash || spa_page.def;
    if (hash.length < 2) hash = spa_page.def;

    var re = /#([-0-9A-Za-z]+)(\:(.+))?/;
    var match = re.exec(hash);
    hash = match[1];
    var param = match[3];
    spa_page.show(hash, param);
  }
}

const spa_page = SPA.getInstance();
export default spa_page;