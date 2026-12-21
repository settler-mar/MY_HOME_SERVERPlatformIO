// Run offline with Node 18+. Use the production message handler with a fake clock.
import assert from 'node:assert/strict';
import { readFileSync } from 'node:fs';
import { runInNewContext } from 'node:vm';

const source = name => readFileSync(new URL('../src/' + name + '.js', import.meta.url), 'utf8');
const sent = [], timers = new Map();
let now = 0, next = 0;
function later(fn, delay) {
  timers.set(++next, { fn, due: now + delay });
  return next;
}
function advance(ms) {
  const end = now + ms;
  while (true) {
    const item = [...timers].sort((a, b) => a[1].due - b[1].due)[0];
    if (!item || item[1].due > end) break;
    timers.delete(item[0]);
    now = item[1].due;
    item[1].fn();
  }
  now = end;
}
class Socket {
  static OPEN = 1;
  readyState = 1;
  send(data) { sent.push(data); }
  close() { this.readyState = 3; }
  reply(data) { this.onmessage({ data: '!rs ' + JSON.stringify(data) }); }
}
const { ws, observe } = runInNewContext(source('ws').replace('export default ws;', '') +
  source('observe').replace(/^import .*$/m, '').replace('export function', 'function') +
  '\n;({ws,observe})', {
    WebSocket: Socket, process: { env: {} }, location: { hostname: 'localhost' },
    Date: { now: () => now }, setTimeout: later, clearTimeout: id => timers.delete(id),
    clearInterval: () => {}
  });
ws.start();
const socket = ws.ws;
const id = 'rewriter-0-1:id=0';
let latest;
const update = value => { latest = value; };
observe(id + '#1', update);
assert.equal(sent.length, 0);
assert.equal(latest.state, 'unsupported');
observe(id, update);
advance(2000);
assert.equal(latest.state, 'unsupported');
assert.equal(timers.size, 0);
observe(id, update);
socket.reply({ state: 'busy' });
assert.equal(latest.state, 'busy');
assert.equal(sent.at(-1), '?rs start ' + id);
observe(id, update);
socket.reply({ state: 'active' });
advance(1000);
assert.equal(sent.at(-1), '?rs read');
socket.reply({ state: 'active', id: 'other', checks: [], age: 0 });
assert.equal(latest.event, null);
socket.reply({ state: 'active', id, checks: [], age: 25, input: '0' });
assert.equal(latest.event.time, now - 25);
assert.equal(latest.event.input, '0');
assert.equal(Object.keys(ws.values).length, 0);
for (let i = 0; i < 28; i++) {
  advance(1000);
  socket.reply({ state: 'active' });
}
advance(999);
assert.equal(latest.state, 'active');
advance(1);
assert.equal(latest.state, 'stopped');
assert.equal(timers.size, 0);
assert.equal(sent.at(-1), '?rs stop');
socket.onmessage({ data: 'relay#0' });
assert.equal(ws.values.relay, 0);
assert.equal(ws.received.relay, now);
observe(id, update);
socket.close();
socket.onclose();
assert.equal(latest.state, 'offline');
assert.equal(ws.received.relay, undefined);
advance(1000);
assert.notEqual(ws.ws, socket);
assert.equal(ws.onTrace, null);
assert.equal(Object.keys(ws.pending).length, 0);
assert(sent.every(frame => !frame.includes('#')));
console.log('Trace transport: legacy, busy, ID, timeout, disconnect and no command replay passed');
