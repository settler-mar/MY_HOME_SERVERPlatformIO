// Тест выполняет отрисовку, отправку и загрузку форм без сетевых запросов.
import assert from 'node:assert/strict';
import {createRequire} from 'node:module';
import {readFileSync} from 'node:fs';
import {meterSettings, resetMeters} from '../src/dev/meter-settings.mjs';
const {JSDOM} = createRequire(import.meta.url)('jsdom');
const {window} = new JSDOM('<main></main>', {url:'http://localhost/',runScripts:'outside-only'});
globalThis.sessionStorage = window.sessionStorage;
window.process = {env:{ NODE_ENV:'development' }};
window.spa_page = {base_types:{}, onhashchange:() => {}};
const source = ['utils.js','randers/form.js','randers/port-fields.js','randers/actions.js'].map(file =>
  readFileSync(new URL('../src/'+file, import.meta.url), 'utf8')
    .replace(/^import .*$/gm,'').replace(/^export /gm,'')).join('\n');
let response;
window.showAlert = () => {};
window.submitMeter = (url,body,done) => {
  response = meterSettings(new URL(url).pathname, body);
  done(JSON.stringify(response));
};
const api = window.eval(source + `
  function require(){return {configurePorts,groupActions}}
  function getPost(url,body,done){window.submitMeter(url,body,done)}
  ({render_form, serialize_form})
`);
function render(id) {
  const page = meterSettings('/pages/' + id + '.json');
  const values = meterSettings(page.url);
  const form = api.render_form(id,page.data[0],values,page.url);
  window.document.querySelector('main').replaceChildren(form);
  return form;
}
for (const id of ['tac','kws']) {
  const tac = id === 'tac';
  const ref = readFileSync(new URL('../../src/module/'+(tac?'tac11xx':'kws_306l')+'.h',import.meta.url),'utf8');
  const labels = [...ref.split('_data_params[] = {')[1].split('};')[0].matchAll(/^\s*\{"([^"]+)"/gm)].map(m=>m[1]);
  const page = meterSettings('/pages/'+id+'.json');
  assert.deepEqual(page.types[id].slice(tac?3:1).map(c=>c.title),labels);
  const form = render(id);
  assert.equal(form.querySelectorAll('th').length, tac?28:46);
  const params = new URLSearchParams(api.serialize_form(form));
  assert.ok(!params.has('out_addr') && !params.has('addr_send') && !params.has('bus_requests'));
  assert.equal(params.get('read_period'),'100');
  const body = params.toString();
  for (const extra of ['&addr_send=other','&out_addr=bad','&read_period=40','&bus_revision=0','&bus_requests=0'])
    assert.ok(meterSettings('/'+id,body+extra).err);
  if (!tac) {
    assert.equal(form.querySelectorAll('td select').length,41);
    assert.equal(form.querySelector('[name=kws_param_29]').options.length,6);
    assert.equal(form.querySelector('[name=kws_param_30]').options.length,4);
    for (const btn of form.querySelectorAll('td input[type=submit]')) {
      assert.match(btn.value,/^Clear (Energy|Timer)$/);
      btn.click();
      assert.match(response.msg,/simulated/);
      assert.equal(meterSettings('/kws306l').ports_revision,1);
    }
    params.set('kws_addr','1');
    assert.ok(meterSettings('/kws',params.toString()).err);
    params.set('kws_addr','247');
    params.set('kws_param_23','0');
    params.set('kws_param_30','4');
    assert.ok(meterSettings('/kws',params.toString()).err);
    params.set('kws_param_30','3');
  } else {
    params.set('retry_first_s','61');
    assert.ok(meterSettings('/tac',params.toString()).err);
    params.set('retry_first_s','15');
    const type = form.querySelector('[name=tac_device_type]');
    type.value='1';
    type.dispatchEvent(new window.Event('change'));
    assert.ok(form.querySelector('[name=tac_param_3]').closest('td').classList.contains('unsupported'));
    assert.ok(!form.querySelector('[name=tac_param_18]').closest('td').classList.contains('unsupported'));
  }
  params.set('chech_offline_period','0');
  params.set('read_period',tac?'21474837':'256');
  assert.ok(meterSettings('/'+id,params.toString()).err);
  params.set('read_period',tac?'21474836':'255');
  const result = meterSettings('/'+id,params.toString());
  assert.equal(result.ports_revision,2,result.err);
  assert.ok(meterSettings('/'+id,params.toString()).err);
  const loaded = meterSettings(tac?'/tac11xx':'/kws306l');
  assert.equal(loaded.chech_offline_period,0);
  assert.equal(loaded.read_period,tac?21474836:255);
  assert.equal(loaded[id + (tac?'_param_14':'_param_23')][0],1);
  assert.equal(loaded[id+'_addr'].length,tac?4:1);
  assert.equal(render(tac?'tac11xx':'kws306l').elements.read_period.value,String(loaded.read_period));
}
const tacForm = render('tac11xx');
const tacInputs = tacForm.querySelectorAll('[name=tac_addr]');
tacInputs[4].value = '6';
tacForm.querySelectorAll('[name=tac_device_type]')[4].value = '1';
tacForm.querySelectorAll('[name=tac_param_18]')[4].value = '3';
tacForm.querySelectorAll('[name=tac_param_3]')[4].value = '2';
tacForm.querySelector(':scope > [type=submit]').click();
assert.equal(response.ports_revision,3,response.err);
assert.equal(tacForm.dataset.busRevision,'3');
assert.equal(meterSettings('/tac').tac_param_18[4],3);
assert.equal(meterSettings('/tac').tac_param_3[4],0);
assert.equal(meterSettings('/tac').tac_addr[4],6);
assert.equal(meterSettings('/tac').tac_param_14[4],1);
resetMeters();
assert.equal(meterSettings('/kws').ports_revision,1);
assert.equal(meterSettings('/tac').ports_revision,1);
console.log('Таблицы KWS и TAC, команды, диапазоны и повторное открытие проверены.');
