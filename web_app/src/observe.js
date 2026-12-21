import ws from './ws.js'

// Diagnostics must never enter the command queue or survive reconnection.
export function observe(id, callback) {
  const socket = ws.ws;
  const connected = () => socket && socket === ws.ws && socket.readyState === WebSocket.OPEN;
  if (!connected() || !/^rewriter-\d+-\d+:id=\d+$/.test(id) || id.length >= 40 || ws.onTrace) {
    callback({ state: !connected() ? 'offline' : ws.onTrace ? 'busy' : 'unsupported' });
    return () => {};
  }
  let timer, limit, active = false;
  function stop(state = 'stopped') {
    if (ws.onTrace !== receive) return;
    ws.onTrace = null;
    clearTimeout(timer);
    clearTimeout(limit);
    if (connected() && state !== 'busy') socket.send('?rs stop');
    callback({ state });
  }
  function request(message) {
    if (!connected()) return stop('offline');
    timer = setTimeout(() => stop(active ? 'stopped' : 'unsupported'), 2000);
    socket.send(message);
  }
  function receive(data) {
    if (!connected() || !data) return stop('offline');
    let reply;
    try { reply = JSON.parse(data); } catch { return; }
    if (!reply || (reply.id && reply.id !== id)) return;
    clearTimeout(timer);
    if (reply.state !== 'active') return stop(['busy', 'unsupported'].includes(reply.state) ? reply.state : 'stopped');
    active = true;
    const event = reply.id && Array.isArray(reply.checks) && Number.isFinite(reply.age)
      ? { ...reply, time: Date.now() - reply.age } : null;
    timer = setTimeout(() => request('?rs read'), 1000);
    callback({ state: 'active', event });
  }
  ws.onTrace = receive;
  limit = setTimeout(stop, 30000);
  request('?rs start ' + id);
  return stop;
}
