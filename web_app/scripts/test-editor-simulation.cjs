// Run from web_app with Node 18 and jsdom. Bundle the development UI outside dist.
const assert = require('node:assert/strict');
const { mkdtempSync, readFileSync, rmSync } = require('node:fs');
const { tmpdir } = require('node:os');
const path = require('node:path');
const { JSDOM, ResourceLoader } = require('jsdom');
const webpack = require('webpack');
const config = require('../webpack.config');
const output = mkdtempSync(path.join(tmpdir(), 'my-home-simulation-'));
const origin = 'http://127.0.0.1:8080';
const errors = [];
const requests = [];
const files = ['/base_types','/nav.json','/values','/rewriter-0'];

class Assets extends ResourceLoader {
  fetch(url) {
    const target = new URL(url);
    assert.equal(target.origin, origin);
    assert.match(target.pathname, /^\/(main\.js|style\.css|signals\.chunk\.js|editor\.chunk\.js)$/);
    return Promise.resolve(readFileSync(path.join(output, target.pathname)));
  }
}

async function test() {
  await new Promise((resolve, reject) => webpack({
    ...config, context: path.resolve(__dirname,'..'), mode: 'development', devtool: false, output: { ...config.output, path: output }
  }, (err, stats) => {
    if (err) reject(err);
    else if (stats.hasErrors()) reject(Error(stats.toString('errors-only')));
    else resolve();
  }));
  const { window } = new JSDOM(readFileSync(path.join(__dirname,'../public/index.html')), {
    url: origin + '/#diagrams', runScripts: 'dangerously', resources: new Assets(),
    beforeParse(w) {
      w.structuredClone = structuredClone;
      w.addEventListener('error', e => errors.push(e.message));
      w.HTMLElement.prototype.scrollIntoView = () => {};
      w.WebSocket = class { static CONNECTING = 0; static OPEN = 1; static CLOSED = 3;
        constructor() { errors.push('Real WebSocket'); throw Error('Real WebSocket'); } };
      w.XMLHttpRequest = class { constructor() { errors.push('Real HTTP'); throw Error('Real HTTP'); } };
      w.fetch = async (url, opts) => {
        const target = new URL(url);
        if (target.origin !== origin || !files.includes(target.pathname) || opts.redirect !== 'error') {
          errors.push('Unexpected request');
          throw Error('Unexpected request');
        }
        requests.push(target.pathname);
        return new Response(readFileSync(path.join(__dirname,'../public',target.pathname)));
      };
    }
  });
  const doc = window.document;
  const find = selector => doc.querySelector(selector);
  const buttons = text => [...doc.querySelectorAll('button')].find(b => b.textContent.trim() === text);
  const click = text => { assert.ok(buttons(text), text); buttons(text).click(); };
  const count = () => doc.querySelectorAll('.processor').length;
  const log = () => find('.simulation pre:last-child').textContent;
  async function wait(fn) {
    for (let i = 0; i < 160; i++) {
      if (fn()) return;
      await new Promise(resolve => setTimeout(resolve, 15));
    }
    assert.fail(fn + ' ' + errors.join(',') + ' ' + find('#diagrams')?.textContent.slice(0, 650));
  }
  try {
    await wait(() => buttons('Схема') && find('article.diagram'));
    const device = find('.simulation details select');
    device.selectedIndex = 1;
    device.dispatchEvent(new window.Event('change'));
    await wait(() => doc.querySelectorAll('article.diagram').length === 2);
    click('Схема');
    const reads = requests.length;
    click('Добавить блок');
    await wait(() => buttons('+ Импульс'));
    assert.ok(find('aside select').disabled && find('aside button').disabled);
    click('+ Импульс');
    assert.equal(count(), 3);
    assert.ok(!find('#diagrams').textContent.includes('Правил 2 из 2'));
    assert.match(find('.automation-editor > output').textContent, /Правил на схеме · 3/);
    for (const [key, value] of [['mode','lheat'],['addr_out','lgpio.8'],['interval_ms','100']]) {
      const field = find('.inspector [name=' + key + ']');
      field.value = value;
      field.dispatchEvent(new window.Event('input', { bubbles: true }));
    }
    click('Применить к копии');
    click('Проверить');
    click('Записать на стенде');
    await wait(() => find('.automation-editor > output').textContent.includes('Сохранено'));
    for (let i = 0; i < 6; i++) click('Шаг');
    const actual = log();
    assert.match(actual, /500  lgpio.8  255/);
    assert.match(actual, /600  lgpio.8  0/);
    assert.match(actual, /1000  lgpio.4  255/);
    assert.match(actual, /2000  lgpio.4  0/);
    click('Сброс');
    for (let i = 0; i < 6; i++) click('Шаг');
    assert.equal(log(), actual);
    click('Проверить');
    click('Вернуть предыдущую копию');
    await wait(() => count() === 2);
    for (let i = 0; i < 5; i++) click('Шаг');
    assert.equal(log(), '2000  lgpio.4  0\n2000  lheat  0\n1000  lgpio.4  255\n500  lheat  255');
    assert.equal(requests.length, reads);
    click('Завершить');
    await wait(() => count() === 2 && !find('.automation-editor'));
    assert.equal(find('aside select').disabled, false);
    assert.equal(doc.querySelectorAll('.simulation').length, 1);
    assert.equal(window.sessionStorage.getItem('my-home.dev.rewriter-0'), null);
    assert.deepEqual(errors, []);
    console.log('Editor + simulator OK: thermostat, pulse, deterministic replay, rollback, isolated transport');
  } finally {
    find('.automation-editor')?.dispatchEvent(new window.Event('close'));
    window.close();
  }
}
test().catch(error => { console.error(error); process.exitCode = 1; })
  .finally(() => rmSync(output, { recursive: true, force: true }));
