function parameters(raw) {
  if (typeof raw === 'string') {
    try { raw = JSON.parse(raw); } catch { return {}; }
  }
  return raw && typeof raw === 'object' ? raw : {};
}

// A node is cyclic only if a path leads back to it.
function markCycles(nodes) {
  for (const node of nodes.values()) {
    if (!node.inputs.length || !node.outputs.length) continue;
    const seen = new Set();
    const pending = [...node.outputs];
    while (pending.length) {
      const { address } = pending.pop();
      if (address === node.address) {
        node.cycle = true;
        break;
      }
      if (seen.has(address)) continue;
      seen.add(address);
      pending.push(...nodes.get(address).outputs);
    }
  }
}

export function buildCatalog(profile) {
  const routes = [];
  const nodes = new Map();
  function signal(address) {
    if (typeof address !== 'string' || !address.trim() || /^[lmne]$/.test(address.trim())) return;
    if (!nodes.has(address)) {
      nodes.set(address, {
        device: profile.id, address, mqtt: profile.mqtt, title: '', type: '', unit: '',
        channel: null, instance: null, value: null, readback: null, receivedAt: null, measuredAt: null,
        unknown: true, cycle: false, source: false, receiver: false, outputs: [], inputs: []
      });
    }
    return nodes.get(address);
  }

  function link(from, to, rule) {
    const source = signal(from);
    const target = signal(to);
    if (source) source.source = true;
    if (target) target.receiver = true;
    if (!source || !target) return;
    source.outputs.push({ address: to, rule });
    target.inputs.push({ address: from, rule });
  }

  for (const group of profile.values || []) {
    for (const field of Array.isArray(group?.data) ? group.data : [group]) {
      const code = String(field?.code ?? '');
      if (!code.trim()) continue;
      const node = signal('l' + code);
      node.unknown = false;
      node.title = String(field.title ?? group.title ?? code);
      node.deviceTitle = group.title;
      node.type = String(field.type || '');
      node.unit = field.unit ?? field.units ?? '';
      node.value = field.val;
      node.receivedAt = profile.receivedAt;
      node.measuredAt = Number.isFinite(field.measured_at) ? field.measured_at : null;
      node.channel = field.channel ?? code.match(/\.(?:ch_|temperature|input|output)?(\d+)$/)?.[1] ?? field.column ?? null;
      node.instance = field.instance ?? code.match(/^[^.]+(?:\.dev\d+|\.\d+(?=\.))?/)?.[0];
      node.source = true;
      const writable = node.type.startsWith('out.');
      if (writable) node.receiver = true;
      if (String(field.readback_code ?? '').trim()) node.readback = 'l' + field.readback_code;
      // Rules provide their own routes, including separate outputs per channel.
      if (field.mqtt && field.mqtt !== node.address && !/^rewriter-\d+-/.test(code)) {
        if (writable) link(field.mqtt, node.address, '/values · mqtt');
        else link(node.address, field.mqtt, '/values · mqtt');
      }
    }
  }

  for (const block of profile.rules || []) {
    if (!Array.isArray(block?.mode)) continue;
    block.mode.forEach((address, i) => {
      if (address == null) return;
      const type = Number(block.mode_type?.[i]);
      const id = String(block.mode_href?.[i] || '').replace(/^\/?#/, '') || block.id + '-' + type + ':id=' + i;
      const local = 'l' + id;
      const params = parameters(block.mode_param?.[i]);
      const inputs = [[address, 'mode']];
      const list = key => Array.isArray(params[key]) ? params[key] : [];
      const count = Math.min(list('if_v1').length, list('if_v2').length, list('if_mode').length);
      for (let j = 0; j < count; j++) {
        for (const name of ['if_v1', 'if_v2']) {
          const value = params[name][j];
          if (typeof value === 'string' && !/^[+-]?\d*\.?\d*$/.test(value))
            inputs.push([value, name + '[' + j + '] (условие)']);
        }
      }
      if (type === 12) inputs.push([params.temp_addr, 'temp_addr (данные)']);
      if (type === 10 || type === 16) inputs.push([params.input2, 'input2 (данные)']);

      const route = { id, type, params, address, inputs: new Set(), outputs: new Set(), edges: [] };
      routes.push(route);
      function connect(sources, destination, field = '') {
        if (signal(destination)) route.outputs.add(destination);
        for (const [from, name, internal] of sources) {
          link(from, destination, id + ' · ' + name + field);
          if (!internal && nodes.has(from)) route.inputs.add(from);
          if (nodes.has(from) && nodes.has(destination)) route.edges.push([from, destination]);
        }
      }

      function localOutput(suffix, sources = inputs) {
        const node = signal(local + suffix);
        node.unknown = false;
        node.source = true;
        node.instance = id;
        if (suffix.startsWith('.ch_')) node.channel = suffix.slice(4);
        if (!suffix && params.unit) node.unit = params.unit;
        connect(sources, node.address);
      }

      function output(destination, field, sources = inputs) {
        connect(sources, destination, ' → ' + field);
      }

      // ReSenderMod::send can also publish each result under the rule's own address.
      const publish = Number(params.publish_value) > 0;
      if (type === 9) {
        localOutput('.st');
        const published = [];
        if (Number(params.mehod)) {
          localOutput('.val');
          output(params.addr_out, 'addr_out');
          published.push([local + '.val', 'publish_value', true]);
        }
        let channel = 0;
        list('values').forEach((value, j) => {
          const out = list('values_out')[j];
          if (!out) return;
          const sources = [[local + '.st', 'статус', true]];
          const method = Number(list('values_method')[j]);
          if (method === 1 || method === 2) sources.push([value, 'values[' + j + '] (данные)']);
          const suffix = '.ch_' + channel++;
          localOutput(suffix, sources);
          output(out, 'values_out[' + j + ']', sources);
          published.push([local + suffix, 'publish_value', true]);
        });
        if (publish) localOutput('', published);
      } else if (type === 10) {
        output(params.addr_out, 'addr_out');
        localOutput('.val');
        output(params.out_left, 'out_left');
        localOutput('.left');
        output(params.out_right, 'out_right');
        localOutput('.right');
        if (publish) localOutput('');
      } else {
        output(params.addr_out, 'addr_out');
        if (type === 1 && params.next_addr) {
          const sources = params.feedback ? [...inputs, [params.feedback, 'подтверждение']] : inputs;
          output(params.next_addr, 'следующий шаг', sources);
          if (params.error_addr) output(params.error_addr, 'тайм-аут');
        }
        // Morze calls pub_value directly. It bypasses ReSenderMod::send.
        if ([3, 5, 11, 14].includes(type) || (type !== 8 && publish)) localOutput('');
        if ((type === 11 || type === 12) && nodes.get(local + '.u')?.unknown === false)
          output(local + '.u', '/values · показание');
        if (type === 11) {
          localOutput('.valid');
          localOutput('.r');
        }
      }
    });
  }
  markCycles(nodes);
  return { nodes: [...nodes.values()], routes };
}

export function buildSignals(profiles) {
  return profiles.flatMap(profile => buildCatalog(profile).nodes);
}
