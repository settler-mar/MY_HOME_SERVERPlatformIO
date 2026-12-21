import assert from 'node:assert/strict';
import { readFileSync } from 'node:fs';
import { importScenario, parseScenarioJSON, simulate } from '../src/dev/simulator.mjs';

function read(path) {
  return readFileSync(new URL(path, import.meta.url), 'utf8');
}
globalThis.WebSocket = class { constructor() { assert.fail('Real WebSocket'); } };
globalThis.XMLHttpRequest = class { constructor() { assert.fail('Real XHR'); } };
let fetches = 0;
globalThis.fetch = () => { fetches++; throw new Error('Network'); };
const rawGroup = '{"id":"rewriter-0","mode":["ls"],"mode_type":[1],"mode_param":[{"addr_out":"la","val":2}]}';
assert.equal(importScenario(parseScenarioJSON(rawGroup)).group.mode_param[0], '{"addr_out":"la","val":2}');
assert.throws(() => parseScenarioJSON(rawGroup.replace('"val":2','"addr_out":"lb"')), /Повтор/);
assert.throws(() => parseScenarioJSON(rawGroup.replace('"val":2','"val":9007199254740993')), /Число/);
assert.throws(() => parseScenarioJSON('[[0,"ls",9007199254740993]]'), /Число/);
const vectors = JSON.parse(read('../../tools/resender_events.json'));
const logicVectors = JSON.parse(read('../../tools/resender_logic.json'));
for (const { name, events, expected, operation, interval_ms, low, high } of vectors) {
  const group = { id: 'rewriter-0', mode: ['ls'], mode_type: [15],
    mode_param: [{ addr_out: 'lo', operation, interval_ms, low, high }] };
  verify(name, group, events.map(([ms, value]) => [ms, 'ls', value]), expected);
}
// An input on the TON deadline can arrive before or after the publication is sent.
const chain = { id: 'rewriter-0', mode: ['lin', 'lton'], mode_type: [15, 16],
  mode_param: [{ addr_out:'lton', operation:1, interval_ms:100 },
    { addr_out:'land', operation:0, input2:'lenable' }] };
for (const at of [99, 100, 101]) {
  for (const defer of [false, true]) {
    const test = simulate(chain, [[0, 'lenable', 1], [0, 'lin', 1], [at, 'lin', 0]], defer);
    test.advance(101);
    const pulses = at < 100 || (at === 100 && defer) ? [] : [[100,'land',255],[at,'land',0]];
    assert.deepEqual(test.commands.filter(row => row[1] === 'land'), pulses);
  }
}
function logicGroup(params) {
  return { id: 'rewriter-0', mode: ['la'], mode_type: [16],
    mode_param: [{ addr_out: 'lo', input2: 'lb', ...params }] };
}
for (const { name, events, expected, operation } of logicVectors) {
  verify(name, logicGroup({ operation }), events.map(([ms, port, value]) =>
    [ms, 'l' + port, port === 'reset' ? 'reset' : value]), expected);
}
function verify(name, group, events, expected) {
  const actual = [];
  let segment = [];
  function run() {
    if (!segment.length) return;
    const instance = simulate(importScenario(group).group, segment);
    instance.advance(segment.at(-1)[0]);
    actual.push(...instance.commands.map(([ms, , value]) => [ms, value]));
    segment = [];
  }
  for (const [ms, key, value] of events) {
    if (value === 'reset') run();
    else segment.push([ms, key, value]);
  }
  run();
  assert.deepEqual(actual, expected, name);
}

verify('preserve rate-limited input', { id: 'rewriter-0', mode: ['la'], mode_type: [15],
  mode_param: [{ addr_out: 'lo', operation: 8, interval_ms: 10 }] },
  [[0, 'la', 16777217], [9, 'la', 100], [10, 'la', 16777219]], [[0, 16777217], [10, 16777219]]);
verify('shared input equality', logicGroup({ operation: 7, input2: 'la' }),
  [[0, 'la', 0], [1, 'la', 1], [2, 'la', 0]], [[0, 255]]);
verify('shared input XOR', logicGroup({ operation: 2, input2: 'la' }),
  [[0, 'la', 0], [1, 'la', 1], [2, 'la', 0]], []);
verify('check and substitute both inputs', logicGroup({ operation: 0, check: '0', val: '1' }),
  [[0, 'la', 0], [1, 'lb', 1], [2, 'lb', 0]], [[2, 255]]);
verify('recover B and compare float32', logicGroup({ operation: 7 }),
  [[0, 'lb', 16777217], [1, 'la', 16777216], [2, 'lb', null], [3, 'lb', 0]], [[1, 255], [3, 0]]);
for (const bad of [{ operation: '1' }, { operation: 8 }, { operation: 1.1 }, { operation: true },
  { input2: 'mtest' }, { input2: 'l' }, { input2: null }, { input2: ['lb'] }]) {
  assert.throws(() => importScenario(logicGroup(bad)));
}

const group = { id: 'rewriter-0', mode: ['lkey', 'lkey', 'lsecond'], mode_type: [1, 2, 1],
  mode_param: ['{"addr_out":"lfirst","delay":100}', { addr_out: 'lsecond' }, { addr_out: 'lgpio', delay: 100 }] };
const events = [[0, 'lkey', 0], [0, 'lkey', 255], [1, 'lkey', null]];
const copy = importScenario({ group: { ...group, mode_href: ['https://external.invalid/'] }, events });
assert.equal(copy.group.mode_href[0], '#rewriter-0-1:id=0');
assert.deepEqual(importScenario(group).events, []);
const sim = simulate(copy.group, events);
sim.advance(100);
assert.equal(sim.values.get('lkey'), null);
assert.equal(sim.commands.length, 2);
sim.advance(101);
assert.deepEqual(sim.commands, [[0, 'lsecond', 255], [0, 'lsecond', 0],
  // delaySendLoopStart queues all four due writes before pub_value_t_send.
  [101, 'lfirst', 255], [101, 'lgpio', 0]]);
assert.throws(() => sim.advance(0));
const replay = simulate(group, events);
while (Number.isFinite(replay.next())) replay.advance(replay.next());
assert.deepEqual(sim.commands, replay.commands);

function fanout(keys, delay) {
  const model = simulate({ id: 'rewriter-0', mode: keys.map(() => 'lx'), mode_type: keys.map(() => 1),
    mode_param: keys.map((addr_out, val) => ({ addr_out, val, delay })) }, [[0, 'lx', 99]]);
  model.advance(delay ? delay + 1 : 0);
  return model.commands;
}
for (const delay of [0, 25]) {
  const ms = delay ? 26 : 0;
  assert.deepEqual(fanout(Array(65).fill('ly'), delay), [[ms, 'ly', 64]]);
  assert.deepEqual(fanout(['la', 'lb', 'la'], delay), [[ms, 'la', 2], [ms, 'lb', 1]]);
  const keys = Array.from({ length: 64 }, (_, i) => 'l' + i);
  // Even a full queue can replace an existing address in place.
  const full = fanout([...keys, 'l0'], delay);
  assert.equal(full.length, 64);
  assert.deepEqual(full[0], [ms, 'l0', 64]);
  const overflow = fanout([...keys, 'l64', 'l0'], delay);
  assert.equal(overflow.length, 66);
  assert.deepEqual(overflow.slice(-2), [[ms, 'l64', 64], [ms, 'l0', 65]]);
}
// A chained output replaces a pending command while the queue drains.
const cascade = simulate({ id: 'rewriter-0', mode: ['lx', 'lx', 'la'], mode_type: [1, 1, 2],
  mode_param: [{ addr_out: 'la' }, { addr_out: 'lb' }, { addr_out: 'lb' }] }, [[0, 'lx', 255]]);
cascade.advance(0);
assert.deepEqual(cascade.commands, [[0, 'la', 255], [0, 'lb', 0]]);
for (const type of [true, false, '1', [1], null, {}, 1.5]) {
  const invalid = { ...group, mode_type: [type, 2, 1] };
  assert.throws(() => importScenario(invalid));
  assert.deepEqual(simulate(invalid).skipped, [0]);
}

for (const invalid of [null, {}, { ...group, mode: ['lone'] }, { ...group, mode_type: [1, 2, 999] },
  { ...group, mode: ['mkey', 'lkey', 'lsecond'] },
  { ...group, mode_param: [group.mode_param[0], { addr_out: 'l"><img>' }, group.mode_param[2]] }]) {
  assert.throws(() => importScenario({ group: invalid, events }));
}
assert.throws(() => importScenario({ group, events: [[2, 'lx', 0], [1, 'lx', 1]] }));
assert.throws(() => importScenario({ group, events: [[2, 'lx', 'invalid']] }));
const unsupported = simulate({ ...group, mode_type: [999, 1, 1],
  mode_param: [{}, { addr_out: 'mout' }, { addr_out: 'lgpio', if_mode: ['<'] }] }, events);
unsupported.advance(999);
assert.deepEqual(unsupported.skipped, [0, 1, 2]);
assert.deepEqual(unsupported.commands, []);
for (const invalid of [{ operation: '1' }, { operation: 9 }, { operation: -1 }, { operation: 1.5 },
  { interval_ms: -1 }, { interval_ms: 2147483648 }, { interval_ms: '1' }, { interval_ms: 0.5 },
  { operation: 7, high: 0 }, { low: 1e60 }, { low: '0' }, { high: null }, { low: false },
  { low: 1, high: 1 + Number.EPSILON }]) {
  const bad = { id: 'rewriter-0', mode: ['lx'], mode_type: [15], mode_param: [{ addr_out: 'ly', ...invalid }] };
  assert.throws(() => simulate(bad));
  assert.throws(() => importScenario(bad));
}
const feedback = { id: 'rewriter-0', mode: ['lkey'], mode_type: [1], mode_param: [{ addr_out: 'lkey' }] };
const stable = simulate(feedback, events);
stable.advance(1);
assert.deepEqual(stable.commands, [[0, 'lkey', 0], [0, 'lkey', 255]]);
// Inversion alternates values, so the six-address repeat filter cannot stop this loop.
const loop = simulate({ ...feedback, mode_type: [2] }, events);
assert.throws(() => loop.advance(1));
assert.equal(loop.commands.length, 4096);
assert.throws(() => loop.advance(2));

const device = await import('data:text/javascript;base64,' + Buffer.from(read('../src/dev/device.js')).toString('base64'));
globalThis.location = new URL('http://127.0.0.1:8080/');
const storage = new Map();
globalThis.sessionStorage = {
  getItem: key => storage.get(key) ?? null,
  setItem: (key, value) => storage.set(key, value),
  removeItem: key => storage.delete(key)
};
const key = 'my-home.dev.rewriter-0';
const stored = { ...group, extra: { preserve: 'yes' } };
storage.set(key, JSON.stringify(stored));
let seen;
device.watchRules(data => { seen = data; });
await device.applyCopy(stored, copy.group);
assert.deepEqual(seen, copy.group);
await assert.rejects(device.applyCopy(stored, group));
assert.deepEqual(JSON.parse(storage.get(key)), copy.group);
device.setScenario('offline');
await assert.rejects(device.applyCopy(copy.group, stored));
device.setScenario('normal');
const save = sessionStorage.setItem;
sessionStorage.setItem = () => { throw new Error('quota'); };
await assert.rejects(device.applyCopy(copy.group, stored), /quota/);
assert.deepEqual(JSON.parse(storage.get(key)), copy.group);
sessionStorage.setItem = save;
await device.applyCopy(copy.group, stored);
assert.deepEqual(JSON.parse(storage.get(key)), stored);
device.selectDevice(copy.group);
await device.applyCopy(copy.group, group);
let response;
await device.request('/rewriter-0-2?id=1', '', raw => { response = JSON.parse(raw); });
assert.equal(response.addr_out, 'lsecond');
assert.deepEqual(JSON.parse(storage.get(key)), stored);
device.selectDevice(null);
for (const url of ['http://example.invalid/', 'ws://127.0.0.1:81/']) {
  await device.request(url, '', assert.fail, code => assert.equal(code, 403));
}
globalThis.location = new URL('http://example.invalid/');
await device.request('/values', '', assert.fail, code => assert.equal(code, 403));
assert.equal(fetches, 0);
console.log(vectors.length, 'event and', logicVectors.length, 'logic vectors, deterministic replay, isolation, conflicts and rollback passed');

// Optional DOM checks use the same external jsdom as test-signals-ui.cjs.
if (process.argv.includes('--ui')) {
  const { createRequire } = await import('node:module');
  const { JSDOM } = createRequire(import.meta.url)('jsdom');
  const dom = new JSDOM('<aside><select><option value="normal"></option><option value="offline"></option></select></aside>' +
    '<div class="world"><button class="signal" data-node="s:lgpio.4"></button></div>');
  globalThis.document = dom.window.document;
  globalThis.location = new URL('http://127.0.0.1:8080/');
  const url = source => 'data:text/javascript;base64,' + Buffer.from(source).toString('base64');
  const panel = await import(url(read('../src/dev/simulation-panel.js')
    .replace("'./device'", JSON.stringify(url(read('../src/dev/device.js'))))
    .replace("'./simulator.mjs'", JSON.stringify(new URL('../src/dev/simulator.mjs', import.meta.url)))));
  let changes = 0;
  globalThis.MutationObserver = dom.window.MutationObserver;
  const scenario = document.querySelector('aside select');
  panel.mountSimulation(document.querySelector('aside'), scenario, () => changes++);
  await new Promise(resolve => setTimeout(resolve, 0));
  const choice = document.querySelector('details select');
  const signal = document.querySelector('.world .signal');
  const [play, step, reset, replay] = document.querySelectorAll('.simulation button');
  const log = document.querySelectorAll('.simulation pre')[1];
  for (let i = 0; i < 5; i++) {
    document.querySelector('details').open = true;
    choice.selectedIndex = 1;
    choice.onchange();
    assert.ok(!document.querySelector('details').open);
    for (let n = 0; n < 3; n++) step.click();
    assert.equal(signal.dataset.simulation, 'SIM · 255');
    assert.match(log.textContent, /1000  lgpio.4  255/);
    assert.equal(document.querySelector('.last-command').textContent, '1000 мс · lgpio.4 · включён · 255');
    reset.click();
    assert.equal(signal.dataset.simulation, undefined);
    assert.equal(document.querySelector('.last-command').textContent, '');
    replay.click();
    assert.equal(play.textContent, 'Пауза');
    play.click();
    assert.equal(play.textContent, 'Пуск');
  }
  assert.equal(changes, 5);
  for (let i = 0; i < 6; i++) {
    const dialog = document.createElement('dialog');
    dialog.className = 'automation-editor';
    dialog.innerHTML = '<div class="tools"></div><div class="world"><button class="signal" data-node="s:lgpio.4"></button></div>';
    document.body.appendChild(dialog);
    panel.attachClock(dialog);
    assert.equal(scenario.disabled, true);
    choice.selectedIndex = 2;
    choice.onchange();
    assert.equal(choice.selectedIndex, 1);
    assert.match(dialog.querySelector('[role=status]').textContent, /завершите/);
    assert.ok(dialog.querySelector('.simulation > strong:first-of-type').textContent.includes('Симуляция'));
    reset.click();
    for (let n = 0; n < 3; n++) step.click();
    assert.equal(dialog.querySelector('.signal').dataset.simulation, 'SIM · 255');
    if (i % 2) dialog.dispatchEvent(new dom.window.Event('close'));
    dialog.remove();
    await Promise.resolve();
    assert.equal(document.querySelectorAll('aside + .simulation').length, 1);
    assert.equal(scenario.disabled, false);
  }
  choice.selectedIndex = 2;
  choice.onchange();
  for (let n = 0; n < 4; n++) step.click();
  assert.equal(log.textContent, '1400  lalarm  0\n700  lalarm  255');
  choice.selectedIndex = 3;
  choice.onchange();
  step.click();
  step.click();
  assert.equal(log.textContent, '301  lgpio.4  0\n0  lgpio.5  255');
  const area = document.querySelector('.simulation textarea');
  const upload = document.querySelector('.simulation input[type=file]');
  Object.defineProperty(upload, 'files', { value: [{size: 18, text: async () => '{"key":SECRET_42}'}] });
  await upload.onchange();
  assert.equal(document.querySelector('.simulation [role=status]').textContent, 'Некорректный JSON');
  assert.equal(document.body.textContent.includes('SECRET_42'), false);
  area.value = '{';
  area.oninput();
  replay.click();
  assert.equal(play.textContent, 'Пуск');
  assert.ok(document.querySelector('details').open);
  scenario.value = 'offline';
  scenario.dispatchEvent(new dom.window.Event('change'));
  step.click();
  assert.match(document.querySelector('[role=status]').textContent, /штатный/);
  assert.equal(fetches, 0);
  dom.window.close();
  console.log('Simulation panel controls, virtual devices and signal badges passed (DOM only)');
}

assert.throws(() => importScenario({id:'rewriter-0',mode:['lx'],mode_type:[1],
  mode_param:['{"addr_out":"ly","delay":1,"delay":2}']}), /Повтор ключа/);
