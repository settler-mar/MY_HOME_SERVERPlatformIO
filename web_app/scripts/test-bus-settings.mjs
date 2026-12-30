// Проверяем формы и команды локально. Сеть не используется.
import assert from 'node:assert/strict';
import {readFileSync} from 'node:fs';
import {createRequire} from 'node:module';
import {busSettings,resetBuses} from '../src/dev/bus-settings.mjs';

const load = createRequire(new URL('../src/dev/bus-settings.mjs',import.meta.url));
const {JSDOM} = load('jsdom');
const {window} = new JSDOM('<main></main>',{url:'http://localhost/',runScripts:'outside-only'});
globalThis.sessionStorage = window.sessionStorage;
window.process = {env:{NODE_ENV:'development'}};
window.spa_page = {base_types:{}};
window.confirm = () => true;
const source = ['utils.js','randers/form.js','randers/port-fields.js','randers/actions.js'].map(file =>
  readFileSync(new URL('../src/'+file,import.meta.url),'utf8').replace(/^import .*$/gm,'').replace(/^export /gm,'')).join('\n');
const api = window.eval(source+'\nfunction require(){return {signalSelect,configurePorts,groupActions}}\n({render_form,serialize_form,linkChannelsPost})');
const bus = '/my_485', link = '/my_home_link';
const schema = path => busSettings('/pages'+path+'.json');
const get = (path,id) => busSettings(path,'',id ? '?id='+id : '');
function forms(path,id) {
  const page = schema(path);
  const values = get(path,id);
  assert.ok(!values.err,values.err);
  assert.ok(!JSON.stringify(page).includes('mqtt_prefix'));
  return page.data.filter(x => x.type === 'form').map(section => {
    const form = api.render_form(path.slice(1),{ ...section, types:page.types },values,path);
    assert.doesNotMatch(form.innerHTML,/\bundefined\b/,path);
    return form;
  });
}
function post(path,fields) {
  const result = busSettings(path,typeof fields === 'string' ? fields : new URLSearchParams(fields).toString());
  assert.ok(result.msg,result.err);
  return result;
}
function edit(path,id,fields) {
  return post(path,{bus_revision:get(bus).bus_revision,id,...fields});
}
for (const suffix of ['', '_air_control', '_curtain', '_device', '_nt38d01', '_relay']) {
  const page = JSON.parse(readFileSync(new URL('../../data/pages_base/my_485'+suffix+'.json',import.meta.url),'utf8'));
  assert.ok(!JSON.stringify(page).includes('mqtt_prefix'),page.url);
}
assert.equal(busSettings('/unknown'),null);
assert.equal(get(bus).device_count,5);
for (const d of get(bus).devices) forms(d.href.slice(0,d.href.indexOf(':')).replace('#','/'),d.address);
const [,timing,registry] = forms(bus);
const body = api.serialize_form(timing,{save_settings:1,bus_revision:1});
assert.ok(busSettings(bus,body.replace('retry_max_s=60','retry_max_s=1')).err);
post(bus,body);
assert.ok(busSettings(bus,body).err);
const list = api.serialize_form(registry,{save_devices:1,bus_revision:2});
assert.ok(busSettings(bus,list.replace('device[]=2','device[]=1')).err);
post(bus,list);
assert.equal(get(bus).devices.length,5);
edit(bus,0,{command:10});
post(bus,{command:6,...get(bus).discovered_devices[0]});
assert.equal(get(bus).device_count,6);
edit(bus+'_curtain',1,{command:4,action:'SET_POS',set_position:75});
assert.equal(get(bus+'_curtain',1).position,75);
edit(bus+'_relay',2,{command:10,channel:2,state:1});
assert.equal(get(bus+'_relay',2).output2,'On');
const probe = bus+'_device';
const temperatureForm = forms(probe,3).find(f => f.querySelector('[name=channel_mask]'));
assert.equal(temperatureForm.querySelectorAll('input[type=checkbox]').length,7);
temperatureForm.querySelector('[name=correction_2]').value = '-1.5';
post(probe,api.serialize_form(temperatureForm,{save_temperature:1,bus_revision:get(bus).bus_revision}));
assert.equal(get(probe,3).temperature_channels[1].value,'19.0');
temperatureForm.querySelector('[name=correction_2]').value = '50.1';
assert.ok(busSettings(probe,api.serialize_form(temperatureForm,{save_temperature:1,bus_revision:get(bus).bus_revision})).err);
assert.equal(get(probe,3).temperature_channels[1].value,'19.0');
edit(probe,3,{command:5,name:'Floor',baudrate:4800});
assert.equal(get(probe,3).baudrate,4800);
edit(probe,3,{command:8,new_address:13});
assert.equal(get(probe,13).name,'Floor');
assert.equal(get(bus+'_nt38d01',4).channel_count,1);
assert.equal(edit(bus+'_air_control',5,{command:2}).openBus,'#my_485');
assert.ok(get(bus+'_air_control',5).err);
const [,settings,channels] = forms(link);
assert.ok(channels.querySelectorAll('tr [data-port]').length >= 3);
const fields = api.linkChannelsPost(channels);
assert.ok(busSettings(link,fields.replace('channel_slot=1','channel_slot=0')).err);
assert.ok(busSettings(link,fields.replace('channel_address=lfloor_heating.remote.room_temperature','channel_address=m%2Ftest')).err);
assert.ok(busSettings(link,fields.replace('deleted_mask=0','deleted_mask=1')).err);
post(link,fields);
assert.ok(busSettings(link,fields).err);
post(link,api.serialize_form(settings,{save_settings:1,link_revision:get(link).link_revision}));
assert.ok(busSettings(link,'command=3&node_id=243&link_revision='+get(link).link_revision).err);
post(link,{command:1});
post(link,{command:2,...get(link).discovered[0]});
assert.equal(get(link).peers.length,2);
post(link,{command:3,node_id:49,link_revision:get(link).link_revision});
post(link,{command:7,row_count:0,operation:'clear',deleted_mask:7,link_revision:get(link).link_revision});
assert.equal(get(link).channels.length,0);
post(link,{command:7,row_count:1,operation:'replace',deleted_mask:0,link_revision:get(link).link_revision,
  channel_slot:'new',channel_action:'add',channel:243,channel_channel_id:9,channel_direction:1,
  channel_value_type:1,channel_address:''});
assert.equal(get(link).channel_address[0],'llink.243.9.tx');
resetBuses();
assert.equal(get(bus).device_count,5);
assert.equal(get(link).channels.length,3);
// Рабочая форма сохраняет черновик при конфликте ревизии.
window.process.env.NODE_ENV = 'production';
const submit = window.eval(source + `
  function getPost(url,body,ok,method,fail) {
    window.busPost = new URLSearchParams(body);
    fail(409);
  }
  function showAlert(message) { window.busAlert = message; }
  form_submit
`);
const template = JSON.parse(readFileSync(new URL('../../data/pages_base/my_485.json',import.meta.url),'utf8'));
const draft = api.render_form('my_485',template.data[1],{...get(bus),bus_revision:42},bus);
draft.elements.response_timeout.value = '1730';
submit.call(draft,{}, {save_settings:1});
assert.equal(window.busPost.get('bus_revision'),'42');
assert.equal(window.busPost.get('response_timeout'),'1730');
assert.match(window.busAlert,/Конфликт/);
assert.equal(draft.elements.response_timeout.value,'1730');
assert.equal(draft.dataset.busRevision,'42');
assert.equal(draft.classList.contains('loading'),false);
console.log('Проверены формы RS-485, пять типов устройств, поиск, каналы Link, конфликты и сброс.');
