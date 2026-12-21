// Run after npm run build. Use an in-memory LittleFS and no network.
import assert from 'node:assert/strict';
import { gunzipSync } from 'node:zlib';

const files = new Map();
const writes = [];
let corrupt = false;
globalThis.fetch = async (url, options) => {
  const path = new URL(url).pathname;
  assert.equal(options.redirect, 'error');
  if (path === '/info') return Response.json({ config_name: 'test', chip_id: '123', fs_name: 'LittleFS' });
  if (path === '/status') return Response.json({ isOk: 'true', totalBytes: '917504', usedBytes: '561152' });
  if (path === '/edit') {
    assert.equal(options.method, 'POST');
    const file = options.body.get('data');
    assert.match(file.name, /^\/(main\.js|style\.css|index\.html|[a-z_]+\.chunk\.js)\.gz$/);
    writes.push(file.name);
    files.set(file.name.slice(0, -3), corrupt ? 'partial' : gunzipSync(await file.arrayBuffer()));
    return new Response('');
  }
  return files.has(path) ? new Response(files.get(path)) : new Response('', { status: 404 });
};
process.argv = ['node', 'deploy-ui.mjs', '192.0.2.1', 'test', '456'];
await assert.rejects(import('./deploy-ui.mjs?wrong'), /mismatch/);
assert.equal(writes.length, 0);
process.argv[4] = '123';
await import('./deploy-ui.mjs?first');
assert.equal(writes.length, 7);
assert.ok(writes.includes('/editor.chunk.js.gz'));
assert.equal(writes.at(-1), '/index.html.gz');
assert.match(files.get('/index.html').toString(), /main\.js\?v=[a-f0-9]{12}/);
writes.length = 0;
await import('./deploy-ui.mjs?repeat');
assert.equal(writes.length, 0);
files.delete('/signals.chunk.js');
corrupt = true;
await assert.rejects(import('./deploy-ui.mjs?partial'), /Verification failed/);
assert.deepEqual(writes, ['/signals.chunk.js.gz']);
console.log('UI deploy checks passed');
