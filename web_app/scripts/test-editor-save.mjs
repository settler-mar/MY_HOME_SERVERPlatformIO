// Node 18+. In-memory ESP replies. No device requests.
import assert from 'node:assert/strict'
import { project } from '../src/editor.mjs'
import { openStore } from '../src/editor-save.mjs'

const json = JSON.stringify;
const first = { type: 15, addr: 'la', param: '{"operation":1,"interval_ms":0,"addr_out":"lb","future":false}', ext: 42 };
const second = { type: 16, addr: 'lc', param: { input2: 'ld', addr_out: 'le', tag: [0,null] }, note: 'ё' };
const original = json({ configs: [first, second], owner: { future: true } }, null, 2) + '\n';

function normalized(raw) {
  const file = JSON.parse(raw || '[]');
  const rows = Array.isArray(file) ? file : file.configs;
  return {
    id: 'rewriter-0', mode: rows.map(row => row.addr), mode_type: rows.map(row => row.type),
    mode_param: rows.map(row => {
      const data = typeof row.param === 'string' ? JSON.parse(row.param) : structuredClone(row.param);
      if (row.type === 3) {
        for (const key of ['in_min','in_max','out_min','out_max'])
          if (data[key] !== undefined && data[key] !== '') data[key] = Number(data[key]).toFixed(6);
      }
      delete data.future;
      delete data.tag;
      if (!data.delay) delete data.delay;
      return json({ ...([15,16].includes(row.type) ? {operation:0} : {}), ...(row.type === 15 ? { low: 0, high: 1, interval_ms: 1000 } : {}), ...data });
    })
  };
}

function device(raw = original) {
  const state = { raw, posts: 0, reads: 0 };
  const group = normalized(raw);
  state.model = project({ rules: [group], mqtt: 'disabled' }, group);
  const reply = (text, status = 200) => ({ status, ok: status === 200, text: async () => text });
  state.open = () => openStore(group, async (path, options) => {
    assert.equal(options.cache, 'no-store');
    assert.equal(options.redirect, 'error');
    if (options.method === 'POST') {
      state.posts++;
      assert.equal(path, '/rewriter-0');
      const body = options.body;
      assert.deepEqual([...body.keys()], ['editor','editor_before','editor_after']);
      assert.equal(body.get('editor'), '1');
      if (body.get('editor_before') !== state.raw) return reply('',409);
      if (state.reject) return reply('',state.reject);
      state.raw = body.get('editor_after');
      if (state.fault === 'abort') throw Error('offline');
      if (state.fault === 'reply') return reply('{}');
      return reply('RS1\n' + state.raw);
    }
    state.reads++;
    if (path === '/rewriter-0?editor=1') {
      if (state.fault === 'partial') return reply('RS1\n' + state.raw,206);
      if (state.fault === 'legacy') return reply(json(group));
      if (state.fault === 'snapshot' && state.posts) return reply('RS1\n[]');
      return reply('RS1\n' + state.raw);
    }
    assert.equal(path, '/rewriter-0');
    const live = normalized(state.raw);
    if (state.fault === 'live') live.mode_param[0] = '{"addr_out":"lwrong"}';
    if (state.fault === 'late' && state.posts)
      live.mode_param[0] = json({ ...JSON.parse(live.mode_param[0]), delay:120000 });
    return reply(json(live));
  });
  return state;
}

// A hidden field outside or inside the parameters must survive an index change.
const d = device();
const save = await d.open();
d.model.remove(0);
d.model.update(0, 'lf', { addr_out: 'lg', delay: 0 });
await d.model.save(save);
assert.equal(d.posts,1);
assert.equal(d.reads,4);
assert.deepEqual(JSON.parse(d.raw), { configs: [
  { ...second, addr: 'lf', param: { ...second.param, addr_out: 'lg', delay: 0 } }
], owner: { future: true } });
assert.deepEqual(d.model.snapshot(),normalized(d.raw));
await d.model.save(save, true);
assert.equal(d.raw,original);
assert.equal(d.posts,2);
assert.ok(!d.model.canRestore);
d.model.update(0, 'la', { addr_out: 'lA+B&%=' });
await d.model.save(save);
const row = JSON.parse(d.raw).configs[0];
assert.equal(row.ext,42);
assert.equal(row.param,first.param.replace('"lb"', '"lA+B&%="'));
assert.deepEqual(JSON.parse(d.raw).configs[1],second);

for (const raw of ['', '[]', '{"configs":[],"future":false}']) {
  const empty = device(raw);
  const write = await empty.open();
  empty.model.create(15,3);
  empty.model.update(0,'ltest',{ addr_out:'lout', interval_ms:0 });
  await empty.model.save(write);
  assert.deepEqual(empty.model.snapshot(),normalized(empty.raw));
  await empty.model.save(write,true);
  assert.equal(empty.raw,raw || '[]');
}

// A file changed through /edit may no longer match the running rules.
for (const [type, extra] of [
  [1,{delay:120000}], [1,{check:'0'}], [1,{val:'1'}], [1,{unit:'W'}], [1,{publish_value:1}],
  [1,{if_v1:['lx'],if_v2:['1'],if_mode:['=']}], [1,{is_or:1}], [12,{temp_addr:'lz'}],
  [15,{operation:1}], [15,{interval_ms:0}], [16,{input2:'lc'}], [6,{var_b:5}], [14,{depth:8}]
]) {
  const rule = fields => json([{ type, addr:'la', param:{addr_out:'lb', ...fields} }]);
  for (const reverse of [true,false]) {
    const esp = device(rule(reverse ? extra : {}));
    esp.raw = rule(reverse ? {} : extra);
    await assert.rejects(esp.open(),/изменилась/);
    assert.equal(esp.posts,0);
  }
}
const zero = device(json([{type:1,addr:'la',param:{delay:0,addr_out:'lb',future:true}}]));
const saveZero = await zero.open();
zero.model.update(0,'la',{delay:5});
await zero.model.save(saveZero);
assert.deepEqual(JSON.parse(zero.raw)[0].param,{delay:5,addr_out:'lb',future:true});

for (const [from,to] of [['','lb'],['lb',''],['lb','lc']]) {
  const params = { values:['la'], values_out:[from], values_mode:[0], values_method:[0], values_method_fix_value:[0] };
  const esp = device(json([{type:9,addr:'lin',param:params}]));
  const write = await esp.open();
  esp.model.update(0,'lin',{values_out:[to]});
  if (from && to) {
    await esp.model.save(write);
    assert.equal(JSON.parse(esp.raw)[0].param.values_out[0],to);
  } else {
    await assert.rejects(esp.model.save(write),/обычную форму/);
    assert.equal(esp.posts,0);
  }
}

// getParams() presents a placeholder even for a file with no channel arrays.
const blank = { values:[''], values_out:[''], values_mode:[0], values_method:[0], values_method_fix_value:[0] };
const channel = device(json([{type:9,addr:'lin',param:blank}]));
channel.raw = json([{type:9,addr:'lin',param:{}}]);
const writeChannel = await channel.open();
channel.model.update(0,'lin',{values_out:['lnew']});
await assert.rejects(channel.model.save(writeChannel),/обычную форму/);
assert.equal(channel.posts,0);

const remote = device();
const write = await remote.open();
remote.raw = original + ' ';
remote.model.update(0,'la',{addr_out:'lw'});
await assert.rejects(remote.model.save(write),/изменилась.*Экспорт копии JSON/);
assert.equal(remote.raw,original + ' ');
assert.ok(remote.model.dirty());
await assert.rejects(remote.model.save(write),/изменилась.*Экспорт копии JSON/);
assert.equal(remote.posts,1);

for (const fault of ['abort','snapshot','live','reply','late']) {
  const esp = device();
  const write = await esp.open();
  esp.model.update(0,'la',{ interval_ms:5 });
  esp.fault = fault;
  await assert.rejects(esp.model.save(write),/не подтверждена/);
  assert.ok(esp.model.dirty());
  await assert.rejects(esp.model.save(write),/не подтверждена/);
  assert.equal(esp.posts,1);
}

for (const fault of ['legacy','live','partial']) {
  const esp = device();
  esp.fault = fault;
  await assert.rejects(esp.open(),/не поддерживает|изменилась|HTTP 206/);
  assert.equal(esp.posts,0);
}

for (const raw of [
  '{', '[]', json([first,{...second,type:77}]), json([first, {...second, addr:'lx'}]),
  json([{...first,param:'{"addr_out":"lb","addr_out":"lx"}'},second]),
  json([{...first,param:'{"tag":9007199254740993}'},second]),
  json({ configs:[first,second], huge:'ю'.repeat(1000) })
]) {
  const esp = device();
  esp.raw = raw;
  await assert.rejects(esp.open());
  assert.equal(esp.posts,0);
}
const hidden = device(json([first,{ ...second, note: 'lrewriter-0-15:id=0' }]));
const protectedWrite = await hidden.open();
hidden.model.remove(0);
await assert.rejects(hidden.model.save(protectedWrite), /Скрытая ссылка/);
assert.equal(hidden.posts,0);

// Compact type 9 settings expand on the ESP when it returns the live form.
const channels = Array.from({ length:8 }, (_, i) => ({ type:9, addr:'l'+String(i).repeat(90), param:'{}' }));
assert.ok(json(channels).length < 2048);
await assert.rejects(device(json(channels)).open(), /слишком велика/);
const compact = device(json(channels.slice(0,7).map((r,i) => ({ ...r, addr:'l'+i }))));
const writeCompact = await compact.open();
compact.model.update(0,channels[0].addr,{});
await assert.rejects(compact.model.save(writeCompact), /слишком велика/);
assert.equal(compact.posts,0);
for (const key of ['codes','codes_in','codes_count','codes_pause']) {
  const codes = count => device(json([{ type:8, addr:'la', param:{ [key]:Array(count).fill(1) } }]));
  await codes(10).open();
  await assert.rejects(codes(11).open(), /больше 10 кодов/);
}

const large = device('');
const largeWrite = await large.open();
for (let i=0; i<9; i++) {
  large.model.create(15);
  large.model.update(i, 'lin'+i, {addr_out:'lout'+i});
}
await assert.rejects(large.model.save(largeWrite),/8 правил/);
assert.equal(large.posts,0);

// A six-decimal GET must not round or retype the stored bounds.
for (const bound of [1,'1','1.000000','1e0',0,'-0.125000']) {
  const row = {addr:'la',type:3,param:{in_min:-2,in_max:bound,out_min:'0',out_max:100,addr_out:'lb'}};
  const esp = device(json([row]));
  const write = await esp.open();
  esp.model.update(0,'la',{addr_out:'lc'});
  await esp.model.save(write);
  assert.deepEqual(JSON.parse(esp.raw)[0].param,{...row.param,addr_out:'lc'});
  await esp.model.save(write,true);
  assert.equal(esp.raw,json([row]));
}
for (const bound of ['1.0000001','1.00000000000000001','1x',' 1','0.00000001']) {
  const esp = device(json([{addr:'la',type:3,param:{in_min:0,in_max:bound,addr_out:'lb'}}]));
  await assert.rejects(esp.open(),/изменилась/);
  assert.equal(esp.posts,0);
}
console.log('ESP editor: protected save, exact restore, hidden fields, limits, stale or uncertain writes, unsupported firmware OK');
