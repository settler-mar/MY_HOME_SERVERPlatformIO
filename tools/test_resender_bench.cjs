// Node 18. Execute the page script with fake timers, HTTP and WebSocket.
const assert = require('node:assert/strict');
const vm = require('node:vm');
const { readFileSync } = require('node:fs');
const html = readFileSync(__dirname + '/resender-bench.html', 'utf8');
const script = html.match(/<script>([\s\S]*?)<\/script>/)[1];

async function run(fault) {
  const info = {chip_id:'9914036', config_name:'kc868_a2_curtain_master', version:'3.9.5-1'};
  const group = {id:'rewriter-0', mode:['lqa49e72bt','lqa49e72bh','lqa49e72bp'], mode_type:[15,16,15],
    mode_param:[
      {addr_out:'lqa49e72bh', operation:0, low:19, high:22, interval_ms:1000},
      {addr_out:'lqa49e72by', operation:0, input2:'lqa49e72bb'},
      {addr_out:'lqa49e72bz', operation:3, interval_ms:800, low:0, high:1}
    ]};
  if (fault === 'chip') info.chip_id = 23;
  if (fault === 'version') info.version = '3.9.5';
  if (fault === 'mode') group.mode.push('lwrong');
  if (fault === 'addr') group.mode_param[0].addr_out = 'lwrong';
  if (fault === 'delay') group.mode_param[1].delay = 1;
  group.mode_param = group.mode_param.map(item => JSON.stringify(item));
  const location = new URL(fault === 'host' ? 'http://127.0.0.1' : 'http://192.168.1.49');
  const nodes = {start:{}, log:{textContent:''}, result:{}};
  const reads = [], sent = [], stamps = [];
  const timers = new Set();
  let now = 0, opened = 0, closed = 0;
  class WebSocket {
    static OPEN = 1;
    constructor(url) {
      assert.equal(url, 'ws://192.168.1.49:81/');
      opened++;
      this.readyState = 1;
      if (fault !== 'timeout') queueMicrotask(() => this.onopen());
    }
    send(data) {
      stamps.push(now);
      sent.push(data);
      this.onmessage({data:'private'});
      this.onmessage({data});
      if (fault === 'disconnect') return this.onclose();
      if (fault === 'flood') {
        for (let i=0;i<50;i++) this.onmessage({data});
        return;
      }
      const replies = {2:['h#255'],4:['y#255'],7:['h#0','y#0'],9:['z#255','z#0']};
      for (const msg of replies[sent.length] || []) {
        if (msg === 'z#0') now += 800;
        if (fault !== 'missing') this.onmessage({data:'qa49e72b'+msg});
      }
    }
    close() { closed++; this.readyState = 3; }
  }
  vm.runInNewContext(script, {
    document:{getElementById:id=>nodes[id]}, location, WebSocket,
    AbortSignal, performance:{now:()=>now},
    fetch:async (path, opts) => {
      assert.equal(opts.method, undefined);
      assert.equal(opts.redirect,'error');
      reads.push(path);
      return {ok:true,text:async()=>JSON.stringify(path === '/info' ? info : group)};
    },
    setTimeout(fn,ms) {
      const token = {};
      timers.add(token);
      if (ms !== 18000 || fault === 'timeout') setImmediate(()=>{
        if (timers.delete(token)) { now += ms; fn(); }
      });
      return token;
    },
    clearTimeout:token=>timers.delete(token)
  });
  assert.equal(reads.length + opened, 0);
  await nodes.start.onclick();
  assert.equal(timers.size, 0);
  assert.equal(opened, closed);
  assert.ok(!nodes.log.textContent.includes('private'));
  if (!fault || fault === 'missing') {
    assert.deepEqual(reads, ['/info','/rewriter-0']);
    assert.deepEqual(sent, ['t#21','t#22','t#23','b#1','b#2','t#20','t#19','p#0','p#1'].map(v=>'qa49e72b'+v));
    assert.deepEqual(stamps, sent.map((_,i)=>i*350));
    assert.match(nodes.result.textContent, fault ? /Ошибка выходов/ : /совпал.*800 мс/);
    assert.equal(nodes.start.disabled, true);
  } else {
    assert.match(nodes.result.textContent, /Остановлено/);
    assert.equal(opened, ['timeout','disconnect','flood'].includes(fault) ? 1 : 0);
    if (fault === 'host') assert.equal(reads.length,0);
    assert.ok(sent.length <= 1);
  }
}

(async () => {
  for (const fault of ['', 'host', 'chip', 'version', 'mode', 'addr', 'delay', 'disconnect','timeout','flood','missing'])
    await run(fault);
  console.log('ReSender bench: 11 offline cases passed');
})().catch(error => {console.error(error); process.exitCode = 1;});
