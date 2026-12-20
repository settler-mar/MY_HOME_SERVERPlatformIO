#!/usr/bin/env python3
"""Run the production websocket uptime timer against a host clock/socket."""
from pathlib import Path
import subprocess
import tempfile
ROOT = Path(__file__).resolve().parents[1]
src = (ROOT / 'src/base/local_tasks.h').read_text()
function = src.split('void loopSocketUptime() {', 1)[1].split('\n}', 1)[0]
code = r'''
#include <cassert>
#include <cstdint>
#include <string>
using String = std::string;
uint32_t clock_ms;
uint32_t millis() { return clock_ms; }
struct Socket {
 int clients = 0, packets = 0;
 String payload;
 int connectedClients() { return clients; }
 void broadcastTXT(String value) { ++packets; payload = value; }
} webSocket;
'''
# Arduino String's integer constructor is represented by to_string on the host.
code += 'void loopSocketUptime() {' + function.replace('String(now_ms)', 'std::to_string(now_ms)') + '\n}\n'
main = (ROOT / 'src/main.cpp').read_text()
ready = main.split('  bool broadcastReady() {', 1)[1].split('\n  }', 1)[0]
code += r'''
constexpr uint32_t MALLOC_CAP_INTERNAL = 1, MALLOC_CAP_DMA = 2;
size_t heap_free = 30000, heap_largest = 15000;
size_t heap_caps_get_free_size(uint32_t) { return heap_free; }
size_t heap_caps_get_largest_free_block(uint32_t) { return heap_largest; }
struct Broadcast {
 bool broadcastBackoff = false, broadcastLowHeap = false;
 uint32_t broadcastRetryMs = 0;
'''
code += 'bool broadcastReady() {' + ready + '\n} };\n'
code += r'''
int main() {
 clock_ms = 100000; loopSocketUptime(); assert(webSocket.packets == 0);
 webSocket.clients = 2;
 clock_ms = 129999; loopSocketUptime(); assert(webSocket.packets == 0);
 clock_ms = 130000; loopSocketUptime();
 assert(webSocket.packets == 1 && webSocket.payload == "millis#130000");
 loopSocketUptime(); assert(webSocket.packets == 1);
 clock_ms = 160000; loopSocketUptime(); assert(webSocket.packets == 2);
 webSocket.clients = 0;
 clock_ms = 200000; loopSocketUptime(); assert(webSocket.packets == 2);
 webSocket.clients = 1;
 clock_ms = 230000; loopSocketUptime(); assert(webSocket.packets == 3);
 webSocket.clients = 0;
 clock_ms = UINT32_MAX - 10000; loopSocketUptime();
 webSocket.clients = 1;
 clock_ms = 19998; loopSocketUptime(); assert(webSocket.packets == 3);
 clock_ms = 19999; loopSocketUptime(); assert(webSocket.packets == 4);

 Broadcast gate;
 assert(gate.broadcastReady());
 heap_free = 15999;
 assert(!gate.broadcastReady());
 heap_free = 30000;
 heap_largest = 11999;
 clock_ms += 100;
 assert(!gate.broadcastReady());
 heap_largest = 12000;
 clock_ms += 99;
 assert(!gate.broadcastReady());
 clock_ms += 1;
 assert(gate.broadcastReady());
 gate.broadcastBackoff = true;
 gate.broadcastRetryMs = UINT32_MAX - 49;
 clock_ms = 49;
 assert(!gate.broadcastReady());
 clock_ms = 50;
 assert(gate.broadcastReady());
}
'''
with tempfile.TemporaryDirectory() as d:
    path = Path(d) / 'test.cpp'
    path.write_text(code)
    exe = Path(d) / 'test'
    subprocess.run(['g++', '-std=c++11', str(path), '-o', str(exe)], check=True)
    subprocess.run([str(exe)], check=True)
assert 'if (!sendInitialSocketText(num, "millis#" + String(millis()))) return false;' in src
main = (ROOT / 'src/main.cpp').read_text()
assert main.index("  webSocket.loop();") < main.index("  loopSocketUptime();")
print('PASS: 30-second broadcasts, no clients, multiple clients, reconnect, rollover, initial uptime preserved')
