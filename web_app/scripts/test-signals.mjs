// Run with Node 18+. Uses local fixtures only.
import assert from 'node:assert/strict';
import { readFileSync } from 'node:fs';
import { buildSignals } from '../src/signals.mjs';

const fixture = name => JSON.parse(readFileSync(new URL('../public/' + name, import.meta.url)));
const profiles = [
  { id: 'A', values: fixture('values'), rules: [fixture('rewriter-0')], mqtt: 'disabled', receivedAt: 5000 },
  { id: 'B', values: [{ code: 'tac.1.v', title: 'Voltage', val: 0, measured_at: 3000,
    channel: 0, instance: 'tac.1', type: 'in.analog', unit: 'V' },
    { code: 'control', type: 'out.analog', readback_code: 'control.reply', mqtt: 'lcontrol' }], receivedAt: 5000,
    rules: [{
      id: 'rewriter-2', mode: ['ltac.1.v', 'lb', 'lb', 'lmissing', 'm/topic', 'lx'],
      mode_type: [1, 1, 1, 1, 1, 1], mode_param: [
        { addr_out: 'lb', if_mode: ['>'], if_v1: ['lcheck'], if_v2: ['0'] },
        { addr_out: 'ltac.1.v' }, { addr_out: 'eout' }, { addr_out: 'nvalue' },
        { addr_out: 'lx' }, { addr_out: 'lx' }
      ]
    }] }
];
const before = structuredClone(profiles);
const nodes = buildSignals(profiles);
assert.deepEqual(profiles, before);
const at = (address, device = 'A') => nodes.find(n => n.address === address && n.device === device);
const destinations = (address, device) => at(address, device).outputs.map(edge => edge.address);
assert.equal(at('ltac.1.v').title, at('ltac.2.v').title);
assert.deepEqual(['ltac.1.v', 'ltac.2.v'].map(a => Number(at(a).value)), [220, 219]);
assert.equal(at('ltac.1.v').measuredAt, null);
assert.equal(at('ltac.1.v').mqtt, 'disabled');
const ntc = 'lrewriter-0-11:id=0';
assert.ok(destinations('lanalog-34').includes(ntc));
for (const to of ['ltds_in', 'ltds_out', 'ltemp_in']) assert.ok(destinations(ntc).includes(to));
assert.ok(at('lcounter-23.reacalc_dif').inputs.some(edge =>
  edge.address === 'lcounter-23.reacalc' && edge.rule.includes('values_out[7]')));
assert.ok(!destinations('lrewriter-0-9:id=4.ch_1').includes('lcounter-23.reacalc_dif'));
assert.deepEqual(destinations('m/ws_didgi/br'), ['lws-didgi.br']);
assert.ok(destinations('lclock.time_sh').includes('lws-didgi.txt'));
assert.equal(at('lcontrol', 'B').readback, 'lcontrol.reply');
assert.equal(at('lcontrol', 'B').cycle, false);
assert.deepEqual(at('lcontrol', 'B').inputs, []);
assert.ok(destinations(ntc).includes('lrewriter-0-12:id=1.u'));
assert.equal(at('l'), undefined);
assert.equal(at('0', 'B'), undefined);
assert.equal(at('ltac.1.v').cycle, false);
const second = at('ltac.1.v', 'B');
assert.deepEqual([second.value, second.channel, second.unit, second.instance, second.type], [0, 0, 'V', 'tac.1', 'in.analog']);
assert.equal(second.receivedAt - second.measuredAt, 2000);
for (const a of ['ltac.1.v', 'lb', 'lx']) assert.ok(at(a, 'B').cycle);
for (const a of ['eout', 'm/topic', 'lcheck']) assert.equal(at(a, 'B').cycle, false);
assert.ok(at('lmissing', 'B').unknown);
assert.deepEqual(destinations('lmissing', 'B'), ['lrewriter-2-1:id=3','nvalue']);
assert.deepEqual(destinations('m/topic', 'B'), ['lrewriter-2-1:id=4','lx']);
assert.deepEqual(destinations('lcheck', 'B'), ['lrewriter-2-1:id=0','lb']);
const fixed = buildSignals([{ id: 'C', rules: [{ id: 'rewriter-0', mode: ['lstart'], mode_type: [9],
  mode_param: [{ values: ['lfixed'], values_out: ['lfixed'], values_method: [3], values_method_fix_value: [42] }]
}] }]).find(n => n.address === 'lfixed');
assert.equal(fixed.cycle, false);
assert.deepEqual(fixed.inputs.map(edge => edge.address), ['lrewriter-0-9:id=0.st']);
console.log('Signal catalog passed:', nodes.length, 'nodes across two profiles');
