// Node 22 + Playwright. All traffic stays in the test harness.
const { chromium } = require('playwright');
const assert = require('node:assert/strict');
const fs = require('node:fs');
const path = require('node:path');
const dir = fs.mkdtempSync('/tmp/myhome-chart-');
function report(...fields) {
  console.log(...fields);
  fs.appendFileSync(dir + '/results.txt', fields.join(' ') + '\n');
}
const values = Array.from({length: 32}, (_, i) => ({
  title: ['Подача', 'Обратная линия', 'Насос', 'Давление'][i] || (i === 4 ? 'Датчик'.repeat(22) : 'Датчик ' + i),
  type: i === 2 ? 'in.digital' : 'in.analog', code: 'sensor.' + i,
  unit: i === 2 ? '' : i === 3 ? 'бар' : '°C', val: 0
}));
const replies = {
  '/nav.json': [{url: '#rewriter-0', title: 'Правила'}],
  '/values': values, '/status': {mqtt:'disabled'},
  '/rewriter-0': {id:'rewriter-0', mode:['lsensor.0'], mode_type:[1], mode_param:[{addr_out:'lsensor.2'}]}
};
async function run(browser, width, height) {
  const page = await browser.newPage({viewport:{width, height}, serviceWorkers:'block'});
  page.setDefaultTimeout(4000);
  const errors = [], requests = [];
  page.on('pageerror', e => errors.push(e.message));
  await page.route('**/*', route => {
    const req = route.request();
    const url = new URL(req.url());
    const file = url.pathname;
    if (url.host !== 'demo.invalid') return route.abort();
    if (file === '/') return route.fulfill({contentType:'text/html; charset=utf-8', path:path.join(__dirname,'../public/index.html')});
    if (/^\/(main.js|signals.chunk.js|style.css)$/.test(file))
      return route.fulfill({path:path.join(__dirname,'../dist',file)});
    requests.push([req.method(),file,req.postData()]);
    return route.fulfill({json: replies[file] || {}});
  });
  await page.addInitScript(() => {
    // Exclude retained diagnostic logs from the heap measurements.
    console.log = () => {};
    window.sends = [];
    window.connections = 0;
    window.WebSocket = class {
      static OPEN = 1;
      readyState = 1;
      constructor() {
        window.connections++;
        window.socket = this;
        setTimeout(() => this.onopen?.(), 0);
      }
      send(data) { sends.push(data); }
      close() { this.readyState = 3; }
    };
    let time = Date.now();
    Date.now = () => time;
    const timers = new Map();
    window.setInterval = (fn, ms) => { timers.set(fn, ms); return fn; };
    window.clearInterval = fn => timers.delete(fn);
    window.tick = () => {
      const start = performance.now();
      timers.forEach((ms, fn) => { if (ms === 1000) fn(); });
      return performance.now() - start;
    };
    window.flow = n => {
      const costs = [];
      for (let t=0; t<n; t++) {
        time += 1000;
        for (let i=0; i<32; i++) {
          const value = i === 2 ? (t % 14 < 7 ? 255 : 0) : i === 3 ? 1.2 : (52-i*4+Math.sin(t/8+i)*3).toFixed(1);
          socket.onmessage({data:'sensor.' + i + '#' + value});
        }
        costs.push(tick());
      }
      return costs;
    };
    window.countTimers = () => timers.size;
  });
  try {
    await page.goto('http://demo.invalid/#signals');
    const first = page.locator('#signals article button').first();
    await first.waitFor();
    const panel = page.locator('section.show .signal-chart');
    const click = text => panel.getByRole('button',{name:text,exact:true}).click();
    const baseline = requests.length;
    const timers = await page.evaluate(() => countTimers());
    await first.click();
    assert.match(await panel.innerText(), /Нет данных/);
    await click('Закрыть график');
    await page.evaluate(() => flow(61));
    assert.equal(requests.length,baseline);
    const cdp = await page.context().newCDPSession(page);
    async function heap() {
      await cdp.send('HeapProfiler.collectGarbage');
      return (await cdp.send('Runtime.getHeapUsage')).usedSize;
    }
    const before = await heap();
    await first.click();
    let total = 1;
    for (const size of [1,4,16,32]) {
      while (total < size) { await click('Добавить'); total++; }
      const costs = await page.evaluate(() => flow(61));
      report(width, size, 'mean ms', (costs.reduce((a,b)=>a+b)/costs.length).toFixed(2), 'heap delta',await heap()-before);
      assert.equal(await panel.locator('.tracks .tools').count(),size);
      const overflow = await page.evaluate(() => {
        if (document.documentElement.scrollWidth <= innerWidth) return null;
        return { width: document.documentElement.scrollWidth, elements: [...document.querySelectorAll('body *')]
          .filter(el => el.getBoundingClientRect().right > innerWidth)
          .map(el => [el.tagName, el.id, el.className, el.getBoundingClientRect().right]).slice(0,10) };
      });
      assert.equal(overflow, null, JSON.stringify(overflow));
      if (size === 4) {
        await panel.evaluate(el => el.scrollIntoView({block:'start'}));
        await page.screenshot({path:dir+'/'+width+'.png'});
        await click('Пауза');
        const text = await panel.innerText();
        await page.evaluate(() => flow(3));
        assert.equal(await panel.innerText(),text);
        await click('Продолжить');
      }
    }
    await page.evaluate(() => { socket.readyState = 3; tick(); });
    assert.match(await panel.innerText(), /Нет связи/);
    await page.evaluate(() => { socket.readyState = 1; tick(); });
    assert.match(await panel.innerText(), /Есть связь/);
    await click('Закрыть график');
    for (let i=0; i<20; i++) { await first.click(); await click('Закрыть график'); }
    assert.equal(await page.evaluate(() => countTimers()),timers);
    assert.equal(requests.length,baseline);
    assert.deepEqual(await page.evaluate(() => [connections,...sends]),[1]);
    report('After 20 cycles, heap delta',await heap()-before);
    await page.evaluate(() => location.hash='diagrams');
    await page.locator('#diagrams .views button').last().click();
    const tool = name => page.locator('.network').getByRole('button',{name,exact:true}).click();
    await tool('Вписать');
    await page.locator('.processor strong').first().click();
    await tool('Наблюдение');
    await tool('Трассировка · 30 с');
    await page.evaluate(() => {
      const id = sends.find(message => message.startsWith('?rs start ')).slice(10);
      socket.onmessage({data:'!rs ' + JSON.stringify({id, state:'active', age:100,
        checks:[[0,'>',1,false]], result:'blocked', input:0, demo:true})});
    });
    assert.match(await page.locator('.trace-event').innerText(),/Блокировка по условию/);
    await tool('Наблюдение');
    await tool('Вписать');
    await page.locator('.world [data-port="lsensor.0"]').first().click();
    await tool('На весь экран');
    await page.locator('.network').getByRole('button',{name:'Свернуть', exact:true}).waitFor();
    const traffic = await page.evaluate(() => [connections,...sends]);
    const readCount = requests.length;
    const selected = page.locator('.world [aria-pressed=true]');
    const id = await selected.getAttribute('data-node');
    await page.locator('.selection').getByText('График',{exact:true}).click();
    await panel.waitFor();
    await click('Закрыть график');
    assert.equal(await selected.getAttribute('data-node'),id);
    assert.equal(await page.evaluate(() => !!document.fullscreenElement),false);
    assert.equal(requests.length,readCount);
    assert.deepEqual(await page.evaluate(() => [connections,...sends]),traffic);
    assert.deepEqual(errors,[]);
    report(width,'passed');
  } finally {
    if (errors.length) report(...errors);
    await page.screenshot({path:dir+'/end-'+width+'.png'});
    await page.close();
  }
}
(async () => {
  console.log(dir);
  const browser = await chromium.launch({channel:'chrome'});
  try {
    for (const [w,h] of [[1366,768],[390,844]]) await run(browser,w,h);
  } finally { await browser.close(); }
})().catch(e => { report(e.message); process.exitCode=1; });
