#!/usr/bin/env python3
"""Run ESP32 broadcast and initial connection checks with WebSockets 2.7.3 on the host."""
from pathlib import Path
import subprocess
import tempfile

root = Path(__file__).resolve().parents[1]
ws = root / '.pio/libdeps/kc868_a2_curtain_master/WebSockets/src'
server = (ws / 'WebSocketsServer.cpp').read_text()
frames = (ws / 'WebSockets.cpp').read_text()
main = (root / 'src/main.cpp').read_text()
tasks = (root / 'src/base/local_tasks.h').read_text()


def section(text, start, end):
    first = text.index(start)
    return text[first:text.index(end, first)]


# Use the installed library's TCP and frame state tests. Mock only TCP and frame delivery.
code = r'''
#include <cassert>
#include <cstdint>
#include <cstdio>
#include <cstring>
#define WEBSOCKETS_SERVER_CLIENT_MAX 5
#define WEBSOCKETS_YIELD()
#define DEBUG_WEBSOCKETS(...)
constexpr int MALLOC_CAP_INTERNAL = 1, MALLOC_CAP_DMA = 2, WSop_text = 1;
uint32_t clock_ms = 1000;
uint32_t millis() { return clock_ms; }
size_t heap_caps_get_free_size(int) { return 50000; }
size_t heap_caps_get_largest_free_block(int) { return 30000; }
struct Tcp { bool live = true; bool connected() { return live; } } tcp, lost;
enum Status { WSC_NOT_CONNECTED, WSC_HEADER, WSC_CONNECTED };
struct WSclient_t {
  uint8_t num = 0;
  Tcp *tcp = nullptr;
  Status status = WSC_NOT_CONNECTED;
  int delivered = 0;
  bool fail = false;
};
struct Server {
  WSclient_t _clients[WEBSOCKETS_SERVER_CLIENT_MAX];
  int disconnected = 0;
  Server() { for (uint8_t i = 0; i < WEBSOCKETS_SERVER_CLIENT_MAX; ++i) _clients[i].num = i; }
  void disconnect(uint8_t) { ++disconnected; }
  void clientDisconnect(WSclient_t *client) { client->tcp = nullptr; }
  bool sendFrame(WSclient_t *client, int, uint8_t *, size_t, bool, bool headerToPayload) {
'''
code += section(frames[frames.index('bool WebSockets::sendFrame('):],
                '    if(client->tcp &&', '    DEBUG_WEBSOCKETS("[WS][%d][sendFrame] -------')
code += r'''
    assert(headerToPayload);
    if (client->fail) return false;
    ++client->delivered;
    return true;
  }
'''
for signature in ('clientIsConnected(WSclient_t *', 'broadcastTXT(uint8_t *', 'broadcastTXT(char *'):
    method = section(server, 'bool WebSocketsServerCore::' + signature, '\n}')
    code += method.replace('WebSocketsServerCore::', '') + '\n}\n'
code += '};\nstruct Device : Server {\n'
code += section(main, '  bool broadcastReady()', '  void beginInitialSnapshot(')
code += section(main, '  void beginInitialSnapshot(', '  bool endInitialSnapshot(')
code += section(main, '  static_assert(WEBSOCKETS_SERVER_CLIENT_MAX <= 8', '  WSclient_t *snapshotClient')
code += '  bool endInitialSnapshot(bool ok) { batchingSnapshot = false; return ok; }\n} webSocket;\n'
code += 'uint16_t queuedSocketMessages() { return 0; }\nbool sendInitialSocketValues(uint8_t) { return true; }\nvoid connected(uint8_t num) {\n'
code += section(tasks, '    if (!webSocket.broadcastReady())', '#else')
code += section(tasks, '    if (!sent)\n      webSocket.disconnect(num);', '  }break;')
code += r'''
}
int main() {
  char frame[32] = {};
  auto &active = webSocket._clients[0];
  auto &joining = webSocket._clients[1];
  auto &other = webSocket._clients[2];
  active.tcp = joining.tcp = other.tcp = &tcp;
  active.status = other.status = WSC_CONNECTED;
  joining.status = WSC_HEADER;
  bool sent = webSocket.sendQueuedBroadcast(frame, 3, 0, 4);
  assert(active.delivered == 1 && other.delivered == 1 && joining.delivered == 0);
  joining.status = WSC_CONNECTED;
  clock_ms += 99;
  connected(1);
  printf("Broadcast success=%d, disconnects at 99 ms=%d\n", sent, webSocket.disconnected);
  if (!sent || webSocket.disconnected) return 1;
  assert(webSocket.sendQueuedBroadcast(frame, 3, 0, 4));
  assert(active.delivered == 2 && other.delivered == 2 && joining.delivered == 1);
  auto &stale = webSocket._clients[3];
  stale.tcp = &lost;
  lost.live = false;
  stale.status = WSC_CONNECTED;
  assert(webSocket.sendQueuedBroadcast(frame, 3, 0, 4));
  assert(stale.tcp == nullptr && stale.delivered == 0 && webSocket.broadcastReady());
  assert(active.delivered == 3 && other.delivered == 3 && joining.delivered == 2);
  clock_ms = UINT32_MAX - 10;
  active.fail = true;
  assert(!webSocket.sendQueuedBroadcast(frame, 3, 0, 4));
  assert(joining.delivered == 3 && other.delivered == 4);
  clock_ms += 99;
  assert(!webSocket.broadcastReady());
  ++clock_ms;
  assert(webSocket.broadcastReady());
  active.status = joining.status = other.status = WSC_HEADER;
  assert(webSocket.sendQueuedBroadcast(frame, 3, 1, 4) && webSocket.broadcastReady());
  assert(active.delivered == 3 && other.delivered == 4 && joining.delivered == 3);
  puts("PASS: stale TCP cleanup, mixed clients, handshake only, real write failure, rollover");
}
'''
with tempfile.TemporaryDirectory() as tmp:
    binary = Path(tmp) / 'handshake'
    subprocess.run(['g++', '-std=c++11', '-x', 'c++', '-', '-o', binary], input=code, text=True, check=True)
    subprocess.run([binary], check=True)
