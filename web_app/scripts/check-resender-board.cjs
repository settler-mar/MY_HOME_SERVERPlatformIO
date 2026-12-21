// Hardware acceptance only. Requires an empty ReSender and an explicit target.
const assert = require('node:assert/strict');
const { isIPv4 } = require('node:net');
const { randomBytes } = require('node:crypto');
const { setTimeout: wait } = require('node:timers/promises');
const { writeFileSync, mkdtempSync } = require('node:fs');
const WebSocket = require('ws');
const [host, chip, version, consent] = process.argv.slice(2);
assert(isIPv4(host) && chip && version && consent === '--temporary-rules');
const dir = mkdtempSync('/tmp/myhome-rules-');
const report = {};
function log(key, value) {
  report[key] = value;
  writeFileSync(dir + '/check.json', JSON.stringify(report,null,2));
  console.log(key, value);
}
const prefix = 'qa' + randomBytes(4).toString('hex');
const local = name => 'l' + prefix + name;
const rules = [
  ['in', {addr_out:local('out'),if_v1:[local('gate')],if_mode:['>'],if_v2:[0]}],
  ['slow', {addr_out:local('out'),delay:650}],
  ['missing', {addr_out:local('unused'),if_v1:[local('absent')],if_mode:['>'],if_v2:[2]}]
];
const root = '/rewriter-0';
const file = '/config/rewriter-0.json';
const frames = [], traces = [], sockets = new Set();
async function request(path, options={}) {
  const r = await fetch('http://'+host+path,{redirect:'error',signal:AbortSignal.timeout(10000),...options});
  if (!r.ok) throw Error(path+' HTTP '+r.status);
  const text = await r.text();
  if (options.method === 'DELETE') return;
  try { return JSON.parse(text); } catch { throw Error(path+' invalid JSON'); }
}
async function identity() {
  const info = await request('/info');
  assert.equal(info.config_name,'kc868_a2_curtain_master');
  assert.equal(String(info.chip_id),chip);
  assert.equal(info.version,version);
  assert.equal(info.fs_name,'LittleFS');
  return info;
}
async function stats(label) {
  const s = await request('/status',{method:'POST'});
  const info = await identity();
  log(label, Object.fromEntries(['cpu_percent','loop_processing_us','loop_main_us','internal_heap_total',
    'internal_heap_free','internal_heap_min','internal_heap_largest','dma_heap_free','dma_heap_min',
    'loop_core0_stack_min','loop_core1_stack_min','run_time','mqtt','ethernet_link'].map(k=>[k,s[k]??info[k]])));
  assert.equal(s.mqtt,'disabled');
  assert(info.dma_heap_free > 24000 && info.dma_heap_largest > 12000);
}
async function list() {
  return (await request('/list?dir=/config')).map(f=>f.name+':'+f.size).sort();
}
async function write(items) {
  const body = new URLSearchParams({id:'rewriter-0'});
  for (const [name,params] of items) {
    body.append('mode[]',local(name));
    body.append('mode_type[]','1');
    body.append('mode_param[]',JSON.stringify(params));
  }
  const result = await request(root,{method:'POST',body});
  assert(!result.err, result.err);
}
async function until(fn, reason, ms=3000) {
  const end = performance.now()+ms;
  do {
    const result = fn();
    if (result) return result;
    await wait(25);
  } while(performance.now()<end);
  throw Error(reason);
}
async function connect() {
  const ws = new WebSocket('ws://'+host+':81/',{handshakeTimeout:4000});
  sockets.add(ws);
  ws.on('error',()=>{});
  ws.on('message',buf=>{
    const text = buf.toString();
    if (text.startsWith('!rs ')) traces.push({ws,data:JSON.parse(text.slice(4))});
    if (text.startsWith(prefix)) frames.push({msg:text.slice(prefix.length),time:performance.now()});
  });
  await until(()=>ws.readyState===1,'WS open',5000);
  return ws;
}
async function trace(ws, command) {
  const first = traces.length;
  ws.send('?rs '+command);
  return until(()=>traces.slice(first).find(item=>item.ws===ws)?.data,'trace '+command);
}
function input(ws,name,value) {
  assert(['gate','in','slow','missing'].includes(name));
  ws.send(prefix+name+'#'+value);
}
async function run() {
  await stats('before');
  const files = await list();
  assert(files.length && !files.some(x=>x.includes('rewriter-0')));
  const original = await request(root);
  assert.equal(original.id,'rewriter-0');
  assert.deepEqual(original.mode,[]);
  assert(!JSON.stringify(await request('/values')).includes(prefix));
  log('initial',{prefix,original,files:files.length});
  const id = i=>'rewriter-0-1:id='+i;
  const ws = await connect();
  assert.equal((await trace(ws,'start '+id(0))).state,'active');
  ws.send('?rs stop');
  await wait(150);
  await identity();
  assert.deepEqual((await request(root)).mode,[]);
  let saved;
  try {
    await write(rules);
    saved = await request(root);
    assert.deepEqual(saved.mode,rules.map(([name])=>local(name)));
    async function start(n) {
      ws.send('?rs stop');
      assert.equal((await trace(ws,'start '+id(n))).state,'active');
    }
    async function read(name) {
      await wait(180);
      const reply = await trace(ws,'read');
      log(name,reply);
      return reply;
    }
    await start(0);
    input(ws,'gate',0);
    await wait(120);
    input(ws,'in',101);
    await read('blocked');
    input(ws,'gate',1);
    await wait(120);
    input(ws,'in',102);
    await read('sent');
    await stats('tracing');
    await start(2);
    input(ws,'missing',103);
    await read('missing');
    await start(1);
    const startTime = performance.now();
    input(ws,'slow',105);
    await read('delay');
    input(ws,'in',104);
    await wait(1100);
    const outputs = () => frames.filter(x=>x.msg.startsWith('out#'));
    log('outputs',outputs().map(x=>x.msg));
    const delayed = outputs().find(x=>x.msg==='out#105');
    log('delayObservedMs',delayed ? Math.round(delayed.time-startTime) : null);
    const second = await connect();
    log('secondClient',await trace(second,'start '+id(0)));
    ws.close();
    await wait(550);
    log('afterDisconnect',await trace(second,'start '+id(0)));
    second.send('?rs stop');
    await wait(120);
    const seen = frames.length;
    for(let i=0;i<20;i++) {
      input(second,'in',200+i);
      await wait(160);
      if(i===9) await stats('load');
    }
    await wait(500);
    const output = frames.slice(seen).filter(x=>x.msg.startsWith('out#')).map(x=>x.msg);
    log('sequence',output);
    assert.deepEqual(output,Array.from({length:20},(_,i)=>'out#'+(200+i)));
    assert.deepEqual(outputs().slice(0,3).map(x=>x.msg),['out#102','out#104','out#105']);
    assert.equal(report.afterDisconnect.state,'active');
    assert.equal(report.secondClient.state,'busy');
    assert.equal(report.blocked.result,'blocked');
    assert.equal(report.sent.result,'sent');
    assert.equal(report.delay.delay,650);
    assert(report.delayObservedMs >= 650, 'Delayed event missing or early');
    assert.equal(report.missing.result,'unknown');
    assert.equal(report.delay.result,'delay');
  } finally {
    for (const s of sockets) if (s.readyState===1) s.close();
    await wait(1200);
    await identity();
    const current = await request(root);
    if (current.mode.length) {
      if (saved) assert.deepEqual(current,saved,'Configuration changed externally');
      assert.deepEqual(current.mode_type,rules.map(()=>1));
      assert.equal(current.mode_param.length,rules.length);
      current.mode_param.forEach((raw,i)=>{
        const actual = typeof raw === 'string' ? JSON.parse(raw) : raw;
        const expected = {...rules[i][1]};
        if (expected.if_v1) {
          expected.is_or = 0;
          expected.if_v2 = expected.if_v2.map(String);
        }
        assert.deepEqual(actual,expected,'Unexpected rule parameters');
      });
      assert.deepEqual(current.mode,rules.map(([name])=>local(name)),'Rules changed externally');
      await write([]);
    }
    assert.deepEqual((await request(root)).mode,[]);
    if ((await list()).some(x=>x.split(':')[0].split('/').pop()==='rewriter-0.json')) {
      const empty = await request(file);
      assert.deepEqual(empty,[]);
      await request('/edit?path='+encodeURIComponent(file),{method:'DELETE'});
    }
    assert.deepEqual(await list(),files);
    log('restored',true);
    console.log('The two temporary condition addresses stay in RAM until restart.');
    await stats('after');
  }
}
console.log(dir);
run().then(()=>log('passed',true)).catch(e=>{log('error',e.message);process.exitCode=1})
  .finally(()=>{for(const s of sockets) s.terminate();});
