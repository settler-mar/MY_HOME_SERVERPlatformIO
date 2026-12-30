import assert from 'node:assert/strict';
import { infoStatus, cpuCoreCount, createHistory, appendSample, fragmentation, hardwareInfo, memoryLimited, mqttStats, parseReply, sample, systemSnapshot } from '../src/system.mjs';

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
const clockStatus = { chip_model: 'ESP8266', chip_cores: 1, internal_heap_free: 13619, internal_heap_min: 12288,
  internal_heap_min_sampled: true, internal_heap_largest: 8192, loop_stack_min: 1024, reset_reason: 'Power On',
  app_busy_percent: 0, cpu_freq_mhz: 80, flash_size_bytes: 4194304, sketch_size_bytes: 843776,
  sketch_free_bytes: 0, rssi_dbm: -72, publication_address_errors: 0, web_socket_clients: 0, cpu_percent: [10, 20] };
const clockSnapshot = systemSnapshot({}, null, clockStatus, 1000, 1000).status;
assert.equal(clockSnapshot.internal_heap_min, 12288);
assert.equal(clockSnapshot.internal_heap_min_sampled, true);
assert.equal(clockSnapshot.loop_stack_min, 1024);
assert.equal(clockSnapshot.reset_reason, 'Power On');
assert.equal(clockSnapshot.app_busy_percent, 0);
assert.equal(clockSnapshot.cpu_freq_mhz, 80);
assert.equal(clockSnapshot.flash_size_bytes, 4194304);
assert.equal(clockSnapshot.sketch_size_bytes, 843776);
assert.equal(clockSnapshot.sketch_free_bytes, 0);
assert.equal(clockSnapshot.rssi_dbm, -72);
assert.equal(clockSnapshot.publication_address_errors, 0);
assert.equal(clockSnapshot.web_socket_clients, 0);
assert.equal(clockSnapshot.cpu_percent, undefined);
const invalid8266 = { ...clockStatus, app_busy_percent: 101, rssi_dbm: '-72', sketch_free_bytes: -1 };
const invalidSnapshot = systemSnapshot({}, null, invalid8266, 1000, 1000).status;
assert.equal(invalidSnapshot.app_busy_percent, undefined);
assert.equal(invalidSnapshot.rssi_dbm, undefined);
assert.equal(invalidSnapshot.sketch_free_bytes, undefined);
assert.equal(systemSnapshot({}, null, { ...clockStatus, reset_reason: 'secret' }, 1000, 1000).status.reset_reason, undefined);

const ota = { chip_model: 'ESP32', cpu_freq_mhz: 240, flash_size_bytes: 4194304,
  sketch_size_bytes: 1048576, sketch_free_bytes: 1310720,
  ota_running_size_bytes: 1310720, ota_running_label: 'ota_0',
  ota_next_size_bytes: 1310720, ota_next_label: 'ota_1', sdk_version: 'v5.5.2-73-g123abcd' };
const { chip_model, ...hardwareFields } = ota;
assert.deepEqual(hardwareInfo(ota), hardwareFields);
const otaSnapshot = systemSnapshot({}, null, ota, 1000, 1000).status;
for (const [key, value] of Object.entries(hardwareFields)) assert.equal(otaSnapshot[key], value);
assert.deepEqual(hardwareInfo({}), {});
assert.deepEqual(hardwareInfo({ cpu_freq_mhz: 0, sketch_size_bytes: -1, flash_size_bytes: '4194304',
  sketch_free_bytes: 0, ota_running_size_bytes: 0, ota_next_size_bytes: 1.5, sdk_version: 'secret' }),
  { sketch_free_bytes: 0 });
assert.deepEqual(hardwareInfo({ ota_running_size_bytes: 1310720, ota_running_label: '<img src=x>', ota_next_label: 'ota_1' }),
  { ota_running_size_bytes: 1310720 });
assert.deepEqual(hardwareInfo({ chip_model: 'ESP8266', ota_running_size_bytes: 1310720,
  ota_next_size_bytes: 1310720, sketch_free_bytes: 204800, sdk_version: '2.2.2-dev(38a443e)' }),
  { sketch_free_bytes: 204800, sdk_version: '2.2.2-dev(38a443e)' });
assert.equal(systemSnapshot({ flash_chip_revision: 'ESP8266' }, null, ota, 1000, 1000).status.ota_next_size_bytes, undefined);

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
const clock = infoStatus({ flash_chip_revision: 'ESP8266', flash_heap: '13619' });
assert.deepEqual(clock, { chip_model: 'ESP8266', chip_cores: 1, heap: '13619', internal_heap_free: 13619 });
assert.equal(cpuCoreCount(clock), 1);
assert.deepEqual(sample(clock, 0), { time: 0, cpu0: null, cpu1: null, ram: 13619 / 1024, appBusy: null });
assert.deepEqual(sample(infoStatus({ flash_chip_revision: 'ESP8266', flash_heap: '0' }), 0),
  { time: 0, cpu0: null, cpu1: null, ram: 0, appBusy: null });
assert.deepEqual(sample(clockStatus, 0), { time: 0, cpu0: null, cpu1: null, ram: 13619 / 1024, appBusy: 0 });
assert.equal(sample({ ...clockStatus, app_busy_percent: 100 }, 0).appBusy, 100);
for (const app_busy_percent of [undefined, null, -1, 101, '12'])
  assert.equal(sample({ ...clockStatus, app_busy_percent }, 0).appBusy, null);
assert.equal(sample({ app_busy_percent: 50, cpu_percent: [10, 20] }, 0).appBusy, undefined);
const appHistory = createHistory();
appendSample(appHistory, sample(clockStatus, 10000));
appendSample(appHistory, sample({ ...clockStatus, app_busy_percent: 100 }, 15000));
appendSample(appHistory, sample(clock, 20000));
assert.deepEqual(appHistory.res1[0].appBusy, { min: 0, max: 100, avg: 50 });
assert.equal(appHistory.res1[0].cpu0, null);
for (const flash_heap of [undefined, '', '-1', '123x', '9007199254740992'])
  assert.equal(sample(infoStatus({ flash_chip_revision: 'ESP8266', flash_heap }), 0).ram, null);
assert.deepEqual(infoStatus({ flash_chip_revision: '3', flash_heap: '8192/32768' }), { heap: '8192' });
assert.equal(cpuCoreCount({ chip_cores: 2 }), 2);
assert.equal(cpuCoreCount({ cpu_percent: [14, 28] }), 2);
assert.equal(cpuCoreCount({ cpu_percent: [14] }), 1);
assert.equal(cpuCoreCount({}), null);
assert.deepEqual(sample({ chip_cores: 1, cpu_percent: [14, 28] }, 0),
  { time: 0, cpu0: 14, cpu1: null, ram: null });
for (const path of ['/info', '/status']) {
  for (const bad of ['{', '[]', 'null', '{}', '{"message":"Unauthorized"}', '{"error":"low_memory"}'])
    assert.equal(parseReply(path, bad), null);
}
assert.deepEqual(parseReply('/status', '{"chip_model":{"toString":0},"heap":"0"}'), { heap: '0' });
const history = createHistory();
for (let i = 0; i <= 62; i++) appendSample(history, sample({}, i * 5000));
assert.equal(history.res0.length, 61);
assert.equal(history.res0[0].time, 10000);
appendSample(history, sample({}, 610001));
assert.equal(history.res0.length, 1);
console.log('System metrics, compatibility, thresholds and five-minute window passed');

assert.equal(infoStatus({ mqtt_attempts: 0 }).mqtt_attempts, 0);
assert.equal(infoStatus({ mqtt_attempts: 7 }).mqtt_attempts, 7);
assert.equal(infoStatus({}).mqtt_attempts, undefined);
