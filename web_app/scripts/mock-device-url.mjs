import { readFileSync } from 'node:fs';

// В проекте device.js собирает webpack. Для тестов Node нужны абсолютные пути импорта.
const file = new URL('../src/dev/device.js', import.meta.url);
const source = readFileSync(file, 'utf8').replace(/from '(\.\.?\/[^']+\.mjs)'/g,
  (_, name) => 'from ' + JSON.stringify(new URL(name, file).href));
export const deviceURL = 'data:text/javascript;base64,' + Buffer.from(source).toString('base64');
