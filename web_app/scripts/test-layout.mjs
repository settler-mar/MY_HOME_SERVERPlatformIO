// Node.js 18+. Check the SVG geometry without a browser.
import assert from 'node:assert/strict';
import { readFileSync } from 'node:fs';
import { buildCatalog } from '../src/signals.mjs';
import { buildDiagrams } from '../src/diagrams.mjs';
import { layout } from '../src/layout.mjs';

function check(rules, positions) {
  const before = structuredClone(rules);
  const graph = layout(rules, positions);
  assert.deepEqual(rules, before);
  const { nodes, edges, width, height } = graph;
  const byId = new Map(nodes.map(node => [node.id, node]));
  assert.equal(byId.size, nodes.length);
  const expected = [];
  for (const rule of rules) {
    for (const input of rule.inputs) expected.push(['s:' + input, 'r:' + rule.id]);
    for (const output of rule.outputs) expected.push(['r:' + rule.id, 's:' + output]);
  }
  assert.deepEqual(edges.map(edge => [edge.from, edge.to]), expected);
  for (const node of nodes) {
    assert.ok(node.x >= 0 && node.x + node.w <= width);
    assert.ok(node.y >= 0 && node.y + node.h <= height);
    for (const other of nodes) {
      if (other === node) continue;
      assert.ok(node.x + node.w <= other.x || other.x + other.w <= node.x ||
        node.y + node.h <= other.y || other.y + other.h <= node.y);
    }
  }
  for (const edge of edges) {
    const from = byId.get(edge.from);
    const to = byId.get(edge.to);
    const coords = edge.d.match(/\d+/g).map(Number);
    let [x, y] = coords;
    assert.equal(x, from.x + from.w);
    assert.ok(y > from.y && y < from.y + from.h);
    assert.match(edge.d, /^M\d+ \d+(H\d+V\d+){1,2}H\d+$/);
    for (let i = 2; i < coords.length; i++) {
      const nextX = i % 2 ? x : coords[i];
      const nextY = i % 2 ? coords[i] : y;
      assert.ok(nextX <= width && nextY <= height);
      for (const node of nodes) {
        if (Math.max(x, nextX) <= node.x || Math.min(x, nextX) >= node.x + node.w) continue;
        assert.ok(Math.max(y, nextY) <= node.y || Math.min(y, nextY) >= node.y + node.h);
      }
      x = nextX;
      y = nextY;
    }
    assert.equal(x, to.x);
    assert.ok(y > to.y && y < to.y + to.h);
  }
  return graph;
}

assert.deepEqual(check([]).nodes, []);
const fixture = JSON.parse(readFileSync(new URL('../public/rewriter-0', import.meta.url)));
check(buildDiagrams(buildCatalog({ id: 'test', rules: [fixture], values: [], mqtt: 'disabled' })));
const sample = check([
  { id: 'first', inputs: ['la', 'lc'], outputs: ['lb', 'ld'], feedback: ['lb'] },
  { id: 'branch', inputs: ['lb'], outputs: ['lc', 'ld'], feedback: ['lc'] },
  { id: 'loop', inputs: ['ld'], outputs: ['ld'], feedback: ['ld'] },
  { id: 'missing', inputs: [], outputs: [] }
]);
assert.equal(sample.nodes.length, 8);
assert.deepEqual(sample.edges.filter(edge => edge.back).map(edge => edge.to), ['s:lb', 's:lc', 's:ld']);
const chain = check(Array.from({ length: 1000 }, (_, id) => ({
  id, inputs: ['l' + id], outputs: ['l' + (id + 1)], feedback: []
})));
assert.equal(chain.nodes.length, 2001);
assert.equal(chain.edges.length, 2000);
assert.ok(chain.width < 1000);
console.log('ReSender layout OK: geometry, shared output, feedback, self-loop, 1000 rules');

check([
  { id: 'two', inputs: ['lb'], outputs: ['la'], feedback: ['la'] },
  { id: 'one', inputs: ['la','lc'], outputs: ['lb','ld'], feedback: ['lb'] },
  { id: 'three', inputs: ['lc'], outputs: ['ld'] }
], { one: { x: 1200 }, two: { x: 40 } });
