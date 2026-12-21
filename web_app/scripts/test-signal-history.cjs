// Node 18 + jsdom. No network or timers outside the test.
const assert = require('node:assert/strict');
const {readFileSync} = require('node:fs');
const {JSDOM} = require('jsdom');
const source = file => readFileSync(__dirname + '/../src/' + file + '.js','utf8')
  .replace(/^import .*$/gm, '').replace('export function','function').replace('export default ws;', 'window.ws = ws;');

async function run() {
  const model = await import('../src/signal-history.mjs');
  const channel = {samples:[], segment:0};
  for (const t of [999,1000,1001]) model.record(channel,t,t,1);
  assert.deepEqual(channel.samples.map(s => s.value),[999,1001]);
  model.record(channel,1002,0,2);
  assert.notEqual(channel.samples[0].epoch,channel.last.epoch);
  for (let i=0; i<70000; i++) model.record(channel,2000+i,-i,2);
  assert.equal(channel.samples.length,60);
  assert.equal(channel.last.value,-69999);
  model.trimHistory(channel,131998);
  assert.equal(channel.samples.length,1);
  model.trimHistory(channel,131999);
  assert.equal(channel.samples.length,0);
  const {window:w} = new JSDOM('<main></main>',{runScripts:'outside-only'});
  const timer = new Set();
  w.setInterval = (fn,ms) => { assert.equal(ms,1000); timer.add(fn); return fn; };
  w.clearInterval = fn => timer.delete(fn);
  w.HTMLElement.prototype.scrollIntoView = () => {};
  let now = 100000, connections = 0, messages = 0, other = 0, drawn = [];
  w.Date.now = () => now;
  w.WebSocket = class {
    static OPEN = 1;
    readyState = 1;
    constructor() { connections++; }
    send() { messages++; }
    close() { this.readyState = 3; }
  };
  w.process = {env:{NODE_ENV:'production'}};
  w.console.log = () => {};
  w.drawHistory = (canvas,_,time,series) => { drawn.push(...series); };
  Object.assign(w,model);
  w.eval(source('ws')+'\n'+source('randers/signal-chart'));
  const ws = w.ws;
  ws.start();
  const push = (id,val) => ws.ws.onmessage({data:id+'#'+val});
  ws.subscribe('0',() => other++);
  const nodes = Array.from({length:32},(_,i)=>({address:'l'+i, title:'Test '+i,
    type:i===2?'in.digital':i===3?'out.didgi':'in.analog',unit:i===1?'V':''}));
  const find = selector => w.document.querySelector(selector);
  const chart = w.signalChart(find('main'),()=>nodes);
  const buttons = () => [...w.document.querySelectorAll('button')];
  const click = text => buttons().find(b => b.textContent === text).click();
  const tick = () => { drawn=[]; timer.forEach(fn=>fn()); };
  const text = () => find('.signal-chart').textContent;
  const flow = () => {
    for (let i=0;i<32;i++) push(i,i===2?255:i);
    tick();
  };
  chart.open(nodes[0]);
  assert.match(text(),/Нет данных/);
  chart.open(nodes[0]);
  assert.equal(find('select').length,31);
  find('input').value='Test 31';
  find('input').oninput();
  assert.equal(find('select').length,1);
  find('input').value='';
  find('input').oninput();
  let size=1;
  for (const count of [1,4,16,32]) {
    while (size < count) { click('Добавить'); size++; }
    flow();
    assert.equal(drawn.length,count);
    assert.equal(timer.size,1);
    assert.equal(drawn[0].last.value,0);
    if (count>=4) {
      assert.equal(find('.tracks').children.length,4);
      assert.match(text(),/Получено 255/);
    }
  }
  click('Скрыть'); tick();
  assert.equal(drawn.length,31);
  click('Показать'); tick();
  assert.equal(drawn.length,32);
  click('Пауза');
  now+=1000;
  push(0,22); tick();
  assert.equal(drawn[0].last.value,0);
  click('Продолжить');
  push(0,23); tick();
  assert.equal(drawn[0].last.value,23);
  assert.notEqual(drawn[0].last.epoch,drawn[0].samples[0].epoch);
  now+=31000; tick();
  assert.match(text(),/Устарело/);
  assert.doesNotMatch(text(),/Нет связи/);
  ws.ws.close(); tick();
  assert.match(text(),/Нет связи/);
  const epoch = drawn[0].last.epoch;
  ws.start();
  push(0,-1); tick();
  assert.match(text(),/Был разрыв/);
  assert.notEqual(drawn[0].last.epoch,epoch);
  push(0,''); tick();
  assert.match(text(),/Нет числовых данных/);
  click('Удалить'); tick();
  assert.equal(drawn.length,31);
  chart.close();
  for(let i=0;i<20;i++) {
    chart.open(nodes[0]);
    flow();
    click('Закрыть график');
    assert.equal(timer.size+ws.listeners.size+find('.tracks').children.length,0);
    flow();
  }
  assert.equal(other,48);
  assert.equal(connections,2);
  assert.equal(messages,0);
  w.close();
  console.log('Passed: 1/4/16/32, 70k events, 20 cycles, gaps, pause, subscriptions');
}
run().catch(e => { console.error(e); process.exitCode = 1; });
