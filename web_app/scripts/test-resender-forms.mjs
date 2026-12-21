// Node 18+. No device, build or network required.
import assert from 'node:assert/strict';
import { mkdtemp, readFile, readdir, rm, writeFile } from 'node:fs/promises';
import { tmpdir } from 'node:os';
import { join } from 'node:path';
import { prepareForms } from './prepare-resender-forms.mjs';

const target = await mkdtemp(join(tmpdir(), 'my-home-forms-'));
const source = new URL('../../data/pages_base/', import.meta.url);
try {
  await prepareForms(target);
  await prepareForms(target);
  assert.deepEqual((await readdir(target)).sort(), ['pages', 'pages_base']);
  assert.deepEqual(await readdir(join(target, 'pages')), ['rewriter-0.json']);
  assert.deepEqual((await readdir(join(target, 'pages_base'))).sort(), ['rewriter.json', 'rw']);
  assert.deepEqual((await readdir(join(target, 'pages_base/rw'))).sort(), ['event.json', 'logic.json']);
  for (const path of ['rw/event.json', 'rw/logic.json', 'rewriter.json']) {
    assert.deepEqual(await readFile(join(target, 'pages_base', path)), await readFile(new URL(path, source)));
  }
  const template = JSON.parse(await readFile(new URL('rewriter.json', source)));
  const pagePath = join(target, 'pages/rewriter-0.json');
  const output = await readFile(pagePath, 'utf8');
  const page = JSON.parse(output);
  assert.deepEqual(page, { ...template, title: 'ReSender', url: '/rewriter-0' });
  assert.equal(output, JSON.stringify(page));
  assert.equal(page.types.mode[0].variant[15], 'event');
  assert.equal(page.types.mode[0].variant[16], 'logic');
  await writeFile(pagePath, 'existing');
  await assert.rejects(prepareForms(target), /Content mismatch/);
  assert.equal(await readFile(pagePath, 'utf8'), 'existing');
  console.log('ReSender forms verified');
} finally {
  await rm(target, { recursive: true, force: true });
}
