// Проверить RS2 на копии файлов и ответов ESP. Сеть не используется.
import assert from 'node:assert/strict'
import { checkGroup, project } from '../src/editor.mjs'
import { openStore } from '../src/editor-save.mjs'

const json = JSON.stringify;
const row = (addr, addr_out) => ({ addr, type: 1, param: { addr_out } });
const irq = { addr:'ls', type:9, param:{ values:['la','lb',''], values_out:['ly','lz',''], values_method:[1,2,0] } };
const initial = [row('la','lx'),irq,row('lrewriter-0-9:id=3.ch_63','lw')];

function device(rows = initial, slots = [8,3,7], next = 10) {
  const state = { raw:json(rows), slots, next, revision:1, posts:0 };
  function group() {
    const data = JSON.parse(state.raw);
    return {
      id:'rewriter-0', mode:data.map(r=>r.addr), mode_type:data.map(r=>r.type),
      mode_param:data.map(r=>typeof r.param==='string' ? r.param : json(r.param)), mode_href:data.map((r,i)=>'#rewriter-0-'+r.type+':id='+state.slots[i]),
      rs_revision:String(state.revision).padStart(8,'0'), rs_next:state.next,
      rs_channels:data.some(r=>r.type===9) ? {3:[63,0]} : {}
    };
  }
  const base = group();
  state.model = project({ rules:[base], values:[{ code:'rewriter-0-1:id=8',val:0 },{ code:'rewriter-0-9:id=3.ch_63',val:42 }] },base);
  state.open = () => openStore(base, async (path, {method, body}) => {
    if (path === '/rewriter-0?editor=2') return new Response('RS2\n'+state.raw);
    assert.equal(path,'/rewriter-0');
    if (method !== 'POST') return Response.json(group());
    state.posts++;
    assert.equal(body.get('editor'),'2');
    assert.equal(body.get('editor_before'),state.raw);
    assert.deepEqual([...body.keys()].sort(),['editor','editor_after','editor_before','editor_slots','rs_revision']);
    if (body.get('rs_revision') !== group().rs_revision) return new Response('',{status:409});
    const ids = body.get('editor_slots');
    state.slots = ids ? ids.split(',').map(Number) : [];
    state.next = Math.max(state.next,...state.slots.map(id=>id+1));
    state.raw = body.get('editor_after');
    if (state.fault !== 'revision') state.revision++;
    if (state.fault === 'slots') state.slots.reverse();
    if (state.fault === 'next') state.next++;
    return new Response('RS2\n'+state.raw);
  });
  return state;
}

const esp = device();
const model = esp.model;
const group = model.snapshot();
checkGroup(group);
for (const patch of [{rs_next:8},{rs_next:257},{rs_revision:''},{mode_href:undefined},
  {mode_href:group.mode_href.with(1,'#rewriter-0-9:id=8')},{mode_href:group.mode_href.with(0,'#rewriter-0-1:id=08')},
  {rs_channels:{}},{rs_channels:{3:[0,0]}},{rs_channels:{3:[0,64]}},{rs_channels:{3:[1,2],4:[]}}])
  assert.throws(()=>checkGroup({...group,...patch}));
assert.equal(model.row('rewriter-0-1:id=8'),0);
assert.equal(model.row('rewriter-0-1:id=0'),-1);
const write = await esp.open();
model.remove(0);
assert.equal(model.row('rewriter-0-9:id=3'),0);
assert.deepEqual(model.snapshot().mode_href,group.mode_href.slice(1));
assert.deepEqual(model.preview().errors,[]);
assert.equal(model.preview().changes.length,1);
assert.match(model.preview().changes[0],/#8/);
assert.equal(model.graph().catalog.nodes.find(n=>n.address==='lrewriter-0-9:id=3.ch_63').value,42);
assert.ok(!model.graph().catalog.nodes.some(n=>n.address==='lrewriter-0-1:id=8'));
assert.ok(model.graph().diagrams[0].outputs.includes('lrewriter-0-9:id=3.ch_0'));
assert.match(model.graph().diagrams[0].transforms[0],/^ch_63 /);
assert.match(model.graph().diagrams[0].transforms[1],/^ch_0 /);
assert.throws(()=>model.update(0,'ls',{values:['lx','lb','']}),/обычную форму/);
assert.throws(()=>model.update(0,'ls',{values_out:['','lz','']}),/обычную форму/);
model.undo();
assert.deepEqual(model.snapshot(),group);
model.redo();
await model.save(write);
assert.deepEqual(esp.slots,[3,7]);
assert.equal(model.canRestore,false);
await assert.rejects(model.save(write,true),/недоступна/);
model.disconnect(1,{from:'s:lrewriter-0-9:id=3.ch_63',to:'r:rewriter-0-1:id=7'});
assert.equal(model.snapshot().mode[1],'');
model.update(1,'lt',{addr_out:'lr'});
await model.save(write);
assert.deepEqual(esp.slots,[3,7]);
await model.save(write,true);
assert.deepEqual(esp.slots,[3,7]);
assert.equal(model.create(1),'rewriter-0-1:id=10');
assert.equal(model.create(2),'rewriter-0-2:id=11');
model.remove(2);
assert.equal(model.row('rewriter-0-2:id=10'),2);
model.update(2,'lu',{addr_out:'lv'});
await model.save(write);
assert.deepEqual(esp.slots,[3,7,10]);
await model.save(write,true);
assert.deepEqual(esp.slots,[3,7]);
assert.equal(model.create(1),'rewriter-0-1:id=11');
assert.equal(esp.posts,5);

const last = device([],[],255);
const save = await last.open();
assert.equal(last.model.create(1),'rewriter-0-1:id=255');
assert.throws(()=>last.model.create(1),/нет свободных/i);
assert.equal(JSON.parse(last.model.snapshot().mode_param[0]).addr_out,'lrewriter-0-1:id=255');
assert.throws(()=>last.model.disconnect(0,{from:'r:rewriter-0-1:id=255',to:'s:lrewriter-0-1:id=255'}),/Встроенный выход/);
last.model.update(0,'la',{addr_out:'lb'});
await last.model.save(save);
last.model.remove(0);
await last.model.save(save);
assert.deepEqual(last.slots,[]);
assert.throws(()=>last.model.create(1),/нет свободных/i);

const changed = device();
changed.revision++;
await assert.rejects(changed.open(),/изменилась/);
for (const fault of ['revision','slots','next','stale']) {
  const board = device();
  const commit = await board.open();
  board.fault = fault;
  if (fault==='stale') board.revision++;
  board.model.update(0,'la',{addr_out:'lj'});
  await assert.rejects(board.model.save(commit),/изменилась|не подтверждена/);
  await assert.rejects(board.model.save(commit),/изменилась|не подтверждена/);
  assert.equal(board.posts,1);
}
const hidden = device([row('la','lb'),{...row('lc','ld'),opaque:'lrewriter-0-1:id=8'}],[8,7]);
const protect = await hidden.open();
hidden.model.remove(0);
await assert.rejects(hidden.model.save(protect),/Скрытая ссылка/);
assert.equal(hidden.posts,0);
for (const name of ['feedback','next_addr','error_addr','addr_out','future']) {
  const dependency = row('lc','ld');
  dependency.param[name] = 'lrewriter-0-1:id=8';
  const dependent = device([row('la','lb'),dependency],[8,5]);
  assert.throws(()=>dependent.model.remove(0),/lrewriter-0-1:id=8/);
  assert.equal(dependent.model.dirty(),false);
}
const draft = device([row('la','lb')],[5]).model;
draft.create(1);
const tail = draft.create(1);
draft.update(0,'l'+tail,{});
draft.remove(1);
assert.equal(draft.snapshot().mode[0],'lrewriter-0-1:id=10');
assert.throws(()=>draft.remove(1),/lrewriter-0-1:id=10/);
draft.undo();
assert.equal(draft.snapshot().mode[0],'l'+tail);
for (const key of ['feedback','next_addr','error_addr']) {
  for (const id of [0,1]) {
    const ref = 'lrewriter-0-1:id=' + id;
    const legacy = { id:'rewriter-0', mode:['la','lc'], mode_type:[1,1],
      mode_param:[{addr_out:'lb'},{addr_out:'ld',[key]:ref}] };
    const model = project({rules:[legacy]},legacy);
    assert.throws(()=>model.remove(0),new RegExp(ref));
    assert.deepEqual(model.snapshot(),legacy);
  }
}

if (process.argv.includes('--dom')) {
  const { createRequire } = await import('node:module');
  const require = createRequire(import.meta.url);
  const { JSDOM } = require('jsdom');
  const { window } = new JSDOM('<main></main>',{url:'http://example.invalid/'});
  try {
    for (const key of ['window','document','localStorage','location','Event','Option']) global[key] = window[key];
    process.env.NODE_ENV = 'test';
    const { openEditor } = require('../src/randers/editor.js');
    const canvas = (el, diagrams, signals, routes, rules, filter, view) => view.editor.select(diagrams[1]);
    openEditor(document.querySelector('main'),{rules:[group]},canvas,null,()=>{},
      {selected:'r:rewriter-0-9:id=3'},'inspect');
    const fields = [...document.querySelectorAll('.inspector [name=values], .inspector [name=values_out]')];
    assert.deepEqual(fields.map(el=>el.parentNode.textContent),['Вход 63','Выход 63','Вход 0','Выход 0']);
    assert.ok(fields.every(el=>el.readOnly && el.disabled));
  } finally { window.close(); }
}
console.log('RS2. Проверены номера правил и каналов, резерв, откат, ревизия и отказ записи.');
