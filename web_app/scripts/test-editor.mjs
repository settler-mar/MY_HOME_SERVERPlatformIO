// Run from web_app with Node 18+. No network or real storage.
import assert from 'node:assert/strict';
import { readFileSync } from 'node:fs';
import { project, checkGroup, addressOK, ruleTypeAvailable } from '../src/editor.mjs';
import { buildCatalog } from '../src/signals.mjs';
import { buildDiagrams } from '../src/diagrams.mjs';
import { layout } from '../src/layout.mjs';
const original = JSON.parse(readFileSync(new URL('../public/rewriter-0', import.meta.url)));
const profile = group => ({ id: 'test', rules: [group], mqtt: 'disabled' });
const open = group => project(profile(group), group);
function roundTrip(group) {
  const raw = JSON.stringify(group);
  const model = open(group);
  const graph = model.graph();
  assert.deepEqual(graph.catalog, buildCatalog(profile(group)));
  assert.deepEqual(graph.diagrams, buildDiagrams(graph.catalog));
  assert.equal(JSON.stringify(model.snapshot()), raw);
  const ids = graph.diagrams.map(rule => rule.id);
  model.move(ids, ids[0], ids.length - 1, 63);
  const moved = model.graph();
  assert.equal(moved.diagrams.at(-1).id, ids[0]);
  const positions = model.positions();
  const second = open(group);
  second.restore(positions);
  assert.deepEqual(second.graph().diagrams, moved.diagrams);
  assert.equal(JSON.stringify(model.snapshot()), raw);
  assert.equal(model.dirty(), false);
  model.undo();
  assert.deepEqual(model.graph().diagrams, graph.diagrams);
  model.redo();
  assert.deepEqual(model.positions(), positions);
  model.arrange();
  assert.deepEqual(model.positions(), {});
  assert.equal(JSON.stringify(group), raw);
}
roundTrip(original);
const available = { id:'rewriter-0', mode:[], mode_type:[], mode_param:[], rs_types:0x2f01 };
assert.deepEqual(Array.from({length:16}, (_, i) => i + 1).filter(type => ruleTypeAvailable(available, type)),
  [1,9,10,11,12,14]);
const limited = open(available);
for (const type of [2,15,16]) assert.throws(() => limited.create(type), /отключён/);
assert.equal(limited.create(1),'rewriter-0-1:id=0');
assert.deepEqual(limited.snapshot().mode_type,[1]);
assert.equal(limited.snapshot().rs_types,available.rs_types);
for (const rs_types of [0,65536,'12033',null]) assert.throws(() => checkGroup({...available, rs_types}));
assert.throws(() => checkGroup({...available, mode:['la'], mode_type:[2], mode_param:[{}]}), /Недоступный/);

for (const count of [1, 10, 100, 1000]) {
  const mode = Array.from({length: count}, (_, i) => 'l' + i);
  const group = { id: 'rewriter-0', mode, mode_type: mode.map(() => 1),
    mode_param: mode.map((_, i) => ({ addr_out: 'l' + (i + 1) })) };
  roundTrip(group);
  console.log('Round trip', count);
}
const group = {
  id: 'rewriter-0', mode: ['la', 'la', 'm' + 'long/'.repeat(60)], mode_type: [10,1,222],
  mode_param: [{ input2: 'la', addr_out: 'lb', future: { name: 'A' } },
    ' { "addr_out": "lb", "tag":0 } ', { x: [0, null, false], addr_out: 'nvalue' }], extra: 'keep'
};
roundTrip(group);
for (const bad of [{mode:[null,'la','lb']}, {mode_param:['{',{},{}]}, {mode_type:[1]}, {mode_href:['#bad','','']}])
  assert.throws(() => checkGroup({...group, ...bad}));
for (const prefix of ['l','m','n','e']) {
  assert.equal(addressOK('mode', prefix+'x'), 'lm'.includes(prefix));
  assert.equal(addressOK('addr_out', prefix+'x'), true);
  assert.equal(addressOK('addr_out', prefix), false);
}
const model = open(group);
assert.throws(() => model.update(2,'la',{}), /Неизвестный/);
assert.throws(() => model.update(0,'nwrong',{}));
assert.throws(() => model.update(0,'la',{addr_out:'l '}));
model.update(0,'la',{ input2:'lc' });
assert.deepEqual(model.snapshot().mode_param[0], {...group.mode_param[0], input2:'lc'});
assert.equal(model.snapshot().mode_param[1],group.mode_param[1]);
model.update(1, 'la', {addr_out:''});
assert.ok(model.preview().errors.length);
model.undo();
model.update(1, 'lb', {addr_out:'la'});
assert.ok(model.preview().errors.some(e => e.includes('Цикл')));
model.undo();
const id = model.create(15, 1);
assert.equal(id,'rewriter-0-15:id=3');
assert.ok(model.preview().errors.length);
model.update(3,'lb',{addr_out:'lo',interval_ms:0});
assert.equal(JSON.parse(model.snapshot().mode_param[3]).interval_ms,0);
assert.throws(() => model.update(3,'lb',{interval_ms:2147483648}));
assert.throws(() => model.update(3,'lb',{low:1,high:1+1e-10}));
assert.deepEqual(model.preview().errors,[]);
const expected = model.snapshot();
let current = {...group, extra:'changed'};
function write(before, after) {
  if (JSON.stringify(before) !== JSON.stringify(current)) throw Error('conflict');
  current = after;
}
await assert.rejects(model.save(write), /conflict/);
await assert.rejects(model.save(() => { throw Error('quota'); }), /quota/);
assert.deepEqual(model.snapshot(), expected);
current = group;
await model.save(write);
assert.deepEqual(current, expected);
assert.equal(model.dirty(),false);
await model.save(write, true);
assert.deepEqual(current,group);
const sample = param => open({id:'rewriter-0', mode:['la'], mode_type:[9], mode_param:[param]});
const channels = sample({ values:['lx'], values_method:[1], values_out:['ly'] });
channels.update(0,'la',{values:['']});
assert.ok(channels.preview().errors.length);
const unsafe = sample('{"tag":9007199254740993}');
assert.throws(() => unsafe.update(0,'la',{delay:30}));
assert.equal(unsafe.dirty(),false);

const empty = open({id:'rewriter-0',mode:[],mode_type:[],mode_param:[]});
empty.create(16,2);
empty.update(0,'la',{addr_out:'lc'});
assert.ok(empty.preview().errors.length);
empty.update(0,'la',{input2:'lb'});
assert.deepEqual(empty.graph().diagrams[0].inputs,['la','lb']);
assert.match(empty.preview().chains[0],/la, lb → XOR → lrewriter-0-16:id=0, lc/);
assert.deepEqual(empty.preview().errors,[]);
empty.update(0,'la',{input2:'lc'});
assert.ok(empty.preview().errors.some(e=>e.includes('Цикл')));
empty.undo();
empty.create(15,8);
empty.update(1,'lc',{addr_out:'ld',interval_ms:0,operation:8});
assert.deepEqual(empty.preview().errors,[]);
assert.throws(()=>empty.update(0,'la',{operation:8}));

for (const raw of ['{"tag":1e-400}', '{"tag":0.1234567890123456789}', '{"tag":1,"tag":2}']) {
  const rule = sample(raw);
  assert.throws(() => rule.update(0,'la',{delay:2}));
  assert.equal(rule.snapshot().mode_param[0], raw);
}
for (const port of ['mabc','mabcd']) {
  const multi = sample({values:[port],values_method:[1],values_out:['lo']});
  multi.update(0,'la',{values_out:['mtest']});
  assert.equal(multi.preview().errors.length,port === 'mabc' ? 1 : 0);
  assert.equal(multi.preview().warnings.length,2);
}
for (const operation of [7,8,999]) {
  const rule = open({id:'rewriter-0',mode:['la'],mode_type:[16],mode_param:[{operation,input2:'lb'}]});
  rule.update(0,'la',{addr_out:'lc'});
  assert.equal(rule.preview().errors.length,operation === 7 ? 0 : 1);
}
assert.throws(() => open({id:'rewriter-0',mode:['la'],mode_type:[[1]],mode_param:[{}]}));
for (const key of ['input2','addr_out']) {
  const rule = open({id:'rewriter-0',mode:['la'],mode_type:[16],mode_param:[{input2:'lb',addr_out:'lc',[key]:['ld']}]});
  rule.update(0,'la',{delay:1});
  assert.ok(rule.preview().errors.length);
}
const scientific = sample('{"tag":1e-3}');
scientific.update(0,'la',{delay:5});
assert.equal(JSON.parse(scientific.snapshot().mode_param[0]).tag,0.001);
assert.throws(() => sample('{"tag":1e+400}').update(0,'la',{delay:6}), /Число/);

const deletion = open(original);
deletion.remove(0);
const renumbered = deletion.snapshot();
assert.deepEqual(renumbered.mode, original.mode.slice(1));
assert.deepEqual(renumbered.mode_type, original.mode_type.slice(1));
assert.deepEqual(renumbered.mode_name, original.mode_name.slice(1));
checkGroup(renumbered);
assert.equal(JSON.parse(renumbered.mode_param[0]).temp_addr, '');
assert.equal(JSON.parse(renumbered.mode_param[1]).temp_addr, '');
assert.equal(JSON.parse(renumbered.mode_param[3]).values[3], 'lrewriter-0-10:id=2.right');
assert.equal(JSON.parse(renumbered.mode_param[3]).values[6], '');
assert.ok(deletion.preview().errors.length);
assert.match(deletion.preview().chains[0],/Удалён #0 .* → /);
assert.ok(deletion.preview().changes.some(line => line.includes('Удалён блок #0')));
deletion.undo();
assert.deepEqual(deletion.snapshot(), original);
deletion.redo();
assert.deepEqual(deletion.snapshot(), renumbered);
deletion.undo();
deletion.disconnect(1, { from:'s:lrewriter-0-11:id=0', to:'r:rewriter-0-12:id=1' });
assert.equal(JSON.parse(deletion.snapshot().mode_param[1]).temp_addr, '');
assert.equal(deletion.snapshot().mode_param[2], original.mode_param[2]);
deletion.undo();
assert.throws(() => deletion.disconnect(0, { from:'r:rewriter-0-11:id=0', to:'s:lrewriter-0-11:id=0' }));
assert.equal(deletion.dirty(), false);

const foreign = { id:'rewriter-1', mode:['lrewriter-0-10:id=3.right'], mode_type:[1], mode_param:[{addr_out:'lz'}] };
const shared = project({ rules:[original, foreign] }, original);
assert.throws(() => shared.remove(1), /rewriter-1/);
assert.equal(shared.canUndo, false);
assert.deepEqual(shared.snapshot(), original);
shared.remove(4);
assert.equal(shared.snapshot().mode.length, 4);
assert.throws(() => open(group).remove(2));
const condition = open({ id:'rewriter-0', mode:['la','lb'], mode_type:[11,1],
  mode_param:[{}, {if_v1:['lrewriter-0-11:id=0.valid'],if_v2:['1'],if_mode:[1],addr_out:'lz'}] });
assert.throws(() => condition.remove(0), /условие/);
assert.equal(condition.dirty(), false);

const single = { id:'rewriter-0', mode:['la'], mode_type:[1], mode_param:[{addr_out:'lb', extra:[false,null]}] };
const last = open(single);
for (const edge of [{from:'s:la', to:'r:rewriter-0-1:id=0'}, {from:'r:rewriter-0-1:id=0', to:'s:lb'}]) {
  last.disconnect(0, edge);
  assert.ok(last.preview().errors.length);
  assert.deepEqual(last.snapshot().mode_param[0].extra, [false,null]);
  last.undo();
  assert.deepEqual(last.snapshot(), single);
}
last.remove(0);
assert.deepEqual(last.graph().diagrams, []);
assert.deepEqual(last.preview().errors, []);
current = single;
await last.save(write);
assert.deepEqual(current.mode, []);
await last.save(write, true);
assert.deepEqual(current, single);

const pair = { id:'rewriter-0', mode:['la','lb'], mode_type:[1,1],
  mode_param:[{addr_out:'lx'}, {addr_out:'ly', values:['lrewriter-0-1:id=0']}], custom:{ edition:7 } };
const shifted = open(pair);
const stored = { 'rewriter-0-1:id=1':{ row:1, x:64 } };
shifted.restore(stored);
shifted.remove(0);
assert.equal(shifted.positions()['rewriter-0-1:id=0'].x, 64);
assert.deepEqual(shifted.snapshot().custom, pair.custom);
assert.deepEqual(shifted.snapshot().mode_param[0], pair.mode_param[1]);
for (let i = 0; i < 50; i++) shifted.move([], 'rewriter-0-1:id=0', 0, i);
current = pair;
await shifted.save(write);
await shifted.save(write, true);
assert.deepEqual(current, pair);
assert.deepEqual(shifted.positions(), stored);

// The firmware numbers only active channels. Removing the first must not redirect a listener.
const fan = { id:'rewriter-0', mode:['la','lrewriter-0-9:id=0.ch_0'], mode_type:[9,1],
  mode_param:[{values:['lx','ly'],values_method:[1,1],values_out:['ls','lt']},{addr_out:'ld'}] };
const linked = open(fan);
assert.throws(() => linked.disconnect(0, {from:'r:rewriter-0-9:id=0',to:'s:ls'}));
assert.throws(() => linked.update(0, 'la', {values_out:['','lt']}));
assert.deepEqual(linked.snapshot(), fan);
const indirect = open({ id:fan.id, mode:[...fan.mode,'lf'], mode_type:[9,1,1],
  mode_param:[{...fan.mode_param[0],values_out:['lrewriter-0-1:id=2','lt']},fan.mode_param[1],{addr_out:'lk'}] });
assert.throws(() => indirect.remove(2));
assert.equal(indirect.dirty(), false);
const remote = { ...foreign, mode:[fan.mode[1]] };
const emitter = sample(fan.mode_param[0]).snapshot();
const split = project({ rules:[emitter, remote] }, emitter);
assert.throws(() => split.disconnect(0, {from:'r:rewriter-0-9:id=0',to:'s:ls'}));
split.disconnect(0, {from:'r:rewriter-0-9:id=0',to:'s:lt'});
assert.deepEqual(split.snapshot().mode_param[0].values_out, ['ls','']);
const independent = sample(fan.mode_param[0]);
independent.disconnect(0, {from:'r:rewriter-0-9:id=0',to:'s:ls'});
assert.deepEqual(independent.snapshot().mode_param[0].values_out, ['', 'lt']);
const repeated = open({ ...single, mode_type:[10], mode_param:[{addr_out:'lx', out_left:'lx'}] });
assert.throws(() => repeated.disconnect(0, {from:'r:rewriter-0-10:id=0',to:'s:lx'}));
assert.equal(repeated.dirty(), false);
const futureBlock = open({ id:single.id, mode:['la','lb'], mode_type:[11,99],
  mode_param:[{}, {future:'lrewriter-0-11:id=0'}] });
assert.throws(() => futureBlock.remove(0));
const oldTds = open({ ...single, mode_type:[12] });
oldTds.update(0,'lc',{});
assert.deepEqual(oldTds.preview().errors, []);
const escaped = { ...foreign, mode_type:[12], mode_param:[String.raw`{"temp_addr":"\u006crewrit\u0065r-0-11:id=0"}`] };
assert.throws(() => project({ rules:[original,escaped] },original).remove(0), /rewriter-1/);
const ntc = { id:single.id, mode:['la','lb'], mode_type:[11,11], mode_param:[{},{}] };
const measured = project({rules:[ntc], values:[
  {data:[{code:'rewriter-0-11:id=0',title:'Old',val:17}]},
  {code:'rewriter-0-11:id=1',title:'Next',val:22}
]}, ntc);
measured.remove(0);
assert.ok(!measured.graph().catalog.nodes.some(node => node.value != null || node.address.endsWith(':id=1')));
measured.undo();
assert.equal(measured.graph().catalog.nodes.find(node => node.title === 'Old').value, 17);

// Another browser can add a cross-group reference after this profile was loaded.
const referencePair = { id:'rewriter-0', mode:['la','lb'], mode_type:[1,1], mode_param:[{addr_out:'lx'},{addr_out:'ly'}] };
const other = { id:'rewriter-1', mode:[], mode_type:[], mode_param:[] };
const multi = project({rules:[referencePair,other]}, referencePair);
let writes = 0;
const commit = async (base,next) => { writes++; return next; };
multi.remove(0);
assert.match(multi.preview().errors.join(' '), /других групп/);
await assert.rejects(multi.save(commit));
multi.create(1);
multi.update(1,'lc',{addr_out:'lz'});
await assert.rejects(multi.save(commit));
assert.equal(writes,0);
const append = project({rules:[referencePair,other]},referencePair);
append.update(0,'la',{addr_out:'lnew'});
await append.save(commit);
await append.save(commit,true);
append.create(1);
append.update(2,'lc',{addr_out:'lz'});
await append.save(commit);
assert.equal(append.canRestore,false);
await assert.rejects(append.save(commit,true));
assert.equal(writes,3);
console.log('Editor checks passed');
