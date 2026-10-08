const path = require('path');
const fs = require('fs');
const express = require('express');
const log = require('./log');
const devices = require('./devices');
const deploy = require('./deploy');
const ws = require('./ws_collector');

const PORT = parseInt(process.env.PORT || '3030', 10);
const HOST = process.env.HOST || '0.0.0.0';
const DIST_DIR = path.resolve(__dirname, deploy.CFG.dist_dir);

const app = express();
app.use(express.json({ limit: '2mb' }));

app.use('/dist', express.static(DIST_DIR, { fallthrough: true }));

app.use(express.static(path.join(__dirname, 'public')));

app.get('/api/health', (_req, res) => res.json({ ok: true, ts: Date.now() }));

app.get('/api/devices', (_req, res) => res.json(devices.load()));

app.post('/api/devices', (req, res) => {
  const { ip, name } = req.body || {};
  if (!ip) return res.status(400).json({ err: 'ip required' });
  const list = devices.upsert({ ip, name: name || ip, added_at: Date.now() });
  res.json(list);
});

app.delete('/api/devices/:ip', (req, res) => {
  ws.stop(req.params.ip);
  res.json(devices.remove(req.params.ip));
});

app.get('/api/device/:ip/status', async (req, res) => {
  try {
    const s = await deploy.status(req.params.ip);
    devices.upsert({ ip: req.params.ip, last_seen: Date.now() });
    res.json(s);
  } catch (e) {
    res.status(502).json({ err: String(e.message || e) });
  }
});

app.get('/api/device/:ip/diff', async (req, res) => {
  try {
    const items = await deploy.diff(req.params.ip);
    res.json({ items });
  } catch (e) {
    res.status(502).json({ err: String(e.message || e) });
  }
});

app.post('/api/device/:ip/push', async (req, res) => {
  const { files } = req.body || {};
  if (!Array.isArray(files) || !files.length) return res.status(400).json({ err: 'files[] required' });
  try {
    const r = await deploy.pushMany(req.params.ip, files);
    res.json({ results: r });
  } catch (e) {
    res.status(500).json({ err: String(e.message || e) });
  }
});

app.get('/api/device/:ip/pull', async (req, res) => {
  const rp = req.query.path;
  if (!rp) return res.status(400).send('path required');
  try {
    const buf = await deploy.pullFile(req.params.ip, rp);
    log.append({ device: req.params.ip, action: 'pull', file: rp, size: buf.length, status: 'ok' });
    res.set('Content-Type', 'application/octet-stream');
    res.send(buf);
  } catch (e) {
    log.append({ device: req.params.ip, action: 'pull', file: rp, status: 'error', err: String(e.message || e) });
    res.status(502).send(String(e.message || e));
  }
});

app.post('/api/device/:ip/backup', async (req, res) => {
  try {
    const m = await deploy.backupConfigs(req.params.ip);
    res.json(m);
  } catch (e) {
    res.status(500).json({ err: String(e.message || e) });
  }
});

app.post('/api/device/:ip/reflash', async (req, res) => {
  const { firmwareUrl, spiffsUrl, pushFilesAfter } = req.body || {};
  try {
    const r = await deploy.reflash(req.params.ip, { firmwareUrl, spiffsUrl, pushFilesAfter });
    res.json(r);
  } catch (e) {
    res.status(500).json({ err: String(e.message || e) });
  }
});

app.get('/api/log', (req, res) => {
  const q = req.query || {};
  const rows = log.read({
    device: q.device,
    action: q.action,
    since: q.since ? parseInt(q.since, 10) : undefined,
    until: q.until ? parseInt(q.until, 10) : undefined,
    limit: q.limit ? parseInt(q.limit, 10) : 500,
  });
  if (q.format === 'csv') {
    res.set('Content-Type', 'text/csv');
    res.set('Content-Disposition', `attachment; filename="log-${Date.now()}.csv"`);
    return res.send(log.toCSV(rows));
  }
  res.json({ rows });
});

app.post('/api/device/:ip/collect/start', (req, res) => {
  ws.start(req.params.ip);
  log.append({ device: req.params.ip, action: 'collect_start', status: 'ok' });
  res.json({ ok: true });
});

app.post('/api/device/:ip/collect/stop', (req, res) => {
  ws.stop(req.params.ip);
  log.append({ device: req.params.ip, action: 'collect_stop', status: 'ok' });
  res.json({ ok: true });
});

app.get('/api/collect/status', (_req, res) => {
  res.json({ collectors: ws.getStatuses() });
});

app.get('/api/device/:ip/values', (req, res) => {
  res.json({ values: ws.getLatest(req.params.ip) });
});

app.get('/api/device/:ip/addrs', (req, res) => {
  res.json({ addrs: ws.listAddrs(req.params.ip) });
});

app.get('/api/device/:ip/history', (req, res) => {
  const { addr, since, until, limit, format } = req.query;
  if (!addr) return res.status(400).json({ err: 'addr required' });
  const rows = ws.getHistory(req.params.ip, addr, {
    since: since ? parseInt(since, 10) : undefined,
    until: until ? parseInt(until, 10) : undefined,
    limit: limit ? parseInt(limit, 10) : 5000,
  });
  if (format === 'csv') {
    const head = 'ts,iso,addr,v\n';
    const body = rows.map((r) => `${r.ts},${new Date(r.ts).toISOString()},${addr},${JSON.stringify(r.v)}`).join('\n');
    res.set('Content-Type', 'text/csv');
    res.set('Content-Disposition', `attachment; filename="${encodeURIComponent(addr)}.csv"`);
    return res.send(head + body + '\n');
  }
  res.json({ rows });
});

app.post('/api/history/cleanup', (_req, res) => {
  res.json(ws.cleanup() || { note: 'db disabled' });
});

app.listen(PORT, HOST, () => {
  console.log(`[local_server] http://${HOST}:${PORT}`);
  console.log(`[local_server] dist served from ${DIST_DIR}`);
  const list = devices.load();
  for (const d of list) {
    if (d.autostart_collect) ws.start(d.ip);
  }
});
