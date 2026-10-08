const fs = require('fs');
const path = require('path');
const zlib = require('zlib');

const dist = path.resolve(__dirname, '..', 'dist');

for (const name of fs.readdirSync(dist)) {
  if (!name.endsWith('.js') && !name.endsWith('.css')) continue;
  const source = path.join(dist, name);
  fs.writeFileSync(source + '.gz', zlib.gzipSync(fs.readFileSync(source), {level: 9}));
}
