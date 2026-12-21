// Node.js 18+. Record Canvas2D commands without a browser.
import assert from 'node:assert/strict';
import { drawHistory } from '../src/history.mjs';

globalThis.window = { devicePixelRatio: 2 };
const lines = [], marks = [], labels = [];
const ctx = {
  setTransform(...args) { this.transform = args; },
  fillRect(x, y, w, h) {
    if (w < 10) marks.push([x + w / 2, y + h / 2]);
  },
  setLineDash(dash) { this.dash = dash; },
  beginPath() { this.path = []; },
  moveTo(x, y) { this.path.push(['move', x, y]); },
  lineTo(x, y) { this.path.push(['line', x, y]); },
  stroke() { lines.push({ path: this.path, dash: this.dash }); },
  fillText(value) { labels.push(value); }
};
const canvas = { clientWidth: 468, clientHeight: 145, getContext: () => ctx };
const now = 300000;
const samples = [
  { time: -1, cpu0: 10 },
  { time: 0, cpu0: 0 },
  { time: 7499, cpu0: 10 },
  { time: 14999, cpu0: 20 },
  { time: 22500, cpu0: 30 },
  { time: 23000, cpu0: null },
  { time: 24000, cpu0: 40 },
  { time: now, cpu1: 100 },
  { time: now + 1, cpu1: 33 }
];
const series = [{ key: 'cpu0', color: 'blue' }, { key: 'cpu1', color: 'orange' }];
drawHistory(canvas, samples, now, series, 100, '%');
assert.equal(canvas.width, 936);
assert.equal(canvas.height, 290);
assert.deepEqual(ctx.transform, [2, 0, 0, 2, 0, 0]);
assert.deepEqual(lines[1].path.map(p => p[0]), ['move', 'line', 'line', 'move', 'move']);
assert.deepEqual(lines[1].path[3], ['move', 92, 87.7]);
assert.deepEqual(lines[1].dash, []);
assert.deepEqual(lines[2].dash, [5, 3]);
assert.deepEqual(marks[0], [62, 121]);
assert.deepEqual(marks.at(-1), [462, 10]);
assert.ok(labels.includes('100 %') && labels.includes('−5 мин') && labels.includes('сейчас'));

window.devicePixelRatio = 1;
canvas.clientWidth = 280;
function memory(points) {
  labels.length = 0;
  drawHistory(canvas, points, now, [{ key: 'ram', color: 'green' }], null, 'КиБ');
  return lines.at(-1).path;
}
assert.deepEqual(memory([]), []);
assert.deepEqual(memory([{ time: now, ram: 0 }]), [['move', 274, 121]]);
assert.deepEqual(memory([{ time: -1, ram: 1000 }, { time: now, ram: 83 }]), [
  ['move', 274, 121 - 111 * 83 / 90]
]);
assert.equal(canvas.width, 280);
assert.ok(labels.includes('90 КиБ') && !labels.includes('−4 мин'));
console.log('History chart checks passed');

function signals(channels, options = {}) {
  lines.length = marks.length = labels.length = 0;
  drawHistory(canvas, [], now, channels, 0, 'В', { seconds: 60, ...options });
  return lines.slice(1).map(line => line.path);
}
const start = now - 60000;
const first = { color: 'blue', label: '3', dash: [3, 2], samples: [
  { time: start - 1, value: -100 },
  { time: start, value: -0.25, epoch: 1 },
  { time: start + 30000, value: 0, epoch: 1 },
  { time: start + 31000, value: 0.1, epoch: 2 },
  { time: now + 1, value: 100 }
] };
const second = { color: 'orange', samples: [{ time: now, value: 0.25 }] };
assert.deepEqual(signals([first, second], { paused: true }), [
  [['move', 62, 121], ['line', 168, 65.5], ['move', 62 + 212 * 31 / 60, 121 - 111 * 0.35 / 0.5]],
  [['move', 274, 10]]
]);
assert.deepEqual(lines[1].dash, [3, 2]);
assert.equal(marks.length, 3);
assert.ok(['−60 с', 'пауза', '3', '-0.25', '0.25 В'].every(t => labels.includes(t)));
assert.ok(!labels.includes('сейчас'));
assert.deepEqual(signals([{ samples: [] }]), [[]]);
assert.deepEqual(signals([{ samples: [{ time: now, value: 0 }] }]), [[['move', 274, 121]]]);
assert.deepEqual(signals([{ samples: [{ time: now, value: -1 }] }]), [[['move', 274, 121]]]);
assert.deepEqual(signals([{ samples: [
  { time: start, value: 0 }, { time: now, value: 1 }
] }], { discrete: true }), [[['move', 62, 121], ['line', 274, 121], ['line', 274, 10]]]);
assert.ok(labels.includes('сейчас') && !labels.includes('0.5'));
console.log('Signal chart checks passed');
