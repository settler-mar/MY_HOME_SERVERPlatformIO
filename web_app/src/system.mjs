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

// Без SYSTEM_STATUS прошивка передаёт свободный heap и время работы в /info.
export function infoStatus(info) {
  const status = {};
  const heap = /^(\d+)(?:\/(\d+))?$/.exec(info.flash_heap);
  if (heap) status.heap = heap[1];
  if (number(info.run_time) !== null) status.uptime = Math.floor(info.run_time / 1000) + ' s';
  return status;
}

export function sample(status, time) {
  const cpu = index => {
    const value = Array.isArray(status.cpu_percent) ? number(status.cpu_percent[index]) : null;
    return value !== null && value <= 100 ? value : null;
  };
  const bytes = number(status.internal_heap_free);
  return { time, cpu0: cpu(0), cpu1: cpu(1), ram: bytes === null ? null : bytes / 1024 };
}

export function appendSample(history, point) {
  history.push(point);
  while (history.length > 61 || history[0].time < point.time - 300000) history.shift();
}

// Не принимай сообщение об ошибке с HTTP 200 за результат измерения.
export function parseReply(path, text) {
  let data;
  try { data = JSON.parse(text); } catch { return null; }
  if (!data || typeof data !== 'object' || Array.isArray(data) || data.error) return null;
  for (const key of Object.keys(data)) {
    if ((key === 'cpu_percent' || key === 'storage') && Array.isArray(data[key])) continue;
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
