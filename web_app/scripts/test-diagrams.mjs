// Node.js 18+. Use only local configurations.
import assert from 'node:assert/strict';
import { readFileSync } from 'node:fs';
import { buildCatalog } from '../src/signals.mjs';
import { buildDiagrams } from '../src/diagrams.mjs';

const fixture = name => JSON.parse(readFileSync(new URL('../public/' + name, import.meta.url)));
function diagrams(rules, values = []) {
  const catalog = buildCatalog({ id: 'test', rules, values, mqtt: 'disabled' });
  const before = structuredClone({ rules, catalog });
  const result = buildDiagrams(catalog);
  assert.deepEqual({ rules, catalog }, before);
  return result;
}

const block = fixture('rewriter-0');
const sample = diagrams([block], fixture('values'));
assert.deepEqual(sample.map(rule => rule.id), block.mode_href.map(href => href.slice(1)));
assert.deepEqual(sample.map(rule => rule.outputs.length), [4, 3, 3, 4, 19]);
assert.deepEqual(sample[1].inputs, ['lanalog-33', 'lrewriter-0-11:id=0']);
assert.ok(sample[2].outputs.includes('ltds_out'));
assert.deepEqual(sample[3].inputs, ['lcounter-18.reacalc_dif', 'lcounter-23.reacalc_dif']);
assert.ok(sample[3].transforms.includes('L / R'));
assert.deepEqual(sample[4].delays, ['Интервал 100 с']);
assert.ok(sample[4].transforms[8].includes('Δ lcounter-18.reacalc → lcounter-18.reacalc_dif'));
assert.ok(sample.every(rule => !rule.unknown && !rule.feedback.length));

const rules = [{
  id: 'rewriter-1', mode: ['la', 'lb', 'la', 'lc', 'la', 'm/topic', null, 'le', 'lf'],
  mode_type: [1, 2, 6, 4, 1, 99, 1, 9, 8],
  mode_param: [
    { addr_out: 'lb', check: 0, val: 0, delay: 25, if_v1: ['ltemp'], if_mode: ['>'], if_v2: ['0'], is_or: 1 },
    { addr_out: 'la' }, { addr_out: 'lc', mode: 1, var_b: 0 },
    { addr_out: 'lc' }, { addr_out: 'lb', delay: 0 }, { addr_out: 'eout' }, null,
    { values: ['lx', 'lnot_used'], values_out: ['', 'nvalue'], values_method: [1, 3], values_method_fix_value: [1, 0] },
    { delay: 200, tact: 6, pause: 5, addr_out: 'lg' }
  ]
}];
const data = diagrams(rules);
assert.deepEqual(data.map(rule => rule.feedback), [['lb'], ['la'], [], ['lc'], ['lb'], [], [], []]);
assert.deepEqual(data[0].inputs, ['la', 'ltemp']);
assert.deepEqual(data[0].conditions, ['Вход = 0', 'is_or = 1', 'ltemp > 0']);
assert.ok(data[0].transforms.includes('Подстановка 0'));
assert.deepEqual(data[0].delays, ['Отправка через 25 мс']);
assert.equal(data[2].transforms[0], 'a / (bx + c) + d');
assert.deepEqual(data[4].delays, []);
assert.ok(data[5].unknown && data[5].title.includes('99'));
assert.deepEqual(data[5].outputs, ['eout']);
assert.equal(data[6].id, 'rewriter-1-9:id=7');
assert.deepEqual(data[6].inputs, ['le']);
assert.ok(data[6].transforms[0].startsWith('ch_0 · Константа 0 → nvalue'));
assert.equal(data[7].delays.length, 1);
assert.ok(data[7].delays[0].includes('Такт 6'));
assert.deepEqual(diagrams([]), []);
assert.ok(!sample[3].transforms.some(text => text.includes('out_right')));
const own = 'lrewriter-0-10:id=0.right';
const partial = diagrams([{
  id: 'rewriter-0', mode: ['lb', 'la', '', ''], mode_type: [10, 1, 1, 11],
  mode_param: [
    { input2: own, out_right: 'l' }, { if_v1: ['lfoo'], if_mode: ['>'], if_v2: ['0'] },
    { addr_out: 'lout' }, {}
  ]
}]);
assert.deepEqual(partial[0].inputs, ['lb', own]);
assert.deepEqual(partial[0].feedback, [own]);
assert.deepEqual(partial[1].inputs, ['la', 'lfoo']);
assert.deepEqual(partial[1].outputs, ['lrewriter-0-1:id=1']);
assert.deepEqual(partial[2].inputs, []);
assert.deepEqual(partial[2].outputs, ['lrewriter-0-1:id=2','lout']);
assert.ok(partial[3].outputs.includes('lrewriter-0-11:id=3.valid'));

const timing = diagrams([{
  id: 'rewriter-3', mode: ['la', 'lb', 'lc'], mode_type: [5, 8, 9],
  mode_param: [
    { mode: 1, param: 2, delay: 50, addr_out: 'lx' },
    { codes: ['111', '31'], codes_in: ['on', 'off'], codes_count: [2, 0], codes_pause: [4, 0], addr_out: 'ly' },
    { mehod: 1, mode: 2, addr_out: 'lz', interval_type: 1, interval: 3 }
  ]
}]);
assert.deepEqual(timing[0].delays, []);
assert.ok(timing[1].transforms[0].includes('111 · повторов 2 · пауза 4'));
assert.ok(timing[1].transforms[1].includes('31 · без ограничения · пауза 0'));
assert.deepEqual(timing[2].transforms, ['lc → lz · mode = 2']);
assert.deepEqual(timing[2].delays, ['Интервал 3 событий']);

const large = Array.from({ length: 40 }, (_, group) => ({
  id: 'rewriter-' + group, mode: Array(30).fill('lsource'), mode_type: Array(30).fill(1),
  mode_param: Array.from({ length: 30 }, (_, i) => ({ addr_out: 'lout.' + group + '.' + i }))
}));
const rows = diagrams(large);
assert.equal(rows.length, 1200);
assert.ok(rows.every((rule, i) => rule.outputs[1] === 'lout.' + Math.floor(i / 30) + '.' + i % 30));
console.log('ReSender diagrams passed:', sample.length, 'fixture rules,', data.length, 'edge cases,', rows.length, 'large profile');
