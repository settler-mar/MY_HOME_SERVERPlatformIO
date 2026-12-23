// Exercise the settings dialog with in-memory HTTP replies.
const assert = require('node:assert/strict');
const { readFileSync } = require('node:fs');
const { JSDOM } = require('jsdom');
const { window } = new JSDOM('<main></main>', { runScripts: 'outside-only' });
window.HTMLDialogElement.prototype.showModal = function () {};
window.HTMLElement.prototype.scrollIntoView = function () {};
const panel = window.document.querySelector('main');
let firmware = true, paused = 0, saves = 0;
const params = { addr_out: 'lb' };
function getPost(path, body, done) {
  const p = new URLSearchParams(body);
  if (path.includes('pause_status')) return done(JSON.stringify(firmware ? { pause_s: paused } : params));
  if (path === '/rewriter-0') return done(JSON.stringify({
    id: 'rewriter-0', mode: ['la'], mode_type: [1], mode_param: [params]
  }));
  if (p.has('pause_s')) {
    assert.equal(p.has('type'), false);
    paused = Number(p.get('pause_s'));
    return done(JSON.stringify({ pause_s: paused }));
  }
  assert.equal(p.get('type'), '1');
  assert.equal(p.get('disabled'), '1');
  params.disabled = 1;
  saves++;
  done(JSON.stringify({ id: 0, type: 1 }));
}
window.getPost = getPost;
const source = readFileSync(__dirname + '/../src/randers/settings.js', 'utf8')
  .replace(/^import .*$/gm, '').replace('export function', 'function')
  .replaceAll('process.env.NODE_ENV', '"production"');
const open = window.eval('const picker = () => {};\n' + source + '\nopenSettings');
const flush = () => new Promise(resolve => setImmediate(resolve));
async function test() {
  const route = { id: 'rewriter-0-1:id=0', address: 'la', params: { ...params }, type: 1 };
  open(panel, route, {}, new Map());
  await flush();
  const form = panel.querySelector('form');
  const pause = panel.querySelector('select[aria-label]');
  assert.ok(form.elements.min_on_ms && form.elements.next_addr && form.elements.feedback);
  const apply = panel.querySelector('dialog > button');
  pause.value = '-1';
  apply.click();
  await flush();
  assert.equal(paused, -1);
  apply.click();
  await flush();
  assert.equal(paused, 0);
  assert.equal(saves, 0);
  const submit = () => form.onsubmit({ preventDefault() {} });
  form.elements.max_on_ms.value = '10';
  form.elements.min_on_ms.value = '11';
  await submit();
  assert.match(form.querySelector('output').textContent, /Максимум/);
  form.elements.max_on_ms.value = form.elements.min_on_ms.value = '0';
  form.elements.disabled.value = '1';
  await submit();
  await submit();
  assert.equal(saves, 1);
  panel.replaceChildren();
  firmware = false;
  open(panel, route, {}, new Map());
  await flush();
  assert.equal(panel.querySelector('[name="disabled"]'), null);
  console.log('PASS: pause, resume, limits, permanent disable and legacy firmware');
}
test().catch(error => { console.error(error); process.exitCode = 1; });
