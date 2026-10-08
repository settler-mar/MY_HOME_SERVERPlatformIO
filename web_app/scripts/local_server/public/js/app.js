'use strict';

const $ = (sel) => document.querySelector(sel);
const $$ = (sel) => [...document.querySelectorAll(sel)];
const el = (tag, props = {}, ...kids) => {
  const n = document.createElement(tag);
  Object.assign(n, props);
  for (const k of kids) n.append(k == null ? '' : (k.nodeType ? k : document.createTextNode(k)));
  return n;
};
const fmtTime = (ts) => new Date(ts).toLocaleString();
const fmtAgo = (ts) => {
  if (!ts) return '—';
  const s = Math.floor((Date.now() - ts) / 1000);
  if (s < 60) return s + 's';
  if (s < 3600) return Math.floor(s / 60) + 'm';
  if (s < 86400) return Math.floor(s / 3600) + 'h';
  return Math.floor(s / 86400) + 'd';
};

async function api(path, opts) {
  const res = await fetch(path, opts);
  if (!res.ok) {
    let body;
    try { body = await res.text(); } catch { body = res.statusText; }
    throw new Error(`${res.status}: ${body}`);
  }
  const ct = res.headers.get('content-type') || '';
  return ct.includes('json') ? res.json() : res.text();
}

// ------- Tabs -------
$$('#tabs button').forEach((b) => {
  b.onclick = () => {
    $$('#tabs button').forEach((x) => x.classList.toggle('active', x === b));
    $$('.tab').forEach((t) => t.classList.toggle('active', t.id === 'tab-' + b.dataset.tab));
    if (b.dataset.tab === 'log') loadLog();
    if (b.dataset.tab === 'devices') loadDevices();
    if (b.dataset.tab === 'values') { fillDeviceSelect('val-device'); loadLatestValues(); }
    if (b.dataset.tab === 'push') fillDeviceSelect('push-device');
    if (b.dataset.tab === 'reflash') fillDeviceSelect('reflash-device');
  };
});

// ------- Devices -------
async function loadDevices() {
  const list = await api('/api/devices');
  const tbody = $('#devices-table tbody');
  tbody.innerHTML = '';
  const statuses = (await api('/api/collect/status').catch(() => ({ collectors: [] }))).collectors || [];
  const statusMap = Object.fromEntries(statuses.map((s) => [s.ip, s.status]));
  for (const d of list) {
    const tr = el('tr');
    const freeTd = el('td', {}, '…');
    const stTd = el('td', {}, '…');
    tr.append(
      el('td', {}, d.ip),
      el('td', {}, d.name || ''),
      stTd,
      freeTd,
      el('td', {},
        el('button', { onclick: async () => { await api(`/api/device/${d.ip}/collect/start`, { method: 'POST' }); loadDevices(); } }, 'Start'),
        ' ',
        el('button', { onclick: async () => { await api(`/api/device/${d.ip}/collect/stop`, { method: 'POST' }); loadDevices(); } }, 'Stop'),
        ' ', el('span', { className: 'hint' }, statusMap[d.ip] || 'off'),
      ),
      el('td', {},
        el('button', {
          onclick: async () => { if (confirm(`Remove ${d.ip}?`)) { await fetch(`/api/devices/${d.ip}`, { method: 'DELETE' }); loadDevices(); } },
        }, 'Remove'),
      ),
    );
    tbody.append(tr);
    api(`/api/device/${d.ip}/status`).then((s) => {
      stTd.textContent = 'alive';
      stTd.style.color = '#2e7d32';
      if (s.totalBytes) freeTd.textContent = `${s.usedBytes}/${s.totalBytes}`;
    }).catch(() => {
      stTd.textContent = 'offline';
      stTd.style.color = '#c62828';
      freeTd.textContent = '—';
    });
  }
}
$('#add-device').onclick = async () => {
  const ip = $('#new-ip').value.trim();
  if (!ip) return;
  await api('/api/devices', { method: 'POST', headers: { 'content-type': 'application/json' }, body: JSON.stringify({ ip, name: $('#new-name').value.trim() }) });
  $('#new-ip').value = ''; $('#new-name').value = '';
  loadDevices();
};
loadDevices();

// ------- Device select helpers -------
async function fillDeviceSelect(id) {
  const list = await api('/api/devices');
  const s = $('#' + id);
  const prev = s.value;
  s.innerHTML = '';
  for (const d of list) s.append(el('option', { value: d.ip }, `${d.ip} ${d.name ? '(' + d.name + ')' : ''}`));
  if (prev) s.value = prev;
}

// ------- Push -------
let diffCache = [];
$('#push-diff').onclick = async () => {
  const ip = $('#push-device').value;
  if (!ip) return;
  const btn = $('#push-diff'); btn.disabled = true; btn.textContent = 'Scanning…';
  try {
    const { items } = await api(`/api/device/${ip}/diff`);
    diffCache = items;
    renderDiff();
  } catch (e) { alert(e.message); }
  finally { btn.disabled = false; btn.textContent = 'Scan diff'; }
};
function renderDiff() {
  const onlyChanged = $('#push-only-changed').checked;
  const tbody = $('#push-table tbody');
  tbody.innerHTML = '';
  for (const it of diffCache) {
    if (onlyChanged && it.state === 'same') continue;
    const tr = el('tr', { className: (it.is_config ? 'config ' : '') + it.state });
    const cb = el('input', { type: 'checkbox', disabled: !it.selectable });
    cb.checked = it.selectable && it.state !== 'same';
    cb.dataset.remote = it.remote;
    tr.append(
      el('td', {}, cb),
      el('td', {}, it.remote),
      el('td', {}, el('span', { className: 'badge ' + it.state }, it.state)),
      el('td', {}, String(it.size)),
      el('td', {}, it.remote_size != null ? String(it.remote_size) : '—'),
      el('td', {}, it.is_config ? 'yes' : ''),
    );
    tbody.append(tr);
  }
}
$('#push-only-changed').onchange = renderDiff;
$('#push-all').onchange = (e) => {
  $$('#push-table tbody input[type=checkbox]').forEach((cb) => { if (!cb.disabled) cb.checked = e.target.checked; });
};
$('#push-selected').onclick = async () => {
  const ip = $('#push-device').value;
  const files = $$('#push-table tbody input[type=checkbox]:checked').map((cb) => cb.dataset.remote);
  if (!files.length) return alert('Nothing selected');
  if (!confirm(`Push ${files.length} files to ${ip}?`)) return;
  const btn = $('#push-selected'); btn.disabled = true; btn.textContent = 'Pushing…';
  try {
    const { results } = await api(`/api/device/${ip}/push`, { method: 'POST', headers: { 'content-type': 'application/json' }, body: JSON.stringify({ files }) });
    const ok = results.filter((r) => r.status === 'ok').length;
    const err = results.filter((r) => r.status === 'error').length;
    alert(`Done: ${ok} ok, ${err} error, ${results.length - ok - err} skipped.`);
    $('#push-diff').click();
  } catch (e) { alert(e.message); }
  finally { btn.disabled = false; btn.textContent = 'Push selected'; }
};

// ------- Reflash -------
$('#reflash-run').onclick = async () => {
  const ip = $('#reflash-device').value;
  if (!ip) return alert('Pick device');
  const body = {
    firmwareUrl: $('#reflash-fw').value.trim() || undefined,
    spiffsUrl: $('#reflash-fs').value.trim() || undefined,
    pushFilesAfter: $('#reflash-push').checked,
  };
  if (!confirm(`Reflash ${ip}? Backup → firmware → fs/push → restore.`)) return;
  const out = $('#reflash-out'); out.textContent = 'Running…\n';
  const btn = $('#reflash-run'); btn.disabled = true;
  try {
    const r = await api(`/api/device/${ip}/reflash`, { method: 'POST', headers: { 'content-type': 'application/json' }, body: JSON.stringify(body) });
    out.textContent += JSON.stringify(r, null, 2);
  } catch (e) {
    out.textContent += 'ERROR: ' + e.message;
  } finally { btn.disabled = false; }
};

// ------- Values & chart -------
let latestTimer = null;
let selectedAddr = null;

async function loadLatestValues() {
  const ip = $('#val-device').value;
  if (!ip) return;
  const { values } = await api(`/api/device/${ip}/values`);
  const flt = $('#val-filter').value.trim().toLowerCase();
  const tbody = $('#val-table tbody');
  tbody.innerHTML = '';
  values.sort((a, b) => a.addr.localeCompare(b.addr));
  for (const v of values) {
    if (flt && !v.addr.toLowerCase().includes(flt)) continue;
    const tr = el('tr', { style: 'cursor:pointer' });
    tr.onclick = () => { selectedAddr = v.addr; loadHistory(); };
    tr.append(
      el('td', {}, v.addr),
      el('td', {}, String(v.v)),
      el('td', {}, fmtAgo(v.ts)),
    );
    if (selectedAddr === v.addr) tr.style.background = '#e3f2fd';
    tbody.append(tr);
  }
}
$('#val-device').onchange = () => { selectedAddr = null; loadLatestValues(); };
$('#val-filter').oninput = loadLatestValues;
$('#val-refresh').onclick = loadLatestValues;

$('#chart-reload').onclick = loadHistory;
$('#chart-csv').onclick = () => {
  const ip = $('#val-device').value;
  if (!ip || !selectedAddr) return;
  const since = Date.now() - parseInt($('#chart-range').value, 10);
  window.open(`/api/device/${ip}/history?addr=${encodeURIComponent(selectedAddr)}&since=${since}&format=csv`);
};
$('#chart-range').onchange = loadHistory;

async function loadHistory() {
  const ip = $('#val-device').value;
  if (!ip || !selectedAddr) return;
  const range = parseInt($('#chart-range').value, 10);
  const since = Date.now() - range;
  $('#chart-title').textContent = selectedAddr;
  const { rows } = await api(`/api/device/${ip}/history?addr=${encodeURIComponent(selectedAddr)}&since=${since}&limit=5000`);
  drawChart(rows);
  renderHistTable(rows);
}
function drawChart(rows) {
  const svg = $('#chart');
  svg.innerHTML = '';
  const W = 600, H = 300, PAD = 30;
  const info = $('#chart-info');
  if (!rows.length) { info.textContent = 'no data'; return; }
  const nums = rows.filter((r) => typeof r.v === 'number');
  if (!nums.length) { info.textContent = `${rows.length} points, all non-numeric`; return; }
  const minV = Math.min(...nums.map((r) => r.v));
  const maxV = Math.max(...nums.map((r) => r.v));
  const minT = nums[0].ts;
  const maxT = nums[nums.length - 1].ts;
  const dv = (maxV - minV) || 1;
  const dt = (maxT - minT) || 1;
  const x = (t) => PAD + (W - 2 * PAD) * (t - minT) / dt;
  const y = (v) => H - PAD - (H - 2 * PAD) * (v - minV) / dv;

  const ns = 'http://www.w3.org/2000/svg';
  const mk = (tag, attrs) => {
    const n = document.createElementNS(ns, tag);
    for (const k in attrs) n.setAttribute(k, attrs[k]);
    return n;
  };
  svg.append(mk('line', { class: 'chart-axis', x1: PAD, y1: H - PAD, x2: W - PAD, y2: H - PAD }));
  svg.append(mk('line', { class: 'chart-axis', x1: PAD, y1: PAD, x2: PAD, y2: H - PAD }));
  for (let i = 0; i <= 4; i++) {
    const yy = PAD + (H - 2 * PAD) * i / 4;
    svg.append(mk('line', { class: 'chart-grid', x1: PAD, y1: yy, x2: W - PAD, y2: yy }));
    const vv = maxV - dv * i / 4;
    const t = mk('text', { class: 'chart-text', x: 4, y: yy + 3 });
    t.textContent = vv.toFixed(2);
    svg.append(t);
  }
  const d = nums.map((r, i) => (i ? 'L' : 'M') + x(r.ts).toFixed(1) + ',' + y(r.v).toFixed(1)).join(' ');
  svg.append(mk('path', { class: 'chart-line', d }));
  const t1 = mk('text', { class: 'chart-text', x: PAD, y: H - 5 });
  t1.textContent = fmtTime(minT);
  svg.append(t1);
  const t2 = mk('text', { class: 'chart-text', x: W - PAD - 100, y: H - 5 });
  t2.textContent = fmtTime(maxT);
  svg.append(t2);
  info.textContent = `${nums.length} pts · min ${minV} · max ${maxV}`;
}
function renderHistTable(rows) {
  const tbody = $('#hist-table tbody');
  tbody.innerHTML = '';
  const rev = rows.slice().reverse().slice(0, 200);
  for (const r of rev) {
    tbody.append(el('tr', {}, el('td', {}, fmtTime(r.ts)), el('td', {}, String(r.v))));
  }
}

setInterval(() => {
  const activeTab = $('.tab.active');
  if (activeTab && activeTab.id === 'tab-values') loadLatestValues();
}, 3000);

// ------- Log -------
async function loadLog() {
  const dev = $('#log-device').value;
  const act = $('#log-action').value;
  await fillDeviceSelect('log-device').catch(() => {});
  const q = new URLSearchParams();
  if (dev) q.set('device', dev);
  if (act) q.set('action', act);
  q.set('limit', '500');
  const { rows } = await api('/api/log?' + q.toString());
  const tbody = $('#log-table tbody');
  tbody.innerHTML = '';
  for (const r of rows) {
    const tr = el('tr');
    tr.append(
      el('td', {}, fmtTime(r.ts)),
      el('td', {}, r.device || ''),
      el('td', {}, r.action || ''),
      el('td', {}, r.file || ''),
      el('td', {}, r.size != null ? String(r.size) : ''),
      el('td', {}, el('span', { className: 'badge ' + (r.status || '') }, r.status || '')),
      el('td', {}, r.err || ''),
    );
    tbody.append(tr);
  }
}
$('#log-reload').onclick = loadLog;
$('#log-csv').onclick = () => {
  const dev = $('#log-device').value;
  const act = $('#log-action').value;
  const q = new URLSearchParams();
  if (dev) q.set('device', dev);
  if (act) q.set('action', act);
  q.set('format', 'csv');
  q.set('limit', '100000');
  window.open('/api/log?' + q.toString());
};
