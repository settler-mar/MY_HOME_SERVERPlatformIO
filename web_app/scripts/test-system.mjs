import assert from 'node:assert/strict';
import { infoStatus, appendSample, fragmentation, memoryLimited, mqttStats, parseReply, sample, systemSnapshot } from '../src/system.mjs';

assert.equal(fragmentation(0, 0), null);
assert.equal(fragmentation(1024, 1024), 0);
assert.equal(fragmentation(1024, 1025), null);
assert.equal(fragmentation(3072, 1024), 66.7);
assert.equal(fragmentation(3072, null), null);
const mqtt_stats = [12, 0, 100, 0, 0, 2, 6, 4];
assert.equal(mqttStats(infoStatus({ mqtt_stats }).mqtt_stats).ot_skipped, 4);
assert.equal(mqttStats([1, 2, 3]), null);
assert.equal(mqttStats([1, 2, 3, 4, 5, 6, 'secret']), null);
const snapshot = systemSnapshot({ version: '3.9.7-6', ssid: 'secret', loop_core0_stack_min: 0 },
  0, { mqtt_stats, cpu_percent: [0, 'secret'], processing_60s: [0, 1, 2, 'secret'],
    efuse_mac: 'secret', reset_reason: '9', uptime: '0 s', boot_stage: 0 }, 18000, 23000);
assert.equal(snapshot.info.stale, true);
assert.equal(snapshot.info.loop_core0_stack_min, 0);
assert.equal(snapshot.status.stale, false);
assert.equal(snapshot.status.age_ms, 5000);
assert.equal(snapshot.status.mqtt_stats.errors, 0);
assert.equal(snapshot.status.reset_reason, 9);
assert.equal(snapshot.status.uptime_s, 0);
assert.equal(snapshot.status.boot_stage, 0);
assert.deepEqual(snapshot.status.cpu_percent, [0, null]);
assert.ok(!JSON.stringify(snapshot).includes('secret'));
assert.deepEqual(systemSnapshot({ version: 'secret' }, 10, {}, null, 10),
  { created_ms: 10, info: { received_ms: 10, age_ms: 0, stale: false } });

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

assert.equal(infoStatus({ mqtt_attempts: 0 }).mqtt_attempts, 0);
assert.equal(infoStatus({ mqtt_attempts: 7 }).mqtt_attempts, 7);
assert.equal(infoStatus({}).mqtt_attempts, undefined);
