// Пороги DeviceWebSocketsServer::broadcastReady в src/main.cpp, байты.
export function memoryLimited(info, limited) {
  if (info.http_low_memory === true) return true;
  const free = number(info.dma_heap_free);
  const block = number(info.dma_heap_largest);
  if (limited) return free === null || block === null || free < 24000 || block < 12000;
  return (free !== null && free < 16000) || (block !== null && block < 8000);
}

export function number(value) {
  return Number.isFinite(value) && value >= 0 ? value : null;
}

export function percent(value) {
  return number(value) !== null && value <= 100 ? value : null;
}

export function uint32(value) {
  return Number.isInteger(value) && value >= 0 && value <= 0xffffffff ? value : null;
}

export function hardwareInfo(status) {
  const data = {};
  for (const key of ['cpu_freq_mhz', 'flash_size_bytes', 'sketch_size_bytes']) {
    if (uint32(status[key])) data[key] = status[key];
  }
  if (uint32(status.sketch_free_bytes) !== null) data.sketch_free_bytes = status.sketch_free_bytes;
  if (status.chip_model !== 'ESP8266') {
    for (const slot of ['running', 'next']) {
      const size = 'ota_' + slot + '_size_bytes';
      const label = 'ota_' + slot + '_label';
      if (!uint32(status[size])) continue;
      data[size] = status[size];
      if (typeof status[label] === 'string' && /^[A-Za-z0-9_.-]{1,16}$/.test(status[label])) data[label] = status[label];
    }
  }
  if (typeof status.sdk_version === 'string' && /^v?\d+\.\d+(?:\.\d+)?[A-Za-z0-9.+_()\- ]{0,64}$/.test(status.sdk_version))
    data.sdk_version = status.sdk_version;
  return data;
}

export function rssiDbm(value) {
  return Number.isInteger(value) && value >= -0x80000000 && value <= 0x7fffffff ? value : null;
}

export function fragmentation(free, largest) {
  if (!number(free) || number(largest) === null || largest > free) return null;
  return Math.round(1000 * (1 - largest / free)) / 10;
}

export function mqttStats(values) {
  if (!Array.isArray(values) || ![7, 8].includes(values.length) ||
      !values.every(n => Number.isInteger(n) && n >= 0 && n <= 0xffffffff)) return null;
  const [sent, received, sent_bytes, received_bytes, errors, reconnects, peak_per_second, ot_skipped] = values;
  return { sent, received, sent_bytes, received_bytes, errors, reconnects, peak_per_second, ot_skipped };
}

// Only export known measurements. Never pass through a device response.
export function systemSnapshot(info, infoTime, status, statusTime, now) {
  const result = { created_ms: now };
  const esp8266 = status.chip_model === 'ESP8266' || info.flash_chip_revision === 'ESP8266';
  function collect(data, time, limit, keys) {
    const age = Math.max(0, now - time);
    const part = { received_ms: time, age_ms: age, stale: age > limit };
    for (const key of keys) if (number(data[key]) !== null) part[key] = data[key];
    const mqtt = mqttStats(data.mqtt_stats);
    if (mqtt) part.mqtt_stats = mqtt;
    return part;
  }
  const pool = key => ['free', 'min', 'largest', 'total'].map(s => key + '_' + s);
  if (infoTime != null) {
    result.info = collect(info, infoTime, 22500, ['run_time', 'mqtt_attempts', 'internal_heap_largest',
      ...(!esp8266 ? [...pool('dma_heap'), 'loop_core0_stack_min', 'loop_core1_stack_min'] : [])]);
    if (typeof info.version === 'string' && /^\d+\.\d+\.\d+(-\d+)?$/.test(info.version)) result.info.version = info.version;
    const heap = infoStatus(info).heap;
    if (heap && Number.isSafeInteger(+heap)) result.info.heap = +heap;
  }
  if (statusTime != null) {
    const data = collect(status, statusTime, 7500, [...pool('internal_heap'), ...(!esp8266 ? pool('psram') : []),
      'loop_processing_us', 'loop_main_us', 'boot_stage', 'http_requests', 'http_last_us',
      'http_peak_us', 'publication_queue_full', 'socket_queue_full', 'mqtt_attempts', 'loop_stack_min']);
    Object.assign(data, hardwareInfo(esp8266 ? { ...status, chip_model: 'ESP8266' } : status));
    for (const key of ['publication_address_errors', 'web_socket_clients']) {
      if (uint32(status[key]) !== null) data[key] = status[key];
    }
    if (rssiDbm(status.rssi_dbm) !== null) data.rssi_dbm = status.rssi_dbm;
    if (esp8266 && percent(status.app_busy_percent) !== null) data.app_busy_percent = status.app_busy_percent;
    if (status.internal_heap_min_sampled === true) data.internal_heap_min_sampled = true;
    if (typeof status.uptime === 'string' && /^\d+ s$/.test(status.uptime)) {
      const seconds = parseInt(status.uptime, 10);
      if (Number.isSafeInteger(seconds)) data.uptime_s = seconds;
    }
    if (['connected', 'offline'].includes(status.network)) data.network = status.network;
    if (['connected', 'offline', 'disabled'].includes(status.mqtt)) data.mqtt = status.mqtt;
    if (['UP', 'DOWN'].includes(status.ethernet_link)) data.ethernet_link = status.ethernet_link;
    if (['yes', 'no'].includes(status.brownout_reset)) data.brownout_reset = status.brownout_reset;
    const storage = storageSummary(status.storage);
    if (storage) {
      const [attempts, saved, bytes, skipped, errors, shortWrites, renames] = storage.sum;
      data.storage = {
        total_bytes: storage.total, used_bytes: storage.used, capacity_age_s: storage.checked,
        attempts, saved, bytes, skipped, errors, short_writes: shortWrites, rename_attempts: renames,
        last_write_age_s: storage.age, window_s: storage.seconds,
        window_saved: storage.saved, window_bytes: storage.bytes
      };
    }
    for (const key of ['reset_reason', 'heap'])
      if (/^\d+$/.test(status[key]) && Number.isSafeInteger(+status[key])) data[key] = +status[key];
    if (status.chip_model === 'ESP8266' && ['Power On', 'Hardware Watchdog', 'Exception', 'Software Watchdog',
      'Software/System restart', 'Deep-Sleep Wake', 'External System', 'Unknown'].includes(status.reset_reason))
      data.reset_reason = status.reset_reason;
    for (const key of ['processing_60s', 'main_60s']) {
      const values = status[key];
      if (Array.isArray(values) && values.length === 4 && values.every(n => number(n) !== null))
        data[key] = values.slice();
    }
    if (!esp8266 && Array.isArray(status.cpu_percent))
      data.cpu_percent = status.cpu_percent.slice(0, 2).map(percent);
    result.status = data;
  }
  return result;
}

// Без SYSTEM_STATUS прошивка передаёт свободный heap и время работы в /info.
export function infoStatus(info) {
  const status = {};
  if (info.flash_chip_revision === 'ESP8266') {
    status.chip_model = 'ESP8266';
    status.chip_cores = 1;
  }
  if (Number.isInteger(info.mqtt_attempts) && info.mqtt_attempts >= 0) status.mqtt_attempts = info.mqtt_attempts;
  if (mqttStats(info.mqtt_stats)) status.mqtt_stats = info.mqtt_stats;
  if (number(info.internal_heap_largest) !== null) status.internal_heap_largest = info.internal_heap_largest;
  const heap = /^(\d+)(?:\/(\d+))?$/.exec(info.flash_heap);
  if (heap) {
    status.heap = heap[1];
    if (status.chip_model === 'ESP8266' && Number.isSafeInteger(+heap[1])) status.internal_heap_free = +heap[1];
  }
  if (number(info.run_time) !== null) status.uptime = Math.floor(info.run_time / 1000) + ' s';
  return status;
}

export function cpuCoreCount(status) {
  if (status.chip_model === 'ESP8266') return 1;
  if ([1, 2].includes(status.chip_cores)) return status.chip_cores;
  if (Array.isArray(status.cpu_percent) && status.cpu_percent.length)
    return Math.min(2, status.cpu_percent.length);
  return null;
}

export function sample(status, time) {
  const esp8266 = status.chip_model === 'ESP8266';
  const cpu = index => !esp8266 && Array.isArray(status.cpu_percent) ? percent(status.cpu_percent[index]) : null;
  const bytes = number(status.internal_heap_free);
  return { time, cpu0: cpu(0), cpu1: cpuCoreCount(status) === 2 ? cpu(1) : null,
    ram: bytes === null ? null : bytes / 1024,
    ...(esp8266 ? { appBusy: percent(status.app_busy_percent) } : {}) };
}

// Трёхуровневое хранилище: res0 — исходные 5-с точки за 5 мин, res1 — 30-с бакеты за 30 мин,
// res2 — 60-с бакеты за 60 мин. Бакет хранит min/max/avg по каждому ряду.
const HISTORY_SERIES = ['cpu0', 'cpu1', 'ram', 'appBusy'];
const HISTORY_LAYERS = [
  { key: 'res0', bucketMs: 0, keepMs: 300000, maxPoints: 90 },
  { key: 'res1', bucketMs: 30000, keepMs: 1800000, maxPoints: 90 },
  { key: 'res2', bucketMs: 60000, keepMs: 3600000, maxPoints: 90 }
];

export function createHistory() {
  const history = {};
  for (const { key } of HISTORY_LAYERS) history[key] = [];
  return history;
}

export function appendSample(history, point) {
  if (!history.res0) {
    const seed = createHistory();
    for (const k of Object.keys(seed)) if (!history[k]) history[k] = seed[k];
  }
  history.res0.push(point);
  trimLayer(history.res0, HISTORY_LAYERS[0], point.time);
  for (let i = 1; i < HISTORY_LAYERS.length; i++) upsertAggregate(history, HISTORY_LAYERS[i], point.time);
}

function trimLayer(arr, { keepMs, maxPoints }, now) {
  // Чистим и «будущие» точки, если системные часы прыгнули назад.
  for (let i = arr.length - 1; i >= 0; i--) if (arr[i].time > now) arr.splice(i, 1);
  while (arr.length && (arr.length > maxPoints || arr[0].time < now - keepMs)) arr.shift();
}

function upsertAggregate(history, layer, now) {
  const { key, bucketMs } = layer;
  const epoch = Math.floor(now / bucketMs);
  const start = epoch * bucketMs;
  const end = start + bucketMs;
  const samples = history.res0.filter(s => s.time >= start && s.time < end);
  if (!samples.length) return;
  const agg = { time: start + bucketMs / 2, epoch };
  for (const name of HISTORY_SERIES) {
    const vals = samples.map(s => s[name]).filter(v => Number.isFinite(v));
    agg[name] = vals.length ? {
      min: vals.reduce((a, b) => Math.min(a, b), Infinity),
      max: vals.reduce((a, b) => Math.max(a, b), -Infinity),
      avg: vals.reduce((a, b) => a + b, 0) / vals.length
    } : null;
  }
  const dst = history[key];
  const last = dst[dst.length - 1];
  if (last && last.epoch === epoch) dst[dst.length - 1] = agg;
  else if (last && epoch < last.epoch) return;      // «ретро»-сэмпл — игнор
  else dst.push(agg);
  trimLayer(dst, layer, now);
}

export function pickHistoryLayer(history, windowSeconds) {
  if (windowSeconds <= 300) return { samples: history.res0 || [], bucketMs: 0 };
  if (windowSeconds <= 1800) return { samples: history.res1 || [], bucketMs: 30000 };
  return { samples: history.res2 || [], bucketMs: 60000 };
}

// Не принимай сообщение об ошибке с HTTP 200 за результат измерения.
export function parseReply(path, text) {
  let data;
  try { data = JSON.parse(text); } catch { return null; }
  if (!data || typeof data !== 'object' || Array.isArray(data) || data.error) return null;
  for (const key of Object.keys(data)) {
    if (['cpu_percent', 'storage', 'processing_60s', 'main_60s', 'mqtt_stats'].includes(key) && Array.isArray(data[key])) continue;
    if (!['string', 'number', 'boolean'].includes(typeof data[key])) delete data[key];
  }
  const valid = path === '/status'
    ? ['connected', 'offline'].includes(data.network) || Array.isArray(data.cpu_percent) ||
      number(data.internal_heap_free) !== null || /^\d+$/.test(data.heap)
    : typeof data.version === 'string' || number(data.dma_heap_free) !== null || data.http_low_memory === true;
  return valid ? data : null;
}

// POST /status. The first seven fields describe capacity and the rolling window.
export function storageSummary(data) {
  if (!Array.isArray(data) || data.length !== 12) return null;
  const valid = n => Number.isSafeInteger(n) && n >= 0;
  const [total, used, saved, bytes, age, seconds, checked, ...groups] = data;
  if (![saved, bytes, seconds, checked].every(valid) || seconds > 3600 ||
      (age !== null && !valid(age)) || groups.some(row => !Array.isArray(row) ||
        row.length !== 7 || !row.every(valid))) return null;
  const capacity = valid(total) && total > 0 && valid(used) && used <= total;
  const sum = groups.reduce((a, row) => a.map((n, i) => n + row[i]), Array(7).fill(0));
  return { total: capacity ? total : null, used: capacity ? used : null, saved, bytes, age, seconds, checked, groups, sum };
}
