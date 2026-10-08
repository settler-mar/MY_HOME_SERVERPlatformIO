const fs = require('fs');
const path = require('path');
const WebSocket = require('ws');

let Database;
try {
  Database = require('better-sqlite3');
} catch (e) {
  console.warn('[history] better-sqlite3 not installed — history disabled. Run `npm install` in web_app/scripts/local_server');
}

const CFG = JSON.parse(fs.readFileSync(path.join(__dirname, 'deploy.config.json'), 'utf8'));
const HIST = CFG.history || {};
const RETENTION_MS = (HIST.retention_days || 14) * 86400 * 1000;
const MAX_POINTS = HIST.max_points_per_series || 20000;

const DB_PATH = path.join(__dirname, 'history.db');
let db = null;
if (Database) {
  db = new Database(DB_PATH);
  db.pragma('journal_mode = WAL');
  db.exec(`
    CREATE TABLE IF NOT EXISTS points (
      device TEXT NOT NULL,
      addr   TEXT NOT NULL,
      ts     INTEGER NOT NULL,
      v_num  REAL,
      v_str  TEXT
    );
    CREATE INDEX IF NOT EXISTS idx_points_lookup ON points(device, addr, ts);
  `);
}

const insertStmt = db ? db.prepare(
  'INSERT INTO points (device, addr, ts, v_num, v_str) VALUES (?, ?, ?, ?, ?)',
) : null;
const insertMany = db ? db.transaction((rows) => {
  for (const r of rows) insertStmt.run(r.device, r.addr, r.ts, r.v_num, r.v_str);
}) : null;

function parseNumber(s) {
  if (typeof s !== 'string') return null;
  const t = s.trim();
  if (t === '') return null;
  const n = Number(t);
  if (Number.isFinite(n) && String(n) === t.replace(/^(-)?0+(\d)/, '$1$2').replace(/\.0+$/, '')) {
    return n;
  }
  if (Number.isFinite(n) && /^-?\d+(\.\d+)?$/.test(t)) return n;
  return null;
}

function unpackComposite(key, raw) {
  if (typeof raw !== 'string') return [{ addr: key, v: raw }];
  if (!/^[-\d.,_\s]+$/.test(raw)) return [{ addr: key, v: raw }];
  const items = raw.split(',');
  const out = [];
  let anyNumber = false;
  items.forEach((item, i) => {
    const parts = item.split('_');
    parts.forEach((p, j) => {
      const n = parseNumber(p);
      if (n === null) return;
      anyNumber = true;
      const suffix = items.length > 1
        ? `#${i}.${j}`
        : (parts.length > 1 ? `#${j}` : '');
      out.push({ addr: key + suffix, v: n });
    });
  });
  if (!anyNumber) return [{ addr: key, v: raw }];
  const simple = parseNumber(raw);
  if (simple !== null && out.length === 1 && out[0].addr === key) {
    return [{ addr: key, v: simple }];
  }
  return out;
}

const collectors = new Map();
const latestByDevice = new Map();
let flushQueue = [];
let flushTimer = null;

function scheduleFlush() {
  if (flushTimer) return;
  flushTimer = setTimeout(() => {
    const rows = flushQueue;
    flushQueue = [];
    flushTimer = null;
    if (!rows.length || !insertMany) return;
    try { insertMany(rows); } catch (e) { console.error('[history] flush error', e); }
  }, 500);
}

function record(device, addr, v) {
  if (!device) return;
  if (!latestByDevice.has(device)) latestByDevice.set(device, new Map());
  latestByDevice.get(device).set(addr, { ts: Date.now(), v });
  if (!db) return;
  flushQueue.push({
    device,
    addr,
    ts: Date.now(),
    v_num: typeof v === 'number' ? v : null,
    v_str: typeof v === 'number' ? null : String(v),
  });
  scheduleFlush();
}

function start(ip, { onEvent } = {}) {
  stop(ip);
  const url = `ws://${ip}:81`;
  const state = { ip, url, ws: null, retries: 0, status: 'connecting', onEvent };
  const connect = () => {
    try {
      const ws = new WebSocket(url, { handshakeTimeout: 5000 });
      state.ws = ws;
      state.status = 'connecting';
      ws.on('open', () => {
        state.status = 'open';
        state.retries = 0;
        if (onEvent) onEvent({ type: 'open' });
      });
      ws.on('message', (data) => {
        const s = data.toString();
        const hash = s.indexOf('#');
        if (hash < 0) return;
        const command = s.slice(0, hash);
        const rawVal = s.slice(hash + 1);
        const num = parseNumber(rawVal);
        const v = num !== null ? num : rawVal;
        const unpacked = unpackComposite(command, rawVal);
        for (const u of unpacked) record(ip, u.addr, u.v);
        if (onEvent) onEvent({ type: 'message', command, raw: rawVal, v, unpacked });
      });
      ws.on('close', () => {
        state.status = 'closed';
        if (onEvent) onEvent({ type: 'close' });
        schedule();
      });
      ws.on('error', (e) => {
        state.status = 'error';
        if (onEvent) onEvent({ type: 'error', err: String(e.message || e) });
      });
    } catch (e) {
      state.status = 'error';
      schedule();
    }
  };
  const schedule = () => {
    if (state.stopped) return;
    state.retries = Math.min(state.retries + 1, 30);
    const delay = Math.min(2000 + state.retries * 500, 15000);
    setTimeout(connect, delay);
  };
  collectors.set(ip, state);
  connect();
  return state;
}

function stop(ip) {
  const s = collectors.get(ip);
  if (!s) return;
  s.stopped = true;
  try { s.ws && s.ws.close(); } catch (_) {}
  collectors.delete(ip);
}

function getStatuses() {
  return [...collectors.values()].map((s) => ({
    ip: s.ip, status: s.status, retries: s.retries,
  }));
}

function getLatest(ip) {
  const m = latestByDevice.get(ip);
  if (!m) return [];
  return [...m.entries()].map(([addr, { ts, v }]) => ({ addr, ts, v }));
}

function getHistory(ip, addr, { since, until, limit = 5000 } = {}) {
  if (!db) return [];
  const sinceTs = since || 0;
  const untilTs = until || Date.now();
  const rows = db.prepare(
    'SELECT ts, v_num, v_str FROM points WHERE device = ? AND addr = ? AND ts >= ? AND ts <= ? ORDER BY ts ASC LIMIT ?',
  ).all(ip, addr, sinceTs, untilTs, limit);
  return rows.map((r) => ({ ts: r.ts, v: r.v_num !== null ? r.v_num : r.v_str }));
}

function listAddrs(ip) {
  if (!db) {
    const m = latestByDevice.get(ip);
    return m ? [...m.keys()].sort() : [];
  }
  const rows = db.prepare('SELECT DISTINCT addr FROM points WHERE device = ? ORDER BY addr').all(ip);
  return rows.map((r) => r.addr);
}

function cleanup() {
  if (!db) return;
  const cutoff = Date.now() - RETENTION_MS;
  const r1 = db.prepare('DELETE FROM points WHERE ts < ?').run(cutoff);
  const seriesStmt = db.prepare(
    `DELETE FROM points
     WHERE rowid IN (
       SELECT rowid FROM points WHERE device = ? AND addr = ?
       ORDER BY ts DESC LIMIT -1 OFFSET ?
     )`,
  );
  const series = db.prepare('SELECT device, addr, COUNT(*) AS c FROM points GROUP BY device, addr HAVING c > ?').all(MAX_POINTS);
  let trimmed = 0;
  for (const s of series) {
    const r2 = seriesStmt.run(s.device, s.addr, MAX_POINTS);
    trimmed += r2.changes;
  }
  return { by_age: r1.changes, by_series_cap: trimmed };
}

if (db) {
  setInterval(() => {
    try { cleanup(); } catch (e) { console.error('[history] cleanup', e); }
  }, 3600 * 1000);
}

module.exports = {
  start,
  stop,
  getStatuses,
  getLatest,
  getHistory,
  listAddrs,
  cleanup,
  parseNumber,
  unpackComposite,
};
