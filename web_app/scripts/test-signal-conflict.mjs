// Run the actual SPA retry closure with a small DOM substitute. No network.
import assert from 'node:assert/strict';
import { readFileSync } from 'node:fs';

const source = readFileSync(new URL('../src/spa.js', import.meta.url), 'utf8');
const start = source.indexOf('const retrySignals =');
const end = source.indexOf("getPost(url, '', function", start);
assert.ok(start > 0 && end > start);
const render = new Function('document', 'this_content', 'request', source.slice(start, end) + 'return retrySignals;');
const document = { createElement: tag => ({ tag, set innerHTML(value) { throw Error('Unsafe HTML: ' + value); } }) };
const content = { children: [], replaceChildren(...children) { this.children = children; } };
const owner = { page_request: 1, retries: 0, onhashchange() { this.retries++; } };
const retry = render.call(owner, document, content, 1);
const reason = 'Stored rule type unavailable. Original rules preserved. <img src=x onerror=alert(1)>';
retry(409, JSON.stringify({ err:reason }));
assert.deepEqual(content.children.map(node => [node.tag,node.textContent]), [['p',reason],['button','Reload signals']]);
content.children[1].onclick();
assert.equal(owner.retries,1);
for (const [status,body] of [[400,JSON.stringify({err:reason})],[409,'broken'],[409,'{"err":0}'],[409,'{}'],[undefined,undefined]]) {
  retry(status,body);
  assert.deepEqual(content.children.map(node => [node.tag,node.textContent]), [['button','Reload signals']]);
}
const old = content.children;
owner.page_request = 2;
retry(409, JSON.stringify({err:reason}));
assert.equal(content.children,old);
assert.match(source, /'GET', \(status, response\) => reject\(\{status, response\}\)/);
assert.match(source, /\.catch\(error => retrySignals\(error\?\.status, error\?\.response\)\)/);
console.log('Signal form conflict reason, safe text, old retry and stale request: PASS');
