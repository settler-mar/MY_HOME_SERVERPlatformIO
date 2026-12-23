// Exercise the production SPA and the firmware's OpenTherm form without a device.
const assert = require('node:assert/strict');
const { readFileSync } = require('node:fs');
const { JSDOM, ResourceLoader } = require('jsdom');
const read = file => readFileSync(__dirname + '/../' + file);
class Assets extends ResourceLoader {
  fetch(url) {
    const path = new URL(url).pathname;
    if (path === '/main.js' || path === '/style.css') return Promise.resolve(read('dist' + path));
    return null;
  }
}
async function check(width, stats) {
  const requests = [], errors = [];
  const { window } = new JSDOM(read('public/index.html'), {
    url: 'http://localhost/#opentherm', runScripts: 'dangerously', resources: new Assets(),
    beforeParse(w) {
      w.innerWidth = width;
      w.addEventListener('error', e => errors.push(e.message));
      w.WebSocket = class { static OPEN = 1; readyState = 1; send() { assert.fail('Unexpected WS write'); } };
      w.XMLHttpRequest = class {
        open(method, path) { this.method = method; this.path = path; }
        setRequestHeader() {}
        send(body) {
          requests.push([this.method, this.path, body]);
          let data = {};
          if (this.path === '/nav.json') data = [];
          if (this.path === '/pages/opentherm.json') data = JSON.parse(read('../data/pages_base/opentherm.json'));
          if (this.path === '/opentherm') data = { dhw_enable: '1', supply_set: '45', burner_stats: stats };
          Object.assign(this, {readyState: 4, status: 200, responseText: JSON.stringify(data)});
          this.onreadystatechange();
        }
      };
    }
  });
  try {
    const doc = window.document;
    for (let i = 0; i < 100 && !doc.querySelector('[name=supply_set]'); i++)
      await new Promise(resolve => setTimeout(resolve, 10));
    assert.deepEqual(errors, []);
    assert.equal(doc.querySelector('[name=supply_set]').value, '45');
    const block = doc.querySelector('#opentherm .system-panel');
    if (stats?.observed_starts === 2) {
      assert.ok(block);
      assert.match(block.textContent, /Пуски2/);
      assert.match(block.textContent, /Средний цикл3 мин 00 с/);
      assert.match(block.textContent, /0 %/);
      assert.equal(block.querySelector('input,select,button,img'), null);
    } else if (stats?.observed_starts === 0) {
      assert.match(block.textContent, /Нет свежего статуса/);
      assert.match(block.textContent, /Средний цикл—/);
      assert.match(block.textContent, /Пуски0/);
    } else assert.equal(block, null);
    assert.deepEqual(requests.filter(x => x[1] === '/opentherm').map(x => x[0]), ['GET']);
    assert.ok(requests.every(x => !x[2]));
  } finally { window.close(); }
}
(async () => {
  for (const width of [360, 1280]) {
    await check(width);
    await check(width, {});
    await check(width, {status_fresh:0,observed_starts:0,observed_cycles:0,short_cycles:0,incomplete:0,observed_s:0});
    await check(width, {status_fresh:1,observed_starts:2,observed_cycles:1,short_cycles:0,incomplete:1,
      observed_s:180,avg_s:180,min_modulation:0,max_modulation:55,last_s:'<img src=x>'});
  }
  console.log('OpenTherm SPA: legacy, stale, zero, complete, read-only and invalid fields passed');
})().catch(e => {console.error(e); process.exitCode = 1;});
