// Два события одного запроса должны завершить только одну попытку.
const assert = require('node:assert/strict');
const source = require('node:fs').readFileSync(__dirname + '/../src/ajax.js','utf8')
  .replace(/^import .*$/m,'').replace('export ','');
for (const event of ['onerror','ontimeout']) {
  for (const method of ['GET','POST',undefined]) {
    for (const status of [0,200,400,409]) {
      let sent = 0, done = 0, failed = 0;
      class Request {
        open(type) { assert.equal(type, method || 'POST'); }
        setRequestHeader() {}
        send() {
          sent++;
          this.readyState = 4;
          this.status = status;
          this.onreadystatechange();
          if (!status) this[event]();
        }
      }
      const call = Function('XMLHttpRequest','setTimeout','process',source+'\nreturn getPost')
        (Request, fn => fn(), {env:{NODE_ENV:'production'}});
      call('/test','',() => done++,method,code => { assert.equal(code,status); failed++; });
      assert.equal(sent, !status && method === 'GET' ? 3 : 1);
      assert.equal(done, Number(status === 200));
      assert.equal(done + failed, 1);
    }
  }
}
