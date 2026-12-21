// Node 18+. Read only. No redirects, WebSocket, commands or configuration output.
import { isIPv4 } from 'node:net';
import { pathToFileURL } from 'node:url';
import { stat } from 'node:fs/promises';

export async function inspect(host, profile, chip, uiBytes, transport = fetch) {
  if (!isIPv4(host) || !profile || !/^\d+$/.test(chip || '') || !Number.isSafeInteger(uiBytes) || uiBytes <= 0)
    throw Error('Expected IPv4, profile, numeric chip ID and UI size');
  async function read(path) {
    const response = await transport('http://' + host + path, {
      method: 'GET', redirect: 'error', signal: AbortSignal.timeout(10000)
    });
    if (!response.ok) throw Error(path + ' HTTP ' + response.status);
    try { return await response.json(); } catch { throw Error(path + ' invalid JSON'); }
  }
  const info = await read('/info');
  if (info.config_name !== profile || String(info.chip_id) !== chip || info.fs_name !== 'LittleFS')
    throw Error('Device or filesystem mismatch');
  const fs = await read('/status');
  function bytes(value) {
    return typeof value === 'string' && /^\d+$/.test(value) ? Number(value) : value;
  }
  const total = bytes(fs.totalBytes), used = bytes(fs.usedBytes);
  if (String(fs.isOk) !== 'true' || !Number.isSafeInteger(total) || !Number.isSafeInteger(used) ||
      total <= 0 || used < 0 || used > total)
    throw Error('Invalid LittleFS status');
  const result = { profile, version: info.version, freeBytes: total - used, uiBytes, spaceForUI: total - used >= uiBytes };
  if (profile === 'kc868_a2_curtain_master') {
    const rules = await read('/rewriter-0');
    if (rules.id !== 'rewriter-0' || !Array.isArray(rules.mode)) throw Error('Invalid ReSender group');
    result.rules = rules.mode.length;
    const files = await read('/list?dir=/config');
    if (!Array.isArray(files) || !files.length || files.some(f => typeof f?.name !== 'string' || !f.name))
      throw Error('Cannot verify configuration directory');
    result.hasRuleFiles = files.some(f => f.name.includes('rewriter-0'));
  }
  return result;
}

if (process.argv[1] && import.meta.url === pathToFileURL(process.argv[1]).href) {
  const [host, profile, chip] = process.argv.slice(2);
  const dir = new URL('../dist/', import.meta.url);
  const names = ['ha_discovery.chunk.js', 'editor.chunk.js', 'signals.chunk.js', 'system.chunk.js',
    'style.css', 'main.js', 'index.html'];
  let bytes = 0;
  for (const name of names) bytes += (await stat(new URL(name + '.gz', dir))).size;
  console.log(await inspect(host, profile, chip, bytes));
}
