'use strict';
const assert = require('assert');
const m = require('./engine.js');
const state = m.createState();
const [meter, relay, sensor] = state.templates;
const [d1, d2, d5] = state.devices;
const serial = {baudrate: 9600, parity: 'N', stopBits: 1};
let tests = 0;
function test(name, fn) {
  fn();
  tests++;
  console.log('PASS ' + name);
}
function clone(value) { return JSON.parse(JSON.stringify(value)); }
function close(actual, expected) { assert(Math.abs(actual - expected) < 1e-4, `${actual} != ${expected}`); }

test('initial maps and import/export preserve IDs and parameters', () => {
  state.templates.forEach(template => assert.deepStrictEqual(m.importTemplate(m.exportTemplate(template)), template));
  assert(state.devices.every(device => device.writeEnabled === false));
});
test('device scan distinguishes response, exception, timeout and serial settings', () => {
  const rows = m.scanDevices(Object.assign({start: 1, end: 5}, serial));
  assert.deepStrictEqual(rows.map(x => x.status), ['response', 'exception', 'timeout', 'timeout', 'timeout']);
  const other = m.scanDevices({start: 5, end: 5, baudrate: 19200, parity: 'E', stopBits: 1});
  assert.strictEqual(other[0].status, 'exception');
  assert.strictEqual(m.scanDevices({start: 5, end: 5, baudrate: 19200, parity: 'N', stopBits: 1})[0].status, 'timeout');
});
test('all 247 addresses scan; invalid ranges fail', () => {
  assert.strictEqual(m.scanDevices(Object.assign({start: 1, end: 247}, serial)).length, 247);
  [{start: 0, end: 2}, {start: 2, end: 1}, {start: 1, end: 248}].forEach(range => assert.throws(() => m.scanDevices(Object.assign({}, range, serial))));
  assert.throws(() => m.scanDevices({start: 1, end: 1, baudrate: 9600, parity: 'invalid', stopBits: 1}));
});
test('register scan uses function selection and rejects out-of-range requests', () => {
  const settings = Object.assign({address: 1, fc: 3, start: 0, end: 5}, serial);
  assert.deepStrictEqual(m.scanRegisters(settings).map(x => x.raw), [2304, 0, 15432, 0xe666, 0x42f6, null]);
  assert.deepStrictEqual(m.scanRegisters(Object.assign({}, settings, {address: 2, fc: 1, end: 2})).map(x => x.raw), [0, 1, null]);
  assert.strictEqual(m.scanRegisters(Object.assign({}, settings, {address: 10}))[0].status, 'timeout');
  assert.strictEqual(m.scanRegisters(Object.assign({}, settings, {start: 65408, end: 65535})).length, 128);
  [{start: -1}, {end: 65536}, {end: 128}, {fc: 5}].forEach(change => assert.throws(() => m.scanRegisters(Object.assign({}, settings, change))));
});
test('decoded numeric values from demo maps', () => {
  close(m.readParameter(d1, meter.parameters[0]).value, 230.4);
  close(m.readParameter(d1, meter.parameters[1]).value, 1543.2);
  close(m.readParameter(d1, meter.parameters[2]).value, 123.45);
  close(m.readParameter(d5, sensor.parameters[0]).value, -4.2);
  close(m.readParameter(d5, sensor.parameters[1]).value, 52.7);
  assert.strictEqual(m.readParameter(d2, relay.parameters[2]).value, 1);
});
test('byte orders round trip all 32-bit types', () => {
  const known = {ABCD: [0x1234, 0x5678], BADC: [0x3412, 0x7856], CDAB: [0x5678, 0x1234], DCBA: [0x7856, 0x3412]};
  Object.keys(known).forEach(order => {
    assert.deepStrictEqual(m.encodeWords(0x12345678, {type: 'U32', order}), known[order]);
    assert.strictEqual(m.decodeWords(known[order], {type: 'U32', order}), 0x12345678);
    [{type: 'S32', raw: -123456789}, {type: 'FLOAT32', raw: 45.125}].forEach(({type, raw}) => {
      assert.strictEqual(m.decodeWords(m.encodeWords(raw, {type, order}), {type, order}), raw);
    });
  });
});
test('16-bit range, sign and precision', () => {
  assert.deepStrictEqual(m.encodeWords(-32768, {type: 'S16'}), [32768]);
  assert.strictEqual(m.decodeWords([32768], {type: 'S16'}), -32768);
  [65536, -1, 2.5, NaN].forEach(raw => assert.throws(() => m.encodeWords(raw, {type: 'U16'})));
  assert.throws(() => m.encodeWords(1e40, {type: 'FLOAT32', order: 'ABCD'}));
});
test('writes default to blocked; explicit enable allows valid simulated writes only', () => {
  const coil = relay.parameters[0];
  const enabled = Object.assign({}, d2, {writeEnabled: true});
  assert.strictEqual(m.writeParameter(d2, coil, 1).status, 'disabled');
  assert.strictEqual(m.readParameter(d2, coil).value, 0);
  assert.strictEqual(m.writeParameter(enabled, coil, 1).status, 'response');
  assert.strictEqual(m.readParameter(d2, coil).value, 1);
  assert.strictEqual(m.writeParameter(enabled, coil, 2).status, 'invalid');
  assert.strictEqual(m.writeParameter(enabled, Object.assign({}, coil, {writeReg: 10}), 1).status, 'exception');
  assert.strictEqual(m.writeParameter(enabled, relay.parameters[2], 1).status, 'disabled');
  assert.strictEqual(m.writeParameter(Object.assign({}, enabled, {address: 0}), coil, 1).status, 'invalid');
  assert.strictEqual(m.writeParameter(Object.assign({}, enabled, {baudrate: 19200}), coil, 0).status, 'timeout');
  assert.strictEqual(m.readParameter(d2, coil).value, 1);
  assert.strictEqual(m.writeParameter(enabled, coil, 0).status, 'response');
});
test('integer register write range and precision; no partial FC16 write', () => {
  const p = meter.parameters[3];
  const enabled = Object.assign({}, d1, {writeEnabled: true});
  assert.strictEqual(m.writeParameter(enabled, p, 99).status, 'invalid');
  assert.strictEqual(m.writeParameter(enabled, p, 2500.5).status, 'invalid');
  assert.strictEqual(m.writeParameter(enabled, p, 2500).status, 'response');
  assert.strictEqual(m.readParameter(d1, p).value, 2500);
  const p32 = Object.assign({}, p, {type: 'U32', writeFc: 16});
  assert.strictEqual(m.writeParameter(enabled, p32, 2000).status, 'exception');
  assert.strictEqual(m.readParameter(d1, p).value, 2500);
  assert.strictEqual(m.writeParameter(enabled, p, 2000).status, 'response');
  const energy = meter.parameters[4];
  assert.strictEqual(m.writeParameter(enabled, energy, 70000).status, 'response');
  assert.strictEqual(m.readParameter(d1, energy).value, 70000);
  assert.deepStrictEqual(m.scanRegisters(Object.assign({}, serial, {address: 1, fc: 3, start: 10, end: 11})).map(x => x.raw), [4464, 1]);
  assert.strictEqual(m.writeParameter(enabled, energy, 1000).status, 'response');
});
test('invalid templates reject version, size, duplicates, bad scale, function and address', () => {
  const edits = [
    t => { t.version = 2; }, t => { t.id = ''; }, t => { t.parity = 'X'; },
    t => { t.parameters.push(clone(t.parameters[0])); }, t => { t.parameters[0].scale = 0; },
    t => { t.parameters[0].readFc = 5; }, t => { t.parameters[1].readReg = 65535; },
    t => { t.parameters[1].access = 'RW'; t.parameters[1].writeFc = 6; },
    t => { t.parameters[0].min = 100; t.parameters[0].max = 0; },
    t => { t.parameters[0].description = 'x'.repeat(17000); },
    t => { t.parameters = Array.from({length: 49}, (_, i) => Object.assign({}, t.parameters[0], {id: 'p' + i})); }
  ];
  edits.forEach(edit => { const t = clone(meter); edit(t); assert.throws(() => m.validateTemplate(t)); });
  assert.throws(() => m.importTemplate('{'));
  assert.throws(() => m.importTemplate(' '.repeat(16385)));
});
test('read-only function frames and known CRC vector', () => {
  assert.deepStrictEqual(m.buildReadFrame(1, 3, 0, 10), [1, 3, 0, 0, 0, 10, 0xc5, 0xcd]);
  [1, 2, 3, 4].forEach(fc => assert.strictEqual(m.crc16(m.buildReadFrame(247, fc, 65535, 1)), 0));
  assert.throws(() => m.buildReadFrame(0, 3, 0, 1));
  assert.throws(() => m.buildReadFrame(1, 3, 65535, 2));
  assert.throws(() => m.buildReadFrame(1, 4, 0, 126));
  assert.throws(() => m.buildReadFrame(1, 1, 0, 2001));
});
test('write frames FC05, FC06 and FC16 with CRC and boundaries', () => {
  assert.deepStrictEqual(m.buildWriteFrame(1, 5, 0, [1]), [1, 5, 0, 0, 255, 0, 140, 58]);
  assert.deepStrictEqual(m.buildWriteFrame(1, 6, 5, [0x1234]).slice(0, -2), [1, 6, 0, 5, 0x12, 0x34]);
  const multiple = m.buildWriteFrame(1, 16, 8, [0x1234, 0x5678]);
  assert.deepStrictEqual(multiple.slice(0, -2), [1, 16, 0, 8, 0, 2, 4, 0x12, 0x34, 0x56, 0x78]);
  assert.strictEqual(m.crc16(multiple), 0);
  assert.throws(() => m.buildWriteFrame(1, 5, 0, [2]));
  assert.throws(() => m.buildWriteFrame(1, 6, 0, [0, 1]));
  assert.throws(() => m.buildWriteFrame(1, 16, 65535, [0, 1]));
  assert.throws(() => m.buildWriteFrame(0, 16, 0, [1]));
});
test('sparse templates fail before validation and export', () => {
  const invalid = clone(meter);
  delete invalid.parameters[1];
  assert.throws(() => m.validateTemplate(invalid));
  assert.throws(() => m.exportTemplate(invalid));
  assert.throws(() => m.importTemplate(JSON.stringify(invalid)));
});
test('sparse write words fail before frame construction', () => {
  assert.throws(() => m.buildWriteFrame(1, 6, 0, Array(1)));
  assert.throws(() => m.buildWriteFrame(1, 5, 0, Array(1)));
  const sparse = [1];
  sparse.length = 2;
  assert.throws(() => m.buildWriteFrame(1, 16, 0, sparse));
  assert.throws(() => m.buildWriteFrame(1, 16, 0, [1, undefined]));
  assert.throws(() => m.buildWriteFrame(1, 16, 0, [1, 65536]));
});
test('codec rejects malformed word counts, values, types and orders', () => {
  const u32 = {type: 'U32', order: 'ABCD'};
  const u16 = {type: 'U16'};
  [[1], [1, 2, 3], Array(2), [1, undefined], [1, 65536], [1, -1], [1, 1.5]].forEach(words => assert.throws(() => m.decodeWords(words, u32)));
  [[65536], [-1], [1.5], ['1'], Array(1), []].forEach(words => assert.throws(() => m.decodeWords(words, u16)));
  assert.throws(() => m.decodeWords([0], {type: 'UNKNOWN'}));
  assert.throws(() => m.decodeWords([0, 1], {type: 'U32', order: 'BAD'}));
  assert.throws(() => m.decodeWords([0, 1], {type: 'U32'}));
  assert.throws(() => m.decodeWords([0], {type: 'U16', order: 'BAD'}));
  assert.throws(() => m.encodeWords(0, {type: 'UNKNOWN'}));
  assert.throws(() => m.encodeWords(0, {type: 'U32', order: 'BAD'}));
  assert.strictEqual(m.decodeWords([65535], u16), 65535);
  assert.strictEqual(m.decodeWords([65535, 65535], u32), 4294967295);
});
console.log(`${tests} tests passed`);
