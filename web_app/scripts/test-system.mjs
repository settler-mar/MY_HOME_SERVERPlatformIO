import assert from 'node:assert/strict';
import { appendSample, memoryLimited, parseReply, sample } from '../src/system.mjs';

const limited = (free, largest, previous = false) =>
  memoryLimited({ dma_heap_free: free, dma_heap_largest: largest }, previous);
for (const [free, largest, previous] of [[16000, 8000, false], [24000, 12000, true]]) {
  for (const delta of [-1, 0, 1]) {
    assert.equal(limited(free + delta, largest, previous), delta < 0);
    assert.equal(limited(free, largest + delta, previous), delta < 0);
  }
}
assert.equal(memoryLimited({ http_low_memory: true }, false), true);
assert.equal(memoryLimited({}, false), false);
assert.equal(limited(0, 8192), true);
assert.equal(limited(18000, 9000, true), true);
const point = sample({ cpu_percent: [0, 100], internal_heap_free: 0 }, 0);
assert.deepEqual(point, { time: 0, cpu0: 0, cpu1: 100, ram: 0 });
for (const cpu_percent of [[-1, 101], [null, false], undefined, ['0', {}], '42'])
  assert.deepEqual(sample({ cpu_percent, heap: '1' }, 1), { time: 1, cpu0: null, cpu1: null, ram: null });
assert.equal(sample({ cpu_percent: [14] }, 0).cpu1, null);
for (const path of ['/info', '/status']) {
  for (const bad of ['{', '[]', 'null', '{}', '{"message":"Unauthorized"}', '{"error":"low_memory"}'])
    assert.equal(parseReply(path, bad), null);
}
assert.deepEqual(parseReply('/status', '{"chip_model":{"toString":0},"heap":"0"}'), { heap: '0' });
const history = [];
for (let i = 0; i <= 62; i++) appendSample(history, sample({}, i * 5000));
assert.equal(history.length, 61);
assert.equal(history[0].time, 10000);
appendSample(history, sample({}, 610001));
assert.equal(history.length, 1);
console.log('System metrics, compatibility, thresholds and five-minute window passed');
