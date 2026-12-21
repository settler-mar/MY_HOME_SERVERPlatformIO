// Node 18+ and jsdom. Use the real canvas and a local event source.
const assert = require('node:assert/strict');
const { readFileSync } = require('node:fs');
const { JSDOM } = require('jsdom');

async function run() {
  const { layout } = await import('../src/layout.mjs');
  const { window } = new JSDOM('<main></main>', { runScripts: 'outside-only' });
  const parent = window.document.querySelector('main');
  const find = selector => parent.querySelector(selector);
  const click = label => [...parent.querySelectorAll('button')].find(el => el.textContent === label).click();
  let now = 100000, tick, emit, stops = 0;
  window.Date.now = () => now;
  window.setInterval = callback => { assert.equal(tick, undefined); tick = callback; return 1; };
  window.clearInterval = id => { assert.equal(id, 1); tick = undefined; };
  window.layout = layout;
  window.ws = { ws: { readyState: 1 }, values: { a: 0 }, received: { a: now } };
  window.observe = (id, callback) => {
    assert.equal(id, 'rule1');
    emit = data => callback({ state: 'active', event: { id, time: now, input: '0', checks: [], ...data } });
    return () => { stops++; };
  };
  const source = name => readFileSync(__dirname + '/../src/randers/' + name + '.js', 'utf8')
    .replace(/^import .*$/gm, '').replace('export function', 'function');
  window.eval(source('observation') + '\n' + source('canvas'));
  const rules = ['rule1', 'rule2'].map(id => ({
    id, title: id, inputs: ['la', 'ma'], outputs: ['lb'], feedback: []
  }));
  const routes = rules.map(rule => ({ id: rule.id, edges: [['la', 'lb']], outputs: new Set(rule.outputs) }));
  window.renderCanvas(parent, rules, new Map(), routes, rules, '', {}, () => {});
  const trace = () => find('.trace-event').textContent;
  const position = find('.world').style.transform;
  click('Наблюдение');
  assert.match(find('[data-port=la]').textContent, /→ 0/);
  assert.match(find('[data-port=ma]').textContent, /нет данных/);
  find('.processor').click();
  assert.match(trace(), /Причина неизвестна/);
  assert.match(find('.port-values').textContent, /Несколько правил/);
  assert.equal(emit, undefined);
  click('Трассировка · 30 с');
  emit({ result: 'input', expected: '1' });
  assert.match(trace(), /Ожидалось 1/);
  emit({ result: 'blocked', checks: [[0, '>', 0, false]] });
  assert.match(trace(), /0 > 0 · нет · Блокировка/);
  emit({ result: 'unknown', checks: [[null, '=', 0, true]] });
  assert.match(trace(), /нет данных · Причина неизвестна/);
  emit({ result: 'delay', checks: [[1, '>', 0, true]], delay: 25, address: 'lb', value: '0' });
  now += 24;
  tick();
  assert.match(trace(), /1 > 0 · да .*lb = 0 .*1 мс/);
  for (let i = 0; i < 2; i++) {
    now++;
    tick();
    assert.match(trace(), /Отправка неизвестна/);
  }
  emit({ result: 'sent', address: 'lb', value: '<img>' });
  assert.match(trace(), /Исполнение не подтверждено/);
  assert.equal(find('img'), null);
  now += 30000;
  tick();
  assert.match(find('[data-port=la]').textContent, /устарело/);
  window.ws.ws.readyState = 3;
  tick();
  assert.match(find('.port-values').textContent, /нет связи/);
  window.ws.ws = { readyState: 1 };
  window.ws.received = {};
  tick();
  assert.match(find('[data-port=la]').textContent, /нет данных/);
  assert.equal(find('.world').style.transform, position);
  find('[data-node="r:rule2"]').click();
  assert.equal(stops, 1);
  assert.match(trace(), /Причина неизвестна/);
  find('.processor').click();
  click('Трассировка · 30 с');
  parent.replaceChildren();
  await Promise.resolve();
  assert.equal(stops, 2);
  assert.equal(tick, undefined);
  window.close();
  console.log('Observation UI passed: live ports, events, delay, missing data, disconnect, cleanup');
}
run().catch(error => { console.error(error); process.exitCode = 1; });
