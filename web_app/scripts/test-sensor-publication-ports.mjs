// Metadata and routes are checked against the actual firmware in test_sensor_publication_settings.py.
import assert from 'node:assert/strict';
import {buildCatalog} from '../src/signals.mjs';
import {portCatalog} from '../src/port-catalog.mjs';

const values = [
  {title:'Encoder',code:'encoder-7.left',type:'in.didgi',val:255,mqtt:'llegacy.left'},
  {title:'Encoder',code:'encoder-7.right',type:'in.didgi',val:254,mqtt:'m/encoder/old'},
  {title:'Distance',code:'vl53l0x',type:'in.analog',val:120,mqtt:'n/room/old'}
];
const {nodes} = buildCatalog({values});
const ports = portCatalog(values,[]);
for (const value of values) {
  const node=nodes.find(n=>n.address==='l'+value.code);
  const port=ports.find(p=>p.key==='l'+value.code);
  assert.ok(node && node.source && !node.receiver && !node.unknown,value.code);
  assert.equal(port.direction,'in');
  assert.equal(port.kind,value.type==='in.didgi'?'event':'numeric');
  assert.equal(port.val,value.val);
  assert.ok(node.outputs.some(edge=>edge.address===value.mqtt));
}
assert.equal(ports.find(p=>p.key==='lencoder-7.left').savedKey,'llegacy.left');
assert.equal(ports.some(p=>p.key==='llegacy.left'),false);
console.log('Sensor publication ports: PASS');
