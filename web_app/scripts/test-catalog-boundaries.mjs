// Локальный каталог одной платы. Сеть и устройство не нужны.
import assert from 'node:assert/strict';
import { buildCatalog, buildSignals } from '../src/signals.mjs';
import { portCatalog } from '../src/port-catalog.mjs';
import { assignOutputs, localOutputs } from '../src/dev/rule-links.mjs';

const a = { code:'a', val:0, mqtt:'mA/a' };
const b = { code:'a', val:null, mqtt:'mB/a' };
for (const values of [[a,b],[b,a],[a,a]]) {
  assert.throws(() => buildCatalog({ values }), /Duplicate signal/);
  assert.throws(() => portCatalog(values, []), /Duplicate signal/);
}
assert.deepEqual(buildSignals([{ id:'A', values:[a] },{ id:'B', values:[b] }])
  .filter(n => n.address === 'la').map(n => n.value), [0,null]);

// /values can mix top-level rule results with device groups in one response.
const panelInputs = [
  { code:'ads1115-48.3', type:'in.analog', val:3.75, unit:'V' },
  { code:'counter-39.rate', type:'in.analog', val:12, unit:'imp/s' },
  { code:'ads1115-48.2', type:'in.analog', val:2.25, unit:'V' }
];
const panelResults = [
  { code:'rewriter-0-3:id=0', type:'in.analog', val:9.94, unit:'atm' },
  { code:'rewriter-0-14:id=1', type:'in.analog', val:0, unit:'µSv/h' },
  { code:'rewriter-0-3:id=2', type:'in.analog', val:2.98, unit:'atm' }
];
const panelValues = [panelResults[0], { title:'ADS1115', data:[panelInputs[0],panelInputs[2]] },
  panelResults[1], { title:'Counter 39', data:[panelInputs[1]] }, panelResults[2]];
const panelRules = [{ id:'rewriter-0', mode:panelInputs.map(v => 'l'+v.code),
  mode_type:[3,14,3], mode_href:panelResults.map(v => '#'+v.code), rs_next:3, rs_channels:{},
  mode_param:panelResults.map(v => ({ addr_out:'l'+v.code, publish_value:1, unit:v.unit })) }];
const expectedPanel = [...panelInputs,...panelResults];
const observedPanel = buildCatalog({ values:panelValues }).nodes;
const routedPanel = buildCatalog({ values:panelValues, rules:panelRules }).nodes;
const panelPorts = portCatalog(panelValues, panelRules);
for (const collection of [observedPanel,routedPanel,panelPorts]) assert.equal(collection.length,expectedPanel.length);
for (const field of expectedPanel) {
  const key = 'l'+field.code;
  for (const collection of [observedPanel,routedPanel]) {
    const node = collection.find(n => n.address === key);
    assert.ok(node && !node.unknown && node.source,field.code);
    assert.equal(node.value,field.val);
  }
  const port = panelPorts.find(p => p.key === key);
  assert.ok(port,field.code);
  assert.equal(port.val,field.val);
}
for (const [i,field] of panelInputs.entries())
  assert.ok(routedPanel.find(n => n.address === 'l'+field.code).outputs.some(e => e.address === 'l'+panelResults[i].code));

const key = 'lrewriter-0-1:id=6';
const group = { id:'rewriter-0', mode:['lgpio.3'], mode_href:['#'+key.slice(1)], mode_type:[1],
  mode_param:[{ addr_out:'lgpio.2', publish_value:0 }], rs_next:7, rs_channels:{} };
const other = { ...group, mode:['lb'] };
for (const rules of [[group,other],[other,group]]) {
  assert.throws(() => buildCatalog({ rules }), /Duplicate rule/);
  assert.throws(() => portCatalog([], rules), /Duplicate rule/);
}
const hasSource = params => portCatalog([], [{ ...group, mode_param:[params] }]).some(p => p.key === key);
assert.ok(hasSource(group.mode_param[0]));
assert.ok(hasSource({ addr_out:key }));
assert.ok(hasSource({ addr_out:'lgpio.2', publish_value:1 }));
assert.deepEqual(portCatalog([{code:'gpio.0'},{code:'gpio.1',port:{key:99}}], []).map(p => p.key),
  ['lgpio.0','lgpio.1']);
for (const type of [0,3,5,9,10,14,17]) {
  const id = 'rewriter-0-' + type + ':id=6';
  const rule = { ...group, mode_type:[type], mode_href:['#' + id], rs_channels:{6:[]} };
  const params = { addr_out:type === 9 ? 'l'+id+'.val' : 'lgpio.2', publish_value:0, mehod:0 };
  const keys = () => portCatalog([], [{ ...rule, mode_param:[params] }]).map(p => p.key);
  if (type === 0 || type === 17) {
    params.addr_out = 'l'+id;
    assert.deepEqual(keys(),[]);
  } else if (type === 9) {
    assert.deepEqual(keys(),[]);
    const stale = { ...rule, rs_channels:{6:[0]},
      mode_param:[{ ...params, values:['la'], values_out:[params.addr_out] }] };
    assert.deepEqual(portCatalog([{code:id+'.val',type:'in.analog'}], [stale]).map(p => p.key),
      ['l'+id+'.ch_0']);
    params.mehod = 1;
    assert.deepEqual(keys(),['l'+id+'.val']);
  } else if (type === 10) {
    assert.deepEqual(keys(),['l'+id+'.val','l'+id+'.left','l'+id+'.right']);
  } else assert.deepEqual(keys(),['l'+id]);
}
const incomplete = { ...group, mode_href:[] };
assert.throws(() => portCatalog([], [incomplete]), /rule ID/);
assert.throws(() => localOutputs(incomplete,0), /rule ID/);
const noCounter = { ...group };
delete noCounter.rs_next;
assert.throws(() => portCatalog([], [noCounter]), /rule ID/);
const event = { ...group, mode_type:[9], mode_href:['#rewriter-0-9:id=6'], rs_channels:{6:[63,0]},
  mode_param:[{ values:['lx','ly'], values_out:['la','lb'] }] };
const outputs = { values:['lx','ly'] };
assignOutputs(event,0,outputs);
assert.deepEqual(outputs.values_out,['lrewriter-0-9:id=6.ch_63','lrewriter-0-9:id=6.ch_0']);
const eventId = event.mode_href[0].slice(1);
const channels = [{code:eventId+'.ch_63',type:'in.analog',mqtt:'la',val:0},
  {code:eventId+'.ch_0',type:'in.analog',mqtt:'lb',val:8}];
const aliases = portCatalog(channels,[event]);
for (const [row,channel] of channels.entries()) {
  const port = aliases.find(p => p.key === 'l'+channel.code);
  assert.equal(port.savedKey,channel.mqtt);
  assert.ok(!aliases.some(p => p.key === channel.mqtt));
  assert.equal(port.channelRow,row);
  assert.equal(port.val,channel.val);
}
assert.equal(portCatalog(channels,[{...event,rs_channels:{6:[0,63]}}]).some(p => p.savedKey),false);
assert.equal(portCatalog(channels,[{...event,mode_param:[{...event.mode_param[0],values_out:['la','la']}]}])
  .some(p => p.savedKey),false);
const arithmetic = {...group,mode_type:[10],mode_href:['#rewriter-0-10:id=6'],
  mode_param:[{addr_out:'lsum',out_left:'lleft',out_right:'lright'}]};
const parts = ['left','right','val'].map(part => ({code:'rewriter-0-10:id=6.'+part,
  type:'in.analog',mqtt:part === 'val' ? 'lsum' : 'l'+part}));
const arithmeticPorts = portCatalog(parts,[arithmetic]);
for (const part of parts) {
  assert.equal(arithmeticPorts.find(p => p.key === 'l'+part.code).savedKey,part.mqtt);
  assert.ok(!arithmeticPorts.some(p => p.key === part.mqtt));
}
assert.equal(portCatalog(parts,[{...arithmetic,mode_param:[{out_left:'lleft',out_right:'lleft'}]}])
  .some(p => p.key === 'lleft'),false);
for (const slots of [[0],[1,1],[0,64]]) {
  const broken = { ...event, rs_channels:{6:slots} };
  assert.throws(() => portCatalog([], [broken]), /channel/);
  assert.throws(() => assignOutputs(broken,0,{ values:['lx','ly'] }), /channel/);
}
const rules = Array.from({ length:8 }, (_,i) => ({ id:'rewriter-'+i,
  mode:Array(8).fill('lmeter.0.0'), mode_type:Array(8).fill(1),
  mode_param:Array.from({ length:8 }, (_,j) => ({ addr_out:'lout.'+i+'.'+j })) }));
for (const count of [255,256,257,444,840]) {
  const values = Array.from({ length:20 }, (_,i) => ({
    data:Array.from({ length:Math.floor(count/20)+(i<count%20) }, (_,j) =>
      ({ code:'meter.'+i+'.'+j, val:j ? 0 : null }))
  }));
  const { nodes, routes } = buildCatalog({ values, rules });
  assert.equal(routes.length,64);
  assert.equal(nodes.filter(n => n.value === 0).length,count-20);
  assert.equal(nodes.filter(n => !n.unknown).length,count+64);
  assert.equal(nodes.find(n => n.address === 'lmeter.0.0').outputs.length,128);
}
console.log('Проверены дубли, карта каналов, 20 счётчиков, 64 правила и до 840 кодов.');
