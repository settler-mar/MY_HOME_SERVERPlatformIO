'use strict';
// DOM integration test. No browser navigation, network, serial port, or hardware.
const assert = require('assert');
const fs = require('fs');
const path = require('path');
const {JSDOM} = require('jsdom');
const source = name => fs.readFileSync(path.join(__dirname, name), 'utf8');
const open = saved => {
  const dom = new JSDOM(source('index.html'), {url: 'https://prototype.invalid/', runScripts: 'outside-only'});
  const w = dom.window;
  const errors = [];
  w.addEventListener('error', event => errors.push(event.message));
  w.confirm = () => true;
  // jsdom has no layout or scrolling.
  w.HTMLElement.prototype.scrollIntoView = () => {};
  if (saved) Object.keys(saved).forEach(key => w.localStorage.setItem(key, saved[key]));
  w.eval(source('engine.js'));
  w.eval(source('app.js'));
  return {dom, w, doc: w.document, errors};
};
let checks = 0;
const test = (name, action) => { action(); checks++; console.log('PASS ' + name); };
const docText = element => element.textContent.replace(/\s+/g, ' ').trim();
const submit = (w, form) => form.dispatchEvent(new w.Event('submit', {bubbles: true, cancelable: true}));
const change = (w, input, value) => { input.value = String(value); input.dispatchEvent(new w.Event('change', {bubbles: true})); };
const input = (w, element, value) => { element.value = String(value); element.dispatchEvent(new w.Event('input', {bubbles: true})); };
const ctx = open();
const {w, doc, errors} = ctx;
const $ = selector => doc.querySelector(selector);
const $$ = selector => Array.from(doc.querySelectorAll(selector));
const tab = id => $(`[data-tab="${id}"]`).click();

test('boot: scanner and saved demo templates', () => {
  assert.strictEqual($('#scan').hidden, false);
  assert($('#templates').hidden);
  assert.strictEqual($('#template-select').options.length, 3);
  assert.strictEqual($$('#device-list tr').length, 3);
});
test('scan devices: response, exception, timeout', () => {
  const form = $('#device-scan');
  form.elements.end.value = '5';
  submit(w, form);
  const text = docText($('#device-results')).toLowerCase();
  assert(text.includes('response'));
  assert(text.includes('exception'));
  assert(text.includes('timeout'));
  assert(text.includes('demo power meter'));
  assert.strictEqual($$('#device-results tr').length, 5);
  assert.strictEqual($$('#device-list tr').length, 3);
});
test('register scan: raw zero and unsupported offset', () => {
  const form = $('#register-scan');
  form.elements.start.value = '0x0';
  form.elements.end.value = '0x5';
  submit(w, form);
  const text = docText($('#register-results')).toLowerCase();
  assert(text.includes('2304'));
  assert(text.includes('exception'));
  assert.strictEqual($$('#register-results tr').length, 6);
});
test('manual read: decoded power meter values', () => {
  tab('devices');
  assert.strictEqual($('#devices').hidden, false);
  $('#read-all').click();
  const text = docText($('#test-rows'));
  assert(text.includes('230.4'), text);
  assert(text.includes('1543.2'), text);
});
test('template edit: create, add from scan, save and reject invalid scale', () => {
  tab('templates');
  assert($('#delete-template').disabled, 'used template must be protected');
  $('#new-template').click();
  input(w, $('#model-fields input'), 'Test map');
  tab('scan');
  $('#register-results button').click();
  assert(!$('#templates').hidden);
  assert.strictEqual($$('#param-rows tr').length, 1);
  $('#save-template').click();
  assert.strictEqual($('#template-count').textContent, '4 / 6 saved templates');
  const scale = $('#param-rows td:nth-child(6) input');
  input(w, scale, 0);
  $('#save-template').click();
  assert($('#notice').classList.contains('error'));
  $('#discard-template').click();
  assert.strictEqual($('#param-rows td:nth-child(6) input').value, '1');
});
test('device settings: duplicate rejected; write explicitly enabled and confirmed', () => {
  tab('devices');
  $('#new-device').click();
  const form = $('#device-form');
  form.elements.address.value = '1';
  submit(w, form);
  assert($('#notice').classList.contains('error'));
  $('#cancel-device').click();
  change(w, $('#test-device'), 2);
  assert($('#test-rows .test-write button').disabled);
  const relayRow = $$('#device-list tr').find(row => row.cells[0].textContent === '2');
  relayRow.querySelector('button').click();
  form.elements.pollMs.value = '1234';
  form.elements.timeoutMs.value = '345';
  form.elements.pauseMs.value = '0';
  form.elements.retries.value = '0';
  form.elements.writeEnabled.checked = true;
  submit(w, form);
  assert(!$('#test-rows .test-write button').disabled);
  const writeBox = $('#test-rows .test-write');
  writeBox.querySelector('input').value = '1';
  w.confirm = () => false;
  writeBox.querySelector('button').click();
  assert.strictEqual($('#test-rows tr').cells[3].textContent, '—');
  w.confirm = () => true;
  writeBox.querySelector('button').click();
  assert.strictEqual($('#test-rows tr').cells[3].textContent, '1');
});
test('reopen: map and timing retained; write authorization cleared', () => {
  const snapshot = {};
  for (let i = 0; i < w.localStorage.length; i++) {
    const k = w.localStorage.key(i); snapshot[k] = w.localStorage.getItem(k);
  }
  const key = Object.keys(snapshot)[0];
  assert(key);
  const stored = JSON.parse(snapshot[key]);
  assert(stored.templates.some(t => t.name === 'Test map'));
  const relay = stored.devices.find(d => d.address === 2);
  assert.strictEqual(relay.pollMs, 1234);
  assert.strictEqual(relay.timeoutMs, 345);
  assert.strictEqual(relay.pauseMs, 0);
  assert.strictEqual(relay.retries, 0);
  const second = open(snapshot);
  assert.strictEqual(second.doc.querySelector('#template-count').textContent, '4 / 6 saved templates');
  const select = second.doc.querySelector('#test-device');
  change(second.w, select, 2);
  assert(second.doc.querySelector('#test-rows .test-write button').disabled);
  assert.deepStrictEqual(second.errors, []);
  second.dom.window.close();
});
test('diagnostics contains scan and read records', () => {
  tab('diagnostics');
  assert(!$('#diagnostics').hidden);
  assert($$('#diagnostic-log tr').length > 0);
  assert(docText($('#diagnostic-stats')).length > 0);
});
test('no uncaught errors', () => assert.deepStrictEqual(errors, []));
(async () => {
  tab('templates');
  const file = $('#file-import');
  const load = async json => {
    Object.defineProperty(file, 'files', {configurable: true, value: [{size: json.length, text: async () => json}]});
    await file.onchange();
  };
  const sample = w.ModbusPrototype.createState().templates[0];
  sample.parity = 'none';
  sample.name = '<img src=x onerror=alert(1)>';
  await load(JSON.stringify(sample));
  test('import duplicate as separate draft; normalize parity and escape names', () => {
    assert.strictEqual($('#model-fields select:nth-of-type(1)').value, '9600');
    const selects = $$('#model-fields select');
    assert.strictEqual(selects[1].value, 'N');
    assert.strictEqual($$('#model-fields img').length, 0);
    assert($('#model-fields input').value.includes('<img'));
    $('#save-template').click();
    assert.strictEqual($('#template-count').textContent, '5 / 6 saved templates');
  });
  let exported, filename;
  w.URL.createObjectURL = blob => { exported = blob; return 'blob:prototype-export'; };
  w.URL.revokeObjectURL = () => {};
  w.HTMLAnchorElement.prototype.click = function () { filename = this.download; };
  $('#export-template').click();
  const text = await new Promise((resolve, reject) => {
    const reader = new w.FileReader();
    reader.onload = () => resolve(reader.result);
    reader.onerror = reject;
    reader.readAsText(exported);
  });
  test('export triggers JSON download with stable map ID', () => {
    const template = w.ModbusPrototype.importTemplate(text);
    assert(filename.endsWith('.json'));
    assert(template.id.startsWith('model_'));
    assert.strictEqual(template.parity, 'N');
    assert.strictEqual(template.parameters[0].id, sample.parameters[0].id);
  });
  await load('{broken');
  test('malformed JSON is rejected without replacing saved map', () => {
    assert($('#notice').classList.contains('error'));
    assert.strictEqual($('#template-count').textContent, '5 / 6 saved templates');
  });
  test('invalid stored mixed-type address does not erase original on load', () => {
    const corrupt = w.ModbusPrototype.createState();
    const duplicate = JSON.parse(JSON.stringify(corrupt.devices[0]));
    duplicate.address = '1';
    corrupt.devices.push(duplicate);
    const key = 'my-home-modbus-prototype-v1';
    const raw = JSON.stringify(corrupt);
    const second = open({[key]:raw});
    assert(second.doc.querySelector('#notice').classList.contains('error'));
    assert.strictEqual(second.doc.querySelectorAll('#device-list tr').length, 3);
    assert.strictEqual(second.w.localStorage.getItem(key), raw);
    second.doc.querySelector('#new-template').click();
    second.doc.querySelector('#save-template').click();
    const backupKey = Array.from({length:second.w.localStorage.length}, (_,i) => second.w.localStorage.key(i)).find(k => k.startsWith(key + '-backup-'));
    assert(backupKey);
    assert.strictEqual(second.w.localStorage.getItem(backupKey), raw);
    assert.notStrictEqual(second.w.localStorage.getItem(key), raw);
    second.dom.window.close();
  });
  ctx.dom.window.close();
  console.log(checks + ' UI checks passed');
})().catch(error => { ctx.dom.window.close(); console.error(error); process.exitCode = 1; });
