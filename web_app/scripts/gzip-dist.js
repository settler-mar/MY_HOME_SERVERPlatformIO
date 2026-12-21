const fs = require('fs');
const path = require('path');
const zlib = require('zlib');
const { createHash } = require('crypto');

const dist = path.resolve(__dirname, '..', 'dist');

const assets = fs.readdirSync(dist).filter(name => /\.(js|css)$/.test(name)).sort();
const hash = createHash('sha256');
for (const name of ['main.js', 'style.css', 'system.chunk.js', 'editor.chunk.js', 'signals.chunk.js', 'ha_discovery.chunk.js']) {
  if (!assets.includes(name)) throw new Error('Missing web asset: ' + name);
}
for (const name of assets) {
  if (Buffer.byteLength(name + '.gz') > 31) throw new Error('LittleFS filename too long: ' + name);
  const bytes = fs.readFileSync(path.join(dist, name));
  if (!bytes.length) throw new Error('Empty web asset: ' + name);
  hash.update(name).update(bytes);
  fs.writeFileSync(path.join(dist, name + '.gz'), zlib.gzipSync(bytes, {level: 9}));
}

// Keep LittleFS names stable. Change the browser URLs with the bundle.
const template = fs.readFileSync(path.join(__dirname, '../public/index.html'), 'utf8');
const version = hash.update(template).digest('hex').slice(0, 12);
const html = template.replace(/(main\.js|style\.css)(?:\?v=[^'"]*)?(?=['"])/g, '$1?v=' + version);
for (const name of ['main.js', 'style.css']) {
  if (!html.includes(name + '?v=' + version)) throw new Error('Missing HTML reference: ' + name);
}
fs.writeFileSync(path.join(dist, 'index.html.gz'), zlib.gzipSync(html, {level: 9}));
console.log('Web UI ' + version + ' · ' + (assets.length + 1) + ' files');
