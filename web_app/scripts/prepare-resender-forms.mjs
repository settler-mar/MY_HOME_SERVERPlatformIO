// Offline only. One group named ReSender, as on kc868_a2_curtain_master.
import { mkdir, readFile, writeFile } from 'node:fs/promises';
import { fileURLToPath, pathToFileURL } from 'node:url';
import { join } from 'node:path';

const source = new URL('../../data/pages_base/', import.meta.url);

export async function prepareForms(target) {
  const files = new Map();
  for (const name of ['rw/event.json', 'rw/logic.json', 'rewriter.json']) {
    const raw = await readFile(new URL(name, source));
    const form = JSON.parse(raw);
    if (form.type !== 'form' || !Array.isArray(form.data)) throw Error('Invalid form ' + name);
    files.set('pages_base/' + name, raw);
  }
  const page = JSON.parse(files.get('pages_base/rewriter.json'));
  const types = page.types.mode[0].variant;
  if (types[15] !== 'event' || types[16] !== 'logic') throw Error('Missing ReSender types');
  page.title = 'ReSender';
  page.url = '/rewriter-0';
  files.set('pages/rewriter-0.json', Buffer.from(JSON.stringify(page)));

  await mkdir(join(target, 'pages_base/rw'), { recursive: true });
  await mkdir(join(target, 'pages'), { recursive: true });
  for (const [path, bytes] of files) {
    const file = join(target, path);
    try {
      await writeFile(file, bytes, { flag: 'wx' });
    } catch (error) {
      if (error.code !== 'EEXIST') throw error;
    }
    if (!bytes.equals(await readFile(file))) throw Error('Content mismatch: ' + file);
    console.log(path, bytes.length);
  }
}

if (process.argv[1] && import.meta.url === pathToFileURL(process.argv[1]).href)
  await prepareForms(fileURLToPath(new URL('../../tmp/board49-forms-new/', import.meta.url)));
