// Node 18+. Upload only the web bundle. Never replace the LittleFS partition.
import { readFile } from 'node:fs/promises';
import { gunzipSync } from 'node:zlib';
import { isIPv4 } from 'node:net';

const [host, profile, chip] = process.argv.slice(2);
if (!isIPv4(host) || !profile || !chip)
  throw new Error('Usage: npm run deploy:ui -- <IPv4> <config_name> <chip_id>');

async function request(path, options = {}) {
  const response = await fetch('http://' + host + path, {
    redirect: 'error', signal: AbortSignal.timeout(15000), ...options
  });
  if (!response.ok) throw new Error(path + ' HTTP ' + response.status);
  return response;
}

const info = await (await request('/info')).json();
if (info.config_name !== profile || String(info.chip_id) !== chip || info.fs_name !== 'LittleFS')
  throw new Error('Device or filesystem mismatch');

const names = ['ha_discovery.chunk.js', 'editor.chunk.js', 'signals.chunk.js', 'system.chunk.js',
  'style.css', 'main.js', 'index.html'];
const files = [];
for (const name of names) {
  const gz = await readFile(new URL('../dist/' + name + '.gz', import.meta.url));
  files.push({ name, gz, bytes: gunzipSync(gz) });
}
const fs = await (await request('/status')).json();
const free = Number(fs.totalBytes) - Number(fs.usedBytes);
if (String(fs.isOk) !== 'true' || !(free >= files.reduce((sum, file) => sum + file.gz.length, 0)))
  throw new Error('Check LittleFS health and free space');

async function matches(file) {
  const reply = await request('/' + file.name + '?verify=' + Date.now());
  return file.bytes.equals(Buffer.from(await reply.arrayBuffer()));
}

// Install the entry page last. HTTP 200 alone does not confirm a complete write.
for (const file of files) {
  let same = false;
  try {
    same = await matches(file);
  } catch (error) {
    if (!error.message.endsWith(' HTTP 404')) throw error;
  }
  if (!same) {
    const form = new FormData();
    form.append('data', new Blob([file.gz]), '/' + file.name + '.gz');
    await (await request('/edit', { method: 'POST', body: form })).text();
    if (!await matches(file)) throw new Error('Verification failed: ' + file.name);
  }
  console.log(same ? 'Unchanged' : 'Verified', file.name);
}
