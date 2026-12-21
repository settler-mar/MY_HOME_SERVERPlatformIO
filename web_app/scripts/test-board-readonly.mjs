import assert from 'node:assert/strict';
import { inspect } from './check-board-readonly.mjs';

const profile = 'kc868_a2_curtain_master';
const replies = {
  '/info': {config_name: profile, chip_id: 42, version: '3.9.5-1', fs_name: 'LittleFS'},
  '/status': {isOk: 'true', totalBytes: '80000', usedBytes: '10000'},
  '/rewriter-0': {id: 'rewriter-0', mode: []},
  '/list?dir=/config': [{name: 'private.json'}]
};
const paths = [];
async function transport(url, options) {
  assert.equal(options.method, 'GET');
  assert.equal(options.redirect, 'error');
  assert.equal(options.body, undefined);
  const path = url.slice('http://127.0.0.1'.length);
  assert.ok(Object.hasOwn(replies, path));
  paths.push(path);
  return Response.json(replies[path]);
}
const check = (chip = '42') => inspect('127.0.0.1', profile, chip, 68444, transport);
await assert.rejects(check('43'), /mismatch/);
assert.deepEqual(paths, ['/info']);
paths.length = 0;
assert.deepEqual(await check(), {profile, version:'3.9.5-1', freeBytes:70000, uiBytes:68444,
  spaceForUI:true, rules:0, hasRuleFiles:false});
assert.deepEqual(paths, Object.keys(replies));
replies['/status'].usedBytes = 20000;
replies['/rewriter-0'].mode.push('private');
replies['/list?dir=/config'].push({name:'rewriter-0.json.bak'});
const busy = await check();
assert.equal(busy.rules, 1);
assert.equal(busy.hasRuleFiles, true);
assert.equal(busy.spaceForUI, false);
assert.ok(!JSON.stringify(busy).includes('private'));
replies['/list?dir=/config'] = [];
await assert.rejects(check(), /directory/);
for (const invalid of [null, false, '', ' ', -1, 80001, '12.5']) {
  replies['/status'].usedBytes = invalid;
  await assert.rejects(check(), /LittleFS/);
}
console.log('Read-only board inspection passed');
