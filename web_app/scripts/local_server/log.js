const fs = require('fs');
const path = require('path');

const LOG_PATH = path.join(__dirname, 'log.jsonl');
const MAX_BYTES = 10 * 1024 * 1024;

function rotateIfNeeded() {
  try {
    const st = fs.statSync(LOG_PATH);
    if (st.size > MAX_BYTES) {
      const ts = new Date().toISOString().replace(/[:.]/g, '-');
      fs.renameSync(LOG_PATH, LOG_PATH + '.' + ts);
    }
  } catch (_) {}
}

function append(entry) {
  rotateIfNeeded();
  const line = JSON.stringify({ ts: Date.now(), ...entry }) + '\n';
  fs.appendFileSync(LOG_PATH, line);
}

function read({ device, action, since, until, limit = 500 } = {}) {
  if (!fs.existsSync(LOG_PATH)) return [];
  const raw = fs.readFileSync(LOG_PATH, 'utf8');
  const rows = [];
  for (const line of raw.split('\n')) {
    if (!line) continue;
    let r;
    try { r = JSON.parse(line); } catch { continue; }
    if (device && r.device !== device) continue;
    if (action && r.action !== action) continue;
    if (since && r.ts < since) continue;
    if (until && r.ts > until) continue;
    rows.push(r);
  }
  rows.reverse();
  return rows.slice(0, limit);
}

function toCSV(rows) {
  const cols = ['ts', 'iso', 'device', 'action', 'file', 'size', 'hash', 'status', 'err'];
  const esc = (v) => {
    if (v === undefined || v === null) return '';
    const s = String(v);
    if (/[,"\n]/.test(s)) return '"' + s.replace(/"/g, '""') + '"';
    return s;
  };
  const head = cols.join(',');
  const body = rows.map((r) => {
    const o = { ...r, iso: new Date(r.ts).toISOString() };
    return cols.map((c) => esc(o[c])).join(',');
  }).join('\n');
  return head + '\n' + body + '\n';
}

module.exports = { append, read, toCSV, LOG_PATH };
