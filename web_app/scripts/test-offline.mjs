// Run with Node 18+ from web_app. No server or device is required.
import assert from 'node:assert/strict';
import { readFileSync } from 'node:fs';
import { setTimeout as wait } from 'node:timers/promises';
import config from '../webpack.config.js';

const server = config.devServer;
assert.equal(server.host, '127.0.0.1');
const guard = server.setupMiddlewares([])[0];
for (const [path, expected] of Object.entries({
  '/config': 404, '//config': 404, '/%63onfig': 404, '/wifi.json': 404,
  '/a/..%2Fwifi.json': 404, '/%fg': 400, '/pages/config.json': 200, '/values': 200
})) {
  let status;
  guard({ path }, { sendStatus: code => status = code }, () => status = 200);
  assert.equal(status, expected, path);
}

const source = readFileSync(new URL('../src/dev/device.js', import.meta.url));
const device = await import('data:text/javascript;base64,' + source.toString('base64'));
globalThis.location = new URL('http://127.0.0.1:8080/');
globalThis.WebSocket = { CONNECTING: 0, OPEN: 1, CLOSED: 3 };
const storage = new Map();
globalThis.sessionStorage = {
  getItem: key => storage.get(key) ?? null,
  setItem: (key, value) => storage.set(key, value),
  removeItem: key => storage.delete(key)
};
const requests = [];
globalThis.fetch = async (url, options) => {
  requests.push(url);
  const target = new URL(url);
  assert.equal(target.origin, location.origin);
  assert.equal(options.redirect, 'error');
  assert.ok(['/values', '/rewriter-0'].includes(target.pathname));
  return new Response(readFileSync(new URL('../public' + target.pathname, import.meta.url)));
};

async function read(url, body = '', expected = 200) {
  let status, response;
  await device.request(url, body, text => {
    status = 200;
    response = JSON.parse(text);
  }, code => { status = code; });
  assert.equal(status, expected, url);
  return response;
}

for (const url of ['//external.invalid/values', 'https://external.invalid/', 'http://127.0.0.1:81/']) {
  await read(url, '', 403);
}
assert.equal(requests.length, 0);
assert.equal((await read('/status')).cpu_percent[0], 0);
const relay = async () => Number((await read('/values')).find(item => item.code === 'demo.relay').val);
assert.equal(await relay(), 0);
const socket = device.openSocket();
await wait(5);
assert.ok(device.connected());
const echo = [];
socket.onmessage = event => echo.push(event.data);
socket.send('demo.relay#1');
await wait(5);
assert.deepEqual(echo, ['demo.relay#1']);
assert.equal(await relay(), 1);

const rules = await read('rewriter-0');
const form = new URLSearchParams({ id: rules.id });
for (const key of ['mode', 'mode_type', 'mode_param']) {
  for (const value of rules[key]) form.append(key + '[]', value);
}
assert.deepEqual(await read('/rewriter-0', 'mode[]=ignored'), rules);
form.set('mode[]', 'ldemo.relay');
form.set('mode_type[]', '1');
form.set('mode_param[]', '{}');
const saved = await read(location.origin + '/rewriter-0', form.toString());
assert.deepEqual(saved.mode, ['ldemo.relay']);
assert.deepEqual((await read('/rewriter-0')).mode, ['ldemo.relay']);
const stored = await read('/rewriter-0');
const groupPost = (type, params) => new URLSearchParams({
  id: rules.id, mode: 'lin', mode_type: type, mode_param: JSON.stringify(params)
});
for (const [type, params] of [
  ['15x', {}], ['0', {}], ['17', {}], ['256', {}], ['1e1', {}],
  [15, { operation: 9 }], [15, { operation: '2' }], [15, { operation: null }],
  [15, { if_v1: Array(11), if_v2: Array(11), if_mode: Array(11) }],
  [15, { interval_ms: -1 }], [15, { interval_ms: 2147483648 }], [15, { interval_ms: 1.2 }],
  [15, { low: 2, high: 1 }], [15, { low: '0' }], [15, { high: 1e40 }],
  [15, { low: 1, high: 1.00000001 }], [16, { operation: 8 }], [16, { input2: 'z!' }],
  [16, { input2: 'l' }], [16, { input2: 'mabc de' }], [16, { input2: null }]
]) {
  await read('/rewriter-0', groupPost(type, params), 400);
  assert.deepEqual(await read('/rewriter-0'), stored);
}
const mixed = groupPost(15, { operation: 8, interval_ms: 2147483647, extra: 'keep' });
mixed.append('mode[]', 'lb');
mixed.append('mode_type[]', '16');
mixed.append('mode_param[]', '{"operation":7,"input2":""}');
for (const key of ['mode', 'mode_type', 'mode_param']) mixed.append(key + '[]', '');
await read('/rewriter-0', mixed);
const pair = await read('/rewriter-0');
assert.deepEqual(pair.mode_type, [15, 16]);
assert.deepEqual(pair.mode, ['lin', 'lb']);
await read('/rewriter-0-15x', 'id=0&type=15', 400);
assert.deepEqual(await read('/rewriter-0'), pair);
for (const bad of ['id=&type=15', 'id=0.0&type=15', 'id=256&type=15', 'id=0&type=15&low=',
  'id=0&type=15&operation=0b10', 'id=0&type=15&interval_ms=1%20',
  'id=0&type=15&operation=', 'id=0&type=15&interval_ms=0.1', 'id=0&type=15&operation=9',
  'id=0&type=15&low=1&high=1.00000001', 'id=0&type=15&interval_ms=2147483648']) {
  await read('/rewriter-0-15', bad, 400);
  assert.deepEqual(await read('/rewriter-0'), pair);
}
await read('/rewriter-0-16', 'id=1&type=16&input2=z!', 400);
assert.deepEqual(await read('/rewriter-0'), pair);
await read('/rewriter-0-16', 'id=1&type=16&input2=');
await read('/rewriter-0-16', 'id=1&type=16&input2=mtest');
await read('/rewriter-0-15', 'id=0&type=15&operation=0&low=-2&high=3&interval_ms=0');
const edited = await read('/rewriter-0');
assert.equal(JSON.parse(edited.mode_param[1]).input2, 'mtest');
assert.deepEqual(JSON.parse(edited.mode_param[0]), { operation: 0, low: -2, high: 3, interval_ms: 0, extra: 'keep' });
for (const type of [15,16]) {
  form.set('mode_type[]', String(type));
  form.set('mode_param[]', '');
  await read('/rewriter-0', form.toString());
  const event = await read('/rewriter-0-' + type + '?id=0');
  assert.equal(event.operation, 0);
  if (type === 15) assert.equal(event.low, 0);
  form.set('mode_param[]', '{');
  await read('/rewriter-0', form.toString(), 400);
  form.delete('mode_param[]');
  await read('/rewriter-0', form.toString(), 400);
  assert.equal((await read('/rewriter-0')).mode_type[0], type);
}
form.set('mode_type[]','1');
form.set('mode_param[]','{}');
await read('/rewriter-0', form.toString());
for (const [scenario, count] of [['branches', 7], ['chain', 1000], ['empty', 0]]) {
  device.setScenario(scenario);
  location.hash = '#diagrams';
  assert.equal((await read('/rewriter-0')).mode.length, count);
  location.hash = '#rewriter-0';
  assert.deepEqual(await read('/rewriter-0'), stored);
}
device.setScenario('low');
await read('/status', '', 503);
await read('/values', '', 503);
await read('/rewriter-0', 'id=rewriter-0', 503);
assert.equal((await read('/info')).http_low_memory, true);
device.setScenario('offline');
assert.ok(!device.connected());
assert.throws(() => socket.send('demo.relay#0'));
await read('/values', '', 0);
await read('/rewriter-0', form.toString(), 0);
device.setScenario('normal');
device.openSocket();
await wait(5);
assert.ok(device.connected());
assert.equal(await relay(), 1);
assert.deepEqual((await read('/rewriter-0')).mode, ['ldemo.relay']);
device.reset();
assert.equal(await relay(), 0);
assert.deepEqual(await read('/rewriter-0'), rules);
const ntc = await read('/rewriter-0-11?id=0');
assert.equal(ntc.r_bals, 4300);
await read('/rewriter-0-11', 'id=0&type=12&delay=0', 409);
await read('/rewriter-0-11', 'id=0&type=11&delay=250&preset=0');
const updated = await read('/rewriter-0');
assert.equal(JSON.parse(updated.mode_param[0]).delay, 250);
assert.ok(!('preset' in JSON.parse(updated.mode_param[0])));
assert.deepEqual(updated.mode_param.slice(1), rules.mode_param.slice(1));
device.reset();
console.log('Offline HTTP, WebSocket, storage, recovery and reset passed');
