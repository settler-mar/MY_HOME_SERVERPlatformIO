#!/usr/bin/env python3
"""Run production WS uptime and frame construction against host models."""
from pathlib import Path
import subprocess
import tempfile
ROOT = Path(__file__).resolve().parents[1]
src = (ROOT / 'src/base/local_tasks.h').read_text()
function = src.split('void loopSocketUptime() {', 1)[1].split('\n}', 1)[0]
code = r'''
#include <cassert>
#include <cstdint>
#include <cstring>
#include <string>
static unsigned stringStep, failStep, shortStep;
struct String : std::string {
  using std::string::string;
  String(const std::string &v) : std::string(v) {}
  String() = default;
  bool reserve(unsigned n) {
    if (++stringStep == failStep) return false;
    std::string::reserve(n);
    return true;
  }
  bool concat(const char *s) {
    if (++stringStep == failStep) return false;
    if (stringStep != shortStep) append(s);
    return true;
  }
  bool concat(char c) {
    if (++stringStep == failStep) return false;
    if (stringStep != shortStep) push_back(c);
    return true;
  }
  bool concat(const String &s) { return concat(s.c_str()); }
};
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
helper = src[src.index('static bool sendInitialSocketValue('):src.index('bool sendInitialSocketTree(')]
code += r'''
static String initial;
static bool sendSuccess = true;
static unsigned initialPackets;
bool sendInitialSocketText(uint8_t num, const String &message) {
  assert(num == 2);
  ++initialPackets;
  initial = message;
  return sendSuccess;
}
''' + helper
cache_start = src.index('#define SOCKET_VALUE_CACHE_MAX')
cache_end = src.index('\n#if defined(TAC11xx_SERIAL)', cache_start)
code += r'''
struct PublicationLock {};
static String published;
static unsigned publishedPackets;
void queueSocketBroadcast(const String &message) {
  ++publishedPackets;
  published = message;
}
''' + src[cache_start:cache_end]
code += r'''
int main() {
 assert(sendInitialSocketValue(2, "millis", "123") && initial == "millis#123");
 assert(sendInitialSocketValue(2, "code", "") && initial == "code#");
 assert(sendInitialSocketValue(2, "", "value") && initial == "#value");
 assert(sendInitialSocketValue(2, "code", "a#b") && initial == "code#a#b");
  assert(!sendInitialSocketValue(2, nullptr, "value"));
  unsigned sent = initialPackets;
  for (unsigned step = 1; step <= 4; ++step) {
    stringStep = 0; failStep = step;
    assert(!sendInitialSocketValue(2, "code", "value"));
    assert(initialPackets == sent && stringStep == step);
  }
  failStep = 0; stringStep = 0; shortStep = 3;
  assert(!sendInitialSocketValue(2, "code", "value") && initialPackets == sent);
  shortStep = 0;
  assert(sendInitialSocketValue(2, "code", "a#b") && initial == "code#a#b");
 sendSuccess = false;
 assert(!sendInitialSocketValue(2, "code", "value"));

  // A frame construction failure must not commit the cache on one core.
  assert(trySendSocket("state", "old", false));
  assert(publishedPackets == 1 && published == "state#old");
  for (unsigned step = 1; step <= 2; ++step) {
    stringStep = 0; failStep = step;
    assert(!trySendSocket("state", "new", false));
    assert(publishedPackets == 1 && stringStep == step);
    assert(socket_value_cache_count == 1 && socket_value_cache_next == 0);
  }
  failStep = 0; stringStep = 0; shortStep = 2;
  assert(!trySendSocket("state", "new", false) && publishedPackets == 1);
  shortStep = 0;
  assert(trySendSocket("state", "new", false));
  assert(publishedPackets == 2 && published == "state#new");
  assert(trySendSocket("state", "new", false) && publishedPackets == 2);
  assert(trySendSocket("state", "new", true) && publishedPackets == 3);
  stringStep = 0; failStep = 1;
  assert(!trySendSocket("second", "value", false));
  assert(publishedPackets == 3 && socket_value_cache_count == 1);
  failStep = 0;
  assert(trySendSocket("second", "value", false));
  assert(publishedPackets == 4 && socket_value_cache_count == 2);
  assert(trySendSocket("state", "", false) && published == "state#");
  assert(trySendSocket("state", "a#b", false) && published == "state#a#b");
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
assert 'if (!sendInitialSocketValue(num, "millis", String(millis()))) return false;' in src
main = (ROOT / 'src/main.cpp').read_text()
assert main.index("  webSocket.loop();") < main.index("  loopSocketUptime();")
print('PASS: uptime, initial frame, reserve/concat faults, single-core cache retry and unchanged frame format')
