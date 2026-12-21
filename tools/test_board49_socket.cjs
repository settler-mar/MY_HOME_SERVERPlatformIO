// Node 18. Execute the page without network access.
const assert = require('node:assert/strict');
const { readFileSync } = require('node:fs');
const vm = require('node:vm');
const html = readFileSync(__dirname+'/board49-socket.html','utf8');
const script = html.match(/<script>([\s\S]*?)<\/script>/)[1];

async function run(fault,version='3.9.5-2') {
  const nodes = {start:{},result:{},log:{}};
  const timers = new Set();
  let now = 0, requests = 0, opened = 0, active = 0, closedAt, sent = 0;
  function schedule(fn,ms) {
    const task = {fn, at:now+ms};
    timers.add(task);
    return task;
  }
  async function fetch(path,opts) {
    requests++;
    assert.equal(path,'/info');
    assert.equal(opts.method ?? 'GET','GET');
    assert.equal(opts.redirect,'error');
    return {ok:true, json:async()=>({version, chip_id:fault==='chip'?0:9914036,
      config_name:fault==='board'?'other':'kc868_a2_curtain_master'})};
  }
  class WebSocket {
    static OPEN = 1;
    constructor(url) {
      assert.equal(url,'ws://192.168.1.49:81/');
      assert.equal(active,0);
      if (opened) assert.equal(now-closedAt,500);
      opened++;
      active++;
      this.begin = now;
      this.readyState = WebSocket.OPEN;
      schedule(()=>{
        this.onmessage({data:'private#sensitive'});
        if (fault==='timeout') return;
        if (fault==='early' || (fault==='mixed' && opened%3)) return this.finish(1006);
        this.onmessage({data:'private#sensitive\nmillis#1000'});
        if (fault==='drop') this.finish(1006);
        else schedule(()=>this.onmessage({data:'millis#1100'}),100);
      },25);
    }
    send() { sent++; }
    close(code) {
      assert.equal(code,1000);
      assert.equal(now-this.begin,fault==='timeout'?8000:325);
      if (fault!=='hang') schedule(()=>this.finish(fault==='unclean'?1006:1000),50);
    }
    finish(code) {
      active--;
      closedAt = now;
      this.onclose({code,wasClean:code===1000});
    }
  }
  vm.runInNewContext(script,{
    document:{getElementById:id=>nodes[id]}, window:{top:nodes,self:nodes},
    location:new URL(fault==='host'?'http://localhost':'http://192.168.1.49'),
    fetch, WebSocket, AbortSignal:{timeout:()=>({})}, performance:{now:()=>now},
    setTimeout:schedule, clearTimeout:task=>timers.delete(task)
  });
  let done = false;
  const action = nodes.start.onclick().then(()=>done=true);
  assert.ok(nodes.start.disabled);
  await nodes.start.onclick();
  for (let i=0; !done; i++) {
    assert.ok(i<150);
    await new Promise(setImmediate);
    if (done) break;
    const task = [...timers].sort((a,b)=>a.at-b.at)[0];
    assert.ok(task,'Missing timer');
    timers.delete(task);
    now = task.at;
    task.fn();
  }
  await action;
  assert.equal(sent,0);
  assert.equal(requests,fault==='host'?0:1);
  assert.equal(timers.size,0);
  assert.equal(active,fault==='hang'?1:0);
  assert.equal(nodes.start.disabled,fault==='hang');
  const log = nodes.log.textContent;
  assert.doesNotMatch(log,/sensitive|9914036|private/);
  if (opened) assert.ok(log.startsWith('Версия '+version+'\n'));
  return {opened, log, result:nodes.result.textContent};
}

(async()=>{
  for (const version of ['3.9.5-1','3.9.5-2']) {
    const r = await run(null,version);
    assert.equal(r.opened,20);
    assert.equal(r.result,'Попыток 20 · millis 20 · связь 300 мс 20 · штатных закрытий 20 · 17000 мс');
    assert.equal(r.log.match(/кадров 3 · millis 25 мс · 300 мс да · код 1000 · wasClean true · 375 мс/g).length,20);
  }
  for (const fault of ['host','chip','board','version']) {
    const r = await run(fault,fault==='version'?'3.9.5-3':'3.9.5-2');
    assert.equal(r.opened,0);
    assert.match(r.result,/Стоп. Проверьте плату/);
  }
  for (const fault of ['timeout','early']) {
    const r = await run(fault);
    assert.equal(r.opened,3);
    assert.match(r.result,/Попыток 3 · millis 0 · связь 300 мс 0 .*Три попытки без millis/);
  }
  const hang = await run('hang');
  assert.equal(hang.opened,1);
  assert.match(hang.result,/Закрытие не подтверждено/);
  assert.match(hang.log,/код — · wasClean —/);
  assert.match((await run('mixed')).result,/Попыток 20 · millis 6 · связь 300 мс 6/);
  assert.match((await run('drop')).result,/Попыток 20 · millis 20 · связь 300 мс 0 · штатных закрытий 0/);
  const unclean = await run('unclean');
  assert.match(unclean.result,/Попыток 20 · millis 20 · связь 300 мс 20 · штатных закрытий 0/);
  assert.equal(unclean.log.match(/код 1006 · wasClean false/g).length,20);
  console.log('Board 49 socket offline OK: both versions, 20 sequential connections, guards, faults, no commands');
})().catch(error=>{ console.error(error); process.exitCode=1; });
