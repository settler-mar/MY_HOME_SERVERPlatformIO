export function layoutKey(group) {
  return 'my-home.layout.' + location.host + '.' + group;
}

export function readLayout(group) {
  const positions = JSON.parse(localStorage.getItem(layoutKey(group)));
  if (positions && Object.values(positions).every(p => Number.isInteger(p.row) &&
      Number.isInteger(p.x) && p.x >= 0 && p.x <= 1200)) return positions;
  return {};
}

// Reuse a vertical lane when the previous line ends above the next line.
function lanes() {
  const spans = [];
  return {
    add(a, b) {
      const span = { top: Math.min(a, b), bottom: Math.max(a, b) };
      spans.push(span);
      return span;
    },
    place(x) {
      const ends = [];
      spans.sort((a, b) => a.top - b.top);
      for (const span of spans) {
        let i = 0;
        while (i < ends.length && ends[i] + 6 > span.top) i++;
        ends[i] = span.bottom;
        span.x = x + 24 + i * 10;
      }
      return x + 48 + Math.max(0, ends.length - 1) * 10;
    }
  };
}

export function layout(rules, positions = {}) {
  const ruleWidth = 292;
  const signalWidth = 206;
  const nodes = [];
  const signals = new Map();
  const written = new Set();
  for (const rule of rules)
    for (const address of rule.outputs) written.add(address);

  // Each row owns its new signals. Keep a clear strip above it for return lines.
  const rows = [];
  let height = 0;
  for (const rule of rules) {
    const returns = new Map();
    height += 16;
    for (const address of rule.inputs) {
      if (!written.has(address)) continue;
      returns.set(address, height);
      height += 12;
    }
    const y = height + 8;
    const h = 72 + 28 * Math.max(1, rule.inputs.length + (rule.emptyInputs?.length || 0), rule.outputs.length);
    const node = { id: 'r:' + rule.id, rule, w: ruleWidth, h, y };
    nodes.push(node);
    rows.push({ node, returns });
    height = y + h;

    for (const addresses of [rule.inputs.filter(address => !written.has(address)), rule.outputs]) {
      let top = y;
      for (const address of addresses) {
        if (signals.has(address)) continue;
        const signal = { id: 's:' + address, address, w: signalWidth, h: 70, y: top };
        signals.set(address, signal);
        nodes.push(signal);
        height = Math.max(height, top + signal.h);
        top += signal.h + 12;
      }
    }
  }

  const left = lanes();
  const right = lanes();
  const outer = lanes();
  const lines = [];
  for (const { node, returns } of rows) {
    const { rule } = node;
    rule.inputs.forEach((address, i) => {
      const from = signals.get(address);
      const start = from.y + from.h / 2;
      const end = node.y + 80 + 28 * i;
      const via = returns.get(address);
      const lane = left.add(via ?? start, end);
      const turn = via ? outer.add(start, via) : null;
      lines.push({ from, to: node, start, end, lane, via, turn });
    });
    rule.outputs.forEach((address, i) => {
      const to = signals.get(address);
      const start = node.y + 80 + 28 * i;
      const end = to.y + to.h / 2;
      lines.push({ from: node, to, start, end, lane: right.add(start, end), back: rule.feedback?.includes(address) });
    });
  }
  const sourceX = 16;
  const ruleX = left.place(sourceX + signalWidth);
  let extra = 0;
  for (const rule of rules) extra = Math.max(extra, positions[rule.id]?.x || 0);
  const outputX = right.place(ruleX + ruleWidth + extra);
  const width = outer.place(outputX + signalWidth);
  for (const node of nodes)
    node.x = node.rule ? ruleX + (positions[node.rule.id]?.x || 0) : written.has(node.address) ? outputX : sourceX;

  const edges = lines.map(({ from, to, start, end, lane, via, turn, back }) => {
    let d = 'M' + (from.x + from.w) + ' ' + start;
    if (turn) d += 'H' + turn.x + 'V' + via;
    d += 'H' + lane.x + 'V' + end + 'H' + to.x;
    return { from: from.id, to: to.id, d, back: !!back };
  });
  return { width, height: height + 16, nodes, edges };
}
