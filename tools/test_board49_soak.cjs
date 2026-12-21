// Node 18. Run the actual page with virtual time and no network.
const assert = require('node:assert/strict');
const { readFileSync } = require('node:fs');
const vm = require('node:vm');
const script = readFileSync(__dirname+'/board49-soak.html','utf8').match(/<script>([\s\S]*?)<\/script>/)[1];

async function run(fault,version='3.9.5-2') {
  const nodes = {start:{},result:{},log:{}};
  const timers = new Set(), polls = [];
  let now = 0, info = 0, opened = 0, closed = 0, sent = 0, checked = 0, rows = 0;
  const schedule = (fn,ms)=>{
    const task = {fn,at:now+ms};
    timers.add(task);
    return task;
  };
  async function fetch(path,opts) {
    assert.equal(opts.redirect,'error');
    assert.equal(opts.cache,'no-store');
    if (path==='/info') {
      info++;
      assert.equal(opts.method ?? 'GET','GET');
      return {ok:true,json:async()=>({config_name:fault==='board'?'other':'kc868_a2_curtain_master',
        version,chip_id:fault==='chip'?0:9914036,fs_name:'LittleFS'})};
    }
    assert.equal(path,'/status');
    assert.equal(opts.method,'POST');
    assert.equal(String(opts.body),'');
    polls.push(now);
    const seconds = Math.floor(now/1000);
    // A slower device clock can move the cache reset to the next poll.
    const clock = fault==='slow'?Math.floor(now/1003):seconds;
    if (clock-checked>=300) checked = clock;
    const age = fault==='stale'?5:clock-checked;
    const groups = Array.from({length:5},()=>[1,1,128,0,0,0,1]);
    if (fault==='writes' && polls.length>=2) groups[2] = [2,2,130,0,0,0,2];
    if (fault==='reset' && polls.length>=2) groups[0][0] = 0;
    const data = {mqtt:fault==='mqtt'?'enabled':'disabled',uptime:(fault==='boot' && now>15000?0:seconds)+' s',
      internal_heap_free:70000-polls.length,internal_heap_largest:65524,internal_heap_min:25000,
      storage:[917504,600000,seconds>55?0:10,0,null,seconds,age,...groups],name:'sensitive'};
    if (fault==='missing') delete data.storage;
    rows++;
    return new Promise(resolve=>schedule(()=>resolve({ok:true,json:async()=>data}),age===0?85:15));
  }
  class WebSocket {
    static OPEN = 1;
    constructor(url) {
      assert.equal(url,'ws://192.168.1.49:81/');
      opened++;
      this.readyState = 1;
      const tick = ()=>{
        this.onmessage({data:'private#sensitive'});
        if (fault!=='silent') this.onmessage({data:'millis#'+now});
        if (fault==='drop') {
          this.onerror();
          this.readyState = 3;
          this.onclose({code:1006});
        } else this.timer = schedule(tick,fault==='gap'?50000:30000);
      };
      this.timer = schedule(tick,50);
    }
    send() { sent++; }
    close(code) {
      assert.equal(code,1000);
      closed++;
      timers.delete(this.timer);
    }
  }
  vm.runInNewContext(script,{
    document:{getElementById:id=>nodes[id]},window:{top:nodes,self:nodes},
    location:new URL(fault==='host'?'http://localhost':'http://192.168.1.49'),
    fetch,WebSocket,URLSearchParams,AbortSignal:{timeout:()=>({})},performance:{now:()=>now},setTimeout:schedule
  });
  assert.equal(info,0);
  let done = false;
  const action = nodes.start.onclick().then(()=>done=true);
  assert.ok(nodes.start.disabled || fault==='host');
  if (nodes.start.disabled) await nodes.start.onclick();
  for (let i=0; !done; i++) {
    assert.ok(i<200);
    await new Promise(setImmediate);
    if (done) break;
    const task = [...timers].sort((a,b)=>a.at-b.at)[0];
    assert.ok(task);
    timers.delete(task);
    now = task.at;
    task.fn();
  }
  await action;
  assert.equal(info,fault==='host'?0:1);
  assert.equal(sent,0);
  assert.ok(opened<=1);
  assert.equal(closed,opened);
  assert.equal(timers.size,0);
  assert.equal(nodes.start.disabled,false);
  assert.ok(polls.every((at,i)=>!i || at-polls[i-1]>=9500));
  assert.doesNotMatch(nodes.log.textContent,/sensitive|9914036|private/);
  return {rows,opened,log:nodes.log.textContent,result:nodes.result.textContent};
}

(async()=>{
  for (const version of ['3.9.5-2','3.9.5-3']) {
    const r = await run(null,version);
    assert.equal(r.rows,61);
    assert.equal(r.opened,1);
    assert.match(r.result,/600 с · Наблюдение завершено без записей F01/);
    assert.match(r.log,/Сбросов возраста кеша 2 · время ответов, мс 85, 85/);
    assert.match(r.log,/медиана 15 мс · максимум 85 мс/);
    assert.match(r.log,/Свободно 69999 \/ 69939 \/ 69939/);
    assert.match(r.log,/Всего 0 \/ 0 \/ 0 \/ 0 \/ 0 \/ 0 \/ 0/);
  }
  for (const fault of ['host','chip','board','version','mqtt','missing','boot','reset']) {
    const r = await run(fault,fault==='version'?'3.9.5-1':'3.9.5-2');
    if (!['boot','reset'].includes(fault)) assert.equal(r.opened,0);
    assert.match(r.result,/Стоп. Проверьте/);
  }
  for (const fault of ['drop','silent','gap']) {
    const r = await run(fault);
    assert.match(r.result,/Нарушена связь WS/);
    if (fault==='drop') assert.match(r.log,/Ошибок 1 · обрывов 1 · код обрыва 1006/);
  }
  const changed = await run('writes');
  assert.match(changed.result,/Изменились счётчики F01/);
  assert.match(changed.log,/Правила 1 \/ 1 \/ 2 \/ 0 \/ 0 \/ 0 \/ 1/);
  assert.match((await run('stale')).result,/Недостаточно обновлений кеша/);
  const slow = await run('slow');
  assert.equal(slow.rows,63);
  assert.match(slow.result,/620 с · Наблюдение завершено без записей F01/);
  console.log('Board 49 soak offline OK: 61–63 samples, F01, latency, heap, WS, guards and no commands');
})().catch(e=>{ console.error(e); process.exitCode=1; });
