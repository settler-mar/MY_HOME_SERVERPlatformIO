// Node 18. Run the actual bench buttons with virtual time and local ReSender simulation.
const assert = require('node:assert/strict');
const vm = require('node:vm');
const { readFileSync } = require('node:fs');
const html = readFileSync(__dirname + '/board49-test.html', 'utf8');
const cases = readFileSync(__dirname + '/board49-cases.js', 'utf8');
const script = html.match(/<script>([\s\S]*?)<\/script>/)[1];
const foreign = [{addr:'lother', type:15, param:'{}'}];

function bench({simulate, importScenario, scripts, version}, fault) {
  let now = 0, socket;
  const state = {writes:[], sent:[], opened:0, closed:0, boot:-100000};
  if (fault === 'foreign') state.file = foreign;
  const timers = new Set(), storage = new Map();
  const nodes = {probe:{}, suite:{}, arm:{}, check:{}, clear:{}, log:{textContent:''}, output:{}};
  const buttons = [nodes.probe, nodes.suite, nodes.arm, nodes.check, nodes.clear];
  const info = {chip_id:9914036, config_name:'kc868_a2_curtain_master', version,
    fs_name:'LittleFS', dma_heap_free:50000, dma_heap_largest:45000};
  if (fault === 'chip') info.chip_id++;
  if (fault === 'version') info.version = version === '3.9.5-1' ? '3.9.5-2' : '3.9.5-1';
  if (fault === 'memory') info.dma_heap_largest = 12000;
  if (fault === 'fragmented') info.dma_heap_largest = 30000;

  function group(rows = []) {
    return {id:'rewriter-0', mode:rows.map(r=>r.addr), mode_type:rows.map(r=>r.type),
      mode_param:rows.map(r=>r.param)};
  }
  async function fetch(path, {method = 'GET', body, redirect}) {
    assert.equal(redirect, 'error');
    let data;
    switch (method + ' ' + path) {
      case 'GET /info': data = {...info, run_time:now-state.boot}; break;
      case 'POST /status':
        data = {mqtt:fault === 'mqtt' ? 'enabled' : 'disabled', storage:{9:Array(7).fill(0)}};
        break;
      case 'GET /values': data = fault === 'occupied' ? {q49v6a:1} : {}; break;
      case 'GET /list?dir=/config':
        data = [{name:'other.json'}];
        if (state.file) data.push({name:'rewriter-0.json'});
        if (fault === 'backup') data.push({name:'rewriter-0.bak'});
        break;
      case 'GET /config/rewriter-0.json': data = state.file; break;
      case 'GET /rewriter-0': data = group(fault === 'runtime' ? foreign : state.file); break;
      case 'POST /rewriter-0': {
        assert.equal(body.get('id'), 'rewriter-0');
        const rows = body.getAll('mode[]').map((addr,i)=>({
          addr, type:Number(body.getAll('mode_type[]')[i]), param:body.getAll('mode_param[]')[i]
        }));
        assert.ok(rows.length <= 4);
        for (const row of rows) {
          const p = JSON.parse(row.param);
          for (const a of [row.addr,p.addr_out,...(row.type === 16 ? [p.input2] : [])])
            assert.match(a, /^lq49v6[a-z0-9]{1,5}$/);
        }
        state.writes.push(rows);
        state.file = rows;
        socket?.loadRules();
        data = {configs:rows};
        break;
      }
      default: throw Error('Unexpected request ' + path);
    }
    return {ok:true, text:async()=>JSON.stringify(data)};
  }

  class WebSocket {
    static OPEN = 1;
    constructor(url) {
      assert.equal(url, 'ws://192.168.1.49:81/');
      assert.ok(!socket);
      this.loadRules();
      state.opened++;
      socket = this;
      if (fault !== 'timeout') queueMicrotask(()=>{
        this.readyState = WebSocket.OPEN;
        this.onopen();
        this.onmessage({data:fault === 'heartbeat' ? 'other#1000' : 'millis#1000'});
      });
    }
    loadRules() {
      this.events = [];
      this.model = state.file?.length ? simulate(importScenario(group(state.file)).group, this.events) : null;
      this.start = now;
    }
    send(data) {
      assert.match(data, /^q49v6[a-z0-9]{1,5}#-?\d+$/);
      state.sent.push(data);
      if (fault === 'disconnect') return this.onclose();
      const [key, value] = data.split('#');
      this.onmessage({data});
      if (fault === 'changed' && state.sent.length === 1) state.file = foreign;
      this.events.push([now-this.start,'l'+key,Number(value)]);
      this.advance();
    }
    advance() {
      if (!this.model) return;
      if (fault === 'stale' && !this.events.length && now-this.start>100000)
        this.onmessage({data:'q49v6rn#255'});
      this.model.advance(now-this.start);
      for (const [,addr,value] of this.model.commands.splice(0))
        if (fault !== 'silent') this.onmessage({data:addr.slice(1)+'#'+value});
    }
    close() {
      state.closed++;
      socket = null;
    }
  }
  const context = vm.createContext({
    location:new URL(fault === 'host' ? 'http://localhost' : 'http://192.168.1.49'),
    Date:{now:()=>1700000000000+now}, window:{top:nodes, self:nodes}, performance:{now:()=>now}, URLSearchParams, WebSocket, fetch,
    AbortSignal:{timeout:()=>({})},
    document:{querySelector:id=>nodes[id], getElementById:id=>nodes[id], querySelectorAll:()=>buttons},
    sessionStorage:{getItem:k=>storage.get(k) ?? null, setItem:(k,v)=>storage.set(k,v), removeItem:k=>storage.delete(k)},
    setTimeout(fn,ms) {
      const timer = {fn, at:now+ms};
      timers.add(timer);
      return timer;
    },
    clearTimeout:timer=>timers.delete(timer)
  });
  for (const source of scripts) vm.runInContext(source,context);
  state.click = async id=>{
    let done = false;
    const result = nodes[id].onclick().then(()=>done=true);
    for (let i=0; !done; i++) {
      assert.ok(i<200, 'Timer loop');
      await new Promise(setImmediate);
      if (done) break;
      const timer = [...timers].sort((a,b)=>a.at-b.at)[0];
      assert.ok(timer, 'Unresolved action');
      timers.delete(timer);
      now = timer.at;
      socket?.advance();
      timer.fn();
    }
    await result;
    assert.equal(timers.size,0);
    assert.equal(state.opened,state.closed);
    assert.ok(buttons.every(b=>!b.disabled));
    return nodes.output.textContent;
  };
  state.reboot = ()=>state.boot=now-1000;
  return state;
}

async function check(simulator) {
  const probe = bench(simulator);
  assert.equal(await probe.click('probe'),'Связь подтверждена');
  assert.equal(probe.opened,1);
  assert.equal(probe.sent.length,0);
  assert.equal(probe.writes.length,0);
  for (const [fault,reason] of Object.entries({host:'Адрес', chip:'Проверьте плату', memory:'Проверьте плату',
    version:'Проверьте плату', fragmented:'Проверьте плату', mqtt:'MQTT', occupied:'Префикс занят', backup:'Файлы группы',
    foreign:'Файлы группы', runtime:'Группа изменилась'})) {
    const b = bench(simulator,fault);
    assert.match(await b.click('suite'),new RegExp('^Стоп. '+reason));
    if (fault === 'foreign') {
      assert.match(await b.click('clear'),/Группа не принадлежит стенду/);
      assert.deepEqual(b.file,foreign);
    }
    assert.equal(b.writes.length,0);
    assert.equal(b.opened,0);
  }
  for (const [fault,reason] of [['disconnect',/Потеря WS/],['timeout',/Тайм-аут WS/],
    ['heartbeat',/Тайм-аут WS/],['silent',/Группы 0 из 7/]]) {
    const b = bench(simulator,fault);
    assert.match(await b.click('suite'),reason);
    assert.equal(b.opened,1);
    if (fault === 'timeout' || fault === 'heartbeat') {
      assert.equal(b.writes.length,0);
      assert.equal(b.sent.length,0);
      assert.equal(b.file,undefined);
      continue;
    }
    if (fault === 'silent') assert.deepEqual(b.file,b.writes[0]);
    assert.match(await b.click('clear'),/^Группа пуста/);
    assert.deepEqual(b.file,[]);
  }
  const changed = bench(simulator,'changed');
  assert.match(await changed.click('suite'),/Группа изменилась/);
  assert.equal(changed.writes.length,2);
  assert.deepEqual(changed.file,foreign);

  const stale = bench(simulator,'stale');
  assert.equal(await stale.click('suite'),'Группы 7 из 7');
  assert.match(await stale.click('arm'),/^Таймеры запущены/);
  stale.reboot();
  assert.match(await stale.click('check'),/Старый таймер сработал/);
  assert.equal(stale.sent.length,43);

  const b = bench(simulator);
  assert.equal(await b.click('suite'),'Группы 7 из 7');
  assert.equal(b.opened,1);
  assert.equal(b.sent.length,41);
  assert.equal(b.writes.length,9);
  assert.deepEqual(b.file,b.writes[0]);
  assert.match(await b.click('arm'),/^Таймеры запущены/);
  assert.equal(b.opened,2);
  assert.match(await b.click('check'),/Проверьте время перезапуска/);
  assert.equal(b.opened,3);
  b.reboot();
  const beforeCheck = b.opened;
  assert.match(await b.click('check'),/^После старта/);
  assert.equal(b.opened,beforeCheck+1);
  assert.equal(b.sent.length,45);
  assert.match(await b.click('clear'),/^Группа пуста/);
  assert.deepEqual(b.file,[]);
  assert.equal(b.writes.length,10);
  console.log('Board 49',simulator.version,'offline OK: guards, WS faults, 7 scenarios, rollback, restart and cleanup');
}

(async()=>{
  const simulator = await import('../web_app/src/dev/simulator.mjs');
  await check({...simulator, scripts:[cases,script], version:'3.9.5-1'});
  if (process.argv.includes('--prepared')) {
    const version = readFileSync(__dirname+'/../VERSION','utf8').trim();
    assert.ok(['3.9.5-1','3.9.5-2','3.9.5-5'].includes(version));
    const name = version === '3.9.5-5' ? 'board49-' + version : 'board49-test';
    const page = readFileSync(__dirname+'/../tmp/'+name+'.html','utf8');
    assert.doesNotMatch(page,/<script\s+src=/i);
    const scripts = [...page.matchAll(/<script>([\s\S]*?)<\/script>/g)].map(m=>m[1]);
    assert.equal(scripts.length,2);
    assert.equal(scripts[0].trim(),cases.trim());
    assert.equal(scripts[1],script.replace("d.version==='3.9.5-1'","d.version==='"+version+"'"));
    await check({...simulator, scripts, version});
  }
})().catch(error=>{ console.error(error); process.exitCode=1; });
