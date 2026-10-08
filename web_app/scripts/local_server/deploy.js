const fs = require('fs');
const path = require('path');
const crypto = require('crypto');
const FormData = require('form-data');
const fetch = require('node-fetch');
const log = require('./log');

const CFG = JSON.parse(fs.readFileSync(path.join(__dirname, 'deploy.config.json'), 'utf8'));
const MANIFEST_DIR = path.join(__dirname, 'manifests');
const BACKUP_DIR = path.join(__dirname, 'backups');
if (!fs.existsSync(MANIFEST_DIR)) fs.mkdirSync(MANIFEST_DIR, { recursive: true });
if (!fs.existsSync(BACKUP_DIR)) fs.mkdirSync(BACKUP_DIR, { recursive: true });

const DIST_DIR = path.resolve(__dirname, CFG.dist_dir);
const PAGES_BASE_DIR = CFG.pages_base_dir ? path.resolve(__dirname, CFG.pages_base_dir) : null;

const DEFAULT_TIMEOUT = 20000;

function hashBuffer(buf) {
  return crypto.createHash('sha256').update(buf).digest('hex');
}

function matchGlob(name, globs) {
  for (const g of globs) {
    const re = new RegExp(
      '^' + g.replace(/[.+^${}()|[\]\\]/g, '\\$&').replace(/\*/g, '[^/]*') + '$',
    );
    if (re.test(name)) return true;
  }
  return false;
}

function isConfig(remoteName) {
  const n = remoteName.startsWith('/') ? remoteName : '/' + remoteName;
  return CFG.configs.includes(n);
}

function isSkipped(name) {
  return matchGlob(name, CFG.skip || []);
}

function listLocalFiles() {
  const out = [];
  function walk(absDir, prefix) {
    if (!fs.existsSync(absDir)) return;
    for (const entry of fs.readdirSync(absDir, { withFileTypes: true })) {
      const abs = path.join(absDir, entry.name);
      const rel = prefix ? prefix + '/' + entry.name : entry.name;
      if (entry.isDirectory()) {
        walk(abs, rel);
      } else {
        if (isSkipped(rel)) continue;
        if (!matchGlob(rel, CFG.ui_globs || [])) continue;
        const buf = fs.readFileSync(abs);
        out.push({
          abs,
          remote: '/' + rel,
          size: buf.length,
          hash: hashBuffer(buf),
        });
      }
    }
  }
  walk(DIST_DIR, '');
  if (PAGES_BASE_DIR && fs.existsSync(PAGES_BASE_DIR)) {
    walk(PAGES_BASE_DIR, 'pages_base');
  }
  return out;
}

async function listRemoteFiles(ip, dir = '/') {
  const url = `http://${ip}/list?dir=${encodeURIComponent(dir)}`;
  const res = await fetch(url, { timeout: DEFAULT_TIMEOUT });
  if (!res.ok) throw new Error(`list ${dir} HTTP ${res.status}`);
  const arr = await res.json();
  const files = [];
  for (const e of arr) {
    const name = e.name.startsWith('/') ? e.name : '/' + e.name;
    if (e.type === 'dir') {
      try {
        const sub = await listRemoteFiles(ip, name);
        files.push(...sub);
      } catch (_) {}
    } else {
      files.push({ name, size: parseInt(e.size, 10) || 0 });
    }
  }
  return files;
}

async function pullFile(ip, remotePath) {
  const url = `http://${ip}${remotePath}`;
  const res = await fetch(url, { timeout: DEFAULT_TIMEOUT });
  if (!res.ok) throw new Error(`pull ${remotePath} HTTP ${res.status}`);
  return Buffer.from(await res.arrayBuffer());
}

async function pushFile(ip, remotePath, buf) {
  const form = new FormData();
  form.append('data', buf, { filename: remotePath, contentType: 'application/octet-stream' });
  const url = `http://${ip}/edit`;
  const res = await fetch(url, { method: 'POST', body: form, timeout: 60000 });
  if (!res.ok) throw new Error(`push ${remotePath} HTTP ${res.status}`);
  return true;
}

async function deleteFile(ip, remotePath) {
  const url = `http://${ip}/edit?path=${encodeURIComponent(remotePath)}`;
  const res = await fetch(url, { method: 'DELETE', timeout: DEFAULT_TIMEOUT });
  if (!res.ok) throw new Error(`delete ${remotePath} HTTP ${res.status}`);
  return true;
}

async function status(ip) {
  const res = await fetch(`http://${ip}/status`, { timeout: 5000 });
  if (!res.ok) throw new Error(`status HTTP ${res.status}`);
  return await res.json();
}

function manifestPath(ip) {
  return path.join(MANIFEST_DIR, ip.replace(/[^a-zA-Z0-9._-]/g, '_') + '.json');
}

function loadManifest(ip) {
  const p = manifestPath(ip);
  if (!fs.existsSync(p)) return {};
  try { return JSON.parse(fs.readFileSync(p, 'utf8')); } catch { return {}; }
}

function saveManifest(ip, m) {
  fs.writeFileSync(manifestPath(ip), JSON.stringify(m, null, 2));
}

async function diff(ip) {
  const local = listLocalFiles();
  const remote = await listRemoteFiles(ip, '/');
  const manifest = loadManifest(ip);

  const remoteByName = new Map(remote.map((r) => [r.name, r]));
  const items = [];

  for (const f of local) {
    const isCfg = isConfig(f.remote);
    const r = remoteByName.get(f.remote) || remoteByName.get(f.remote + '.gz');
    const prev = manifest[f.remote];
    let state;
    if (!r) state = 'missing';
    else if (prev && prev.hash === f.hash) state = 'same';
    else if (r.size === f.size && prev && prev.size === f.size) state = 'same';
    else state = 'changed';
    items.push({
      remote: f.remote,
      size: f.size,
      hash: f.hash,
      remote_size: r ? r.size : null,
      state,
      is_config: isCfg,
      selectable: !isCfg,
    });
  }
  return items;
}

async function pushMany(ip, remotePaths, { onProgress } = {}) {
  const local = listLocalFiles();
  const byRemote = new Map(local.map((f) => [f.remote, f]));
  const manifest = loadManifest(ip);
  const results = [];
  let i = 0;
  for (const rp of remotePaths) {
    i++;
    if (isConfig(rp)) {
      results.push({ remote: rp, status: 'skipped', reason: 'config' });
      log.append({ device: ip, action: 'push', file: rp, status: 'skipped', err: 'config excluded' });
      continue;
    }
    const f = byRemote.get(rp);
    if (!f) {
      results.push({ remote: rp, status: 'missing_local' });
      log.append({ device: ip, action: 'push', file: rp, status: 'error', err: 'missing_local' });
      continue;
    }
    try {
      const buf = fs.readFileSync(f.abs);
      await pushFile(ip, rp, buf);
      manifest[rp] = { size: f.size, hash: f.hash, ts: Date.now() };
      results.push({ remote: rp, status: 'ok', size: f.size, hash: f.hash });
      log.append({ device: ip, action: 'push', file: rp, size: f.size, hash: f.hash, status: 'ok' });
    } catch (e) {
      results.push({ remote: rp, status: 'error', err: String(e.message || e) });
      log.append({ device: ip, action: 'push', file: rp, status: 'error', err: String(e.message || e) });
    }
    if (onProgress) onProgress({ i, total: remotePaths.length, remote: rp });
  }
  saveManifest(ip, manifest);
  return results;
}

async function backupConfigs(ip) {
  const ts = new Date().toISOString().replace(/[:.]/g, '-');
  const dir = path.join(BACKUP_DIR, ip.replace(/[^a-zA-Z0-9._-]/g, '_'), ts);
  fs.mkdirSync(dir, { recursive: true });
  const items = [];
  for (const cfg of CFG.configs) {
    try {
      const buf = await pullFile(ip, cfg);
      const dest = path.join(dir, cfg.replace(/^\//, '').replace(/\//g, '_'));
      fs.writeFileSync(dest, buf);
      items.push({ remote: cfg, local: dest, size: buf.length, hash: hashBuffer(buf) });
      log.append({ device: ip, action: 'backup', file: cfg, size: buf.length, status: 'ok' });
    } catch (e) {
      items.push({ remote: cfg, status: 'missing', err: String(e.message || e) });
      log.append({ device: ip, action: 'backup', file: cfg, status: 'missing', err: String(e.message || e) });
    }
  }
  const manifest = { ts: Date.now(), dir, items };
  fs.writeFileSync(path.join(dir, '_manifest.json'), JSON.stringify(manifest, null, 2));
  return manifest;
}

async function restoreConfigs(ip, backupDir) {
  const manifest = JSON.parse(fs.readFileSync(path.join(backupDir, '_manifest.json'), 'utf8'));
  const results = [];
  for (const it of manifest.items) {
    if (!it.local || !fs.existsSync(it.local)) continue;
    try {
      const buf = fs.readFileSync(it.local);
      await pushFile(ip, it.remote, buf);
      results.push({ remote: it.remote, status: 'ok' });
      log.append({ device: ip, action: 'restore', file: it.remote, size: buf.length, status: 'ok' });
    } catch (e) {
      results.push({ remote: it.remote, status: 'error', err: String(e.message || e) });
      log.append({ device: ip, action: 'restore', file: it.remote, status: 'error', err: String(e.message || e) });
    }
  }
  return results;
}

async function waitAlive(ip, timeoutMs = 120000) {
  const deadline = Date.now() + timeoutMs;
  while (Date.now() < deadline) {
    try {
      const r = await fetch(`http://${ip}/status`, { timeout: 2000 });
      if (r.ok) return true;
    } catch (_) {}
    await new Promise((r) => setTimeout(r, 2000));
  }
  return false;
}

async function autoUpdateFirmware(ip, binUrl) {
  const url = `http://${ip}/auto_update?url=${encodeURIComponent(binUrl)}`;
  log.append({ device: ip, action: 'auto_update', file: binUrl, status: 'start' });
  try {
    const res = await fetch(url, { timeout: 180000 });
    const text = await res.text();
    log.append({ device: ip, action: 'auto_update', file: binUrl, status: res.ok ? 'ok' : 'error', err: res.ok ? undefined : text });
    return { ok: res.ok, text };
  } catch (e) {
    log.append({ device: ip, action: 'auto_update', file: binUrl, status: 'error', err: String(e.message || e) });
    throw e;
  }
}

async function autoUpdateSpiffs(ip, binUrl) {
  const url = `http://${ip}/auto_update_spiffs?url=${encodeURIComponent(binUrl)}`;
  log.append({ device: ip, action: 'auto_update_spiffs', file: binUrl, status: 'start' });
  try {
    const res = await fetch(url, { timeout: 180000 });
    const text = await res.text();
    log.append({ device: ip, action: 'auto_update_spiffs', file: binUrl, status: res.ok ? 'ok' : 'error', err: res.ok ? undefined : text });
    return { ok: res.ok, text };
  } catch (e) {
    log.append({ device: ip, action: 'auto_update_spiffs', file: binUrl, status: 'error', err: String(e.message || e) });
    throw e;
  }
}

async function reflash(ip, { firmwareUrl, spiffsUrl, pushFilesAfter = true } = {}) {
  const steps = [];
  log.append({ device: ip, action: 'reflash', status: 'start' });

  const backup = await backupConfigs(ip);
  steps.push({ step: 'backup', ok: true, dir: backup.dir, items: backup.items.length });

  if (firmwareUrl) {
    const r = await autoUpdateFirmware(ip, firmwareUrl);
    steps.push({ step: 'firmware', ok: r.ok, text: r.text });
    const alive = await waitAlive(ip, 180000);
    steps.push({ step: 'reboot_firmware', ok: alive });
    if (!alive) {
      log.append({ device: ip, action: 'reflash', status: 'error', err: 'device not alive after firmware' });
      return { ok: false, steps };
    }
  }

  if (spiffsUrl) {
    const r = await autoUpdateSpiffs(ip, spiffsUrl);
    steps.push({ step: 'spiffs', ok: r.ok, text: r.text });
    const alive = await waitAlive(ip, 180000);
    steps.push({ step: 'reboot_spiffs', ok: alive });
    if (!alive) {
      log.append({ device: ip, action: 'reflash', status: 'error', err: 'device not alive after spiffs' });
      return { ok: false, steps };
    }
  } else if (pushFilesAfter) {
    const local = listLocalFiles().filter((f) => !isConfig(f.remote));
    const pushed = await pushMany(ip, local.map((f) => f.remote));
    steps.push({ step: 'push_files', ok: true, count: pushed.filter((p) => p.status === 'ok').length });
  }

  const restored = await restoreConfigs(ip, backup.dir);
  steps.push({ step: 'restore', ok: true, items: restored.length });

  log.append({ device: ip, action: 'reflash', status: 'ok' });
  return { ok: true, steps, backup_dir: backup.dir };
}

module.exports = {
  CFG,
  listLocalFiles,
  listRemoteFiles,
  pullFile,
  pushFile,
  deleteFile,
  status,
  diff,
  pushMany,
  backupConfigs,
  restoreConfigs,
  autoUpdateFirmware,
  autoUpdateSpiffs,
  reflash,
  isConfig,
};
