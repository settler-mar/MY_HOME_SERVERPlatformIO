// Run after npm run build with Node 18+ and jsdom. No network access.
const assert = require('node:assert/strict');
const { readFileSync } = require('node:fs');
const { JSDOM, ResourceLoader } = require('jsdom');
const read = path => readFileSync(__dirname + '/../' + path);
const requests = [];
const writes = [];
let failure = '';
class Assets extends ResourceLoader {
  fetch(url) {
    const { pathname } = new URL(url);
    assert.ok(['/main.js', '/signals.chunk.js', '/ha_discovery.chunk.js', '/style.css'].includes(pathname));
    return Promise.resolve(read('dist' + pathname));
  }
}
const dom = new JSDOM(read('public/index.html'), {
  url: 'http://localhost/#signals', runScripts: 'dangerously', resources: new Assets(),
  beforeParse(window) {
    window.HTMLElement.prototype.scrollIntoView = () => {};
    window.WebSocket = class { send(data) { writes.push(data); } };
    window.XMLHttpRequest = class {
      open(method, path) { this.method = method; this.path = path; }
      setRequestHeader() {}
      send(body) {
        const path = this.path;
        if (this.method !== 'GET' || body) writes.push(path);
        requests.push(path);
        const status = path === failure ? 503 : 200;
        const text = status !== 200 ? '' : path === '/status' ? '{"mqtt":"disabled"}' :
          read('public' + path).toString();
        let responseText = text;
        if (failure === 'broken rule' && path === '/rewriter-0') {
          const block = JSON.parse(text);
          block.mode_param[1] = '{';
          responseText = JSON.stringify(block);
        }
        window.setTimeout(() => {
          Object.assign(this, { readyState: 4, status, responseText });
          this.onreadystatechange();
        }, 0);
      }
    };
  }
});
const { window } = dom;
const find = selector => window.document.querySelector(selector);
const all = selector => Array.from(window.document.querySelectorAll(selector));
async function until(condition) {
  for (let i = 0; i < 200; i++) {
    if (condition()) return;
    await new Promise(resolve => setTimeout(resolve, 10));
  }
  throw Error('Timeout: ' + condition + ' ' + find('section.show .content')?.textContent.slice(0, 150));
}
async function run() {
  await until(() => find('#signals article'));
  assert.equal(all('#menu a[href="#signals"]').length, 1);
  const input = find('#signals input');
  function search(value) {
    input.value = value;
    input.dispatchEvent(new window.Event('input'));
  }
  search('Voltage');
  for (const address of ['ltac.1.v', 'ltac.2.v']) assert.ok(all('article b').some(el => el.textContent === address));
  search('lanalog-34');
  all('article button').find(el => el.textContent === 'lrewriter-0-11:id=0').click();
  assert.equal(all('article').length, 1);
  assert.ok(find('article').textContent.includes('ltds_in'));
  assert.match(find('.catalog p').textContent, /MQTT отключён/);
  failure = 'broken rule';
  find('.tools button').click();
  await until(() => find('.catalog p').textContent.includes('ошибка в правиле 1'));
  assert.ok(find('.results').textContent.includes('rewriter-0-12:id=2 · temp_addr'));
  assert.ok(!find('.results').textContent.includes('rewriter-0-12:id=1 · temp_addr'));
  failure = '/rewriter-0';
  find('.tools button').click();
  await until(() => find('.catalog p').textContent.includes('503'));
  assert.ok(find('article'));
  failure = '/values';
  find('.tools button').click();
  await until(() => find('.catalog p').textContent.includes('/values'));
  assert.equal(all('article').length, 0);
  failure = '';
  find('.tools button').click();
  await until(() => find('article'));
  window.location.hash = 'ha_discovery';
  await until(() => find('#ha_discovery .pub-row') && requests.at(-1) === '/values');
  assert.equal(all('#signals article').length, 0);
  const publications = JSON.parse(read('public/ha_discovery')).publications;
  for (const pub of publications)
    assert.ok(all('.pub-row input, .pub-row select').some(el => el.value === pub.code), pub.code);
  find('#menu a[href="#signals"]').click();
  await until(() => find('#signals article'));
  assert.equal(all('#signals .catalog').length, 1);
  assert.deepEqual(writes, []);
  assert.ok(requests.every(path => ['/nav.json', '/base_types', '/status', '/values', '/rewriter-0',
    '/pages/ha_discovery.json', '/nav_config.json', '/ha_discovery'].includes(path)));
  console.log('Catalog and HA Discovery passed:', requests.length, 'GET, no writes');
}
run().catch(error => { console.error(error); process.exitCode = 1; }).finally(() => window.close());
