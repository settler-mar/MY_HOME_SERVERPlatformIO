#!/usr/bin/env python3
"""Reproduce WS delivery defects using real queue, frame and socket code.

No network. TCP writes, clocks, RTOS queue and snapshot data are controlled
host models. The test does not validate lwIP timing or HA live behavior.
"""
import argparse
from pathlib import Path
from subprocess import run
from tempfile import TemporaryDirectory
from test_ws_handshake_budget import extract_function

ROOT = Path(__file__).resolve().parents[1]
LIB = ROOT / ".pio/libdeps/industrial_panel_eth01/WebSockets/src"

HOST = r'''
#include <cerrno>
#include <cstdint>
#include <cstring>
#include <cstdlib>
#include <deque>
#include <iostream>
#include <memory>
#include <new>
#include <string>
#include <vector>
#define ESP32
#define TWO_CORE
#define SYSTEM_STATUS
#define NODEBUG_WEBSOCKETS
#define WEBSOCKETS_USE_BIG_MEM
#define GET_FREE_HEAP 50000
#define DEBUG_WEBSOCKETS(...)
#define WEBSOCKETS_YIELD()
#define MALLOC_CAP_INTERNAL 1
#define MALLOC_CAP_DMA 2
#define MSG_DONTWAIT 1
#define SHUT_RDWR 2
#define WEBSOCKETS_MAX_HEADER_SIZE 14
#define WEBSOCKETS_SERVER_CLIENT_MAX 5
#define bit(n) (1U << (n))
static uint32_t now_ms = 1000;
uint32_t millis() { return now_ms; }
void delay(unsigned ms) { now_ms += ms; }
int random(int) { return 0; }
static size_t heap_free = 50000, heap_largest = 50000;
size_t heap_caps_get_free_size(uint32_t) { return heap_free; }
size_t heap_caps_get_largest_free_block(uint32_t) { return heap_largest; }
struct { template<class... Args> void printf(Args...) {} } Serial;
struct String : std::string {
  using std::string::string;
  String(const std::string &s) : std::string(s) {}
  using std::string::operator=;
  String &operator=(const char *s) { assign(s ? s : ""); return *this; }
  unsigned length() const { return size(); }
  bool concat(char c) { push_back(c); return true; }
  bool concat(const String &s) { append(s); return true; }
};
struct TcpState {
  bool live = true, blocked = false, invalidFd = false, hardError = false;
  unsigned attempts = 0, partialBytes = 0;
  std::string wire;
  int id = -1;
};
struct Tcp {
  std::shared_ptr<TcpState> state = std::make_shared<TcpState>();
  bool &live = state->live, &blocked = state->blocked, &invalidFd = state->invalidFd, &hardError = state->hardError;
  unsigned &attempts = state->attempts, &partialBytes = state->partialBytes;
  std::string &wire = state->wire;
  int &id = state->id;
  bool connected() const { return live; }
  int fd() const { return live && !invalidFd ? id : -1; }
  void setNoDelay(bool) {}
  int available() const { return 0; }
  int read() { return -1; }
};
static std::vector<Tcp *> peers;
struct Server {
  std::deque<Tcp *> waiting;
  bool hasClient() const { return !waiting.empty(); }
  Tcp accept() {
    Tcp *p = waiting.front(); waiting.pop_front();
    return *p;
  }
};
#define WEBSOCKETS_NETWORK_CLASS Tcp
ssize_t lwip_send(int fd, const void *buf, size_t n, int) {
  Tcp &p = *peers.at(fd);
  ++p.attempts;
  if (p.hardError) { errno = EPIPE; return -1; }
  if (p.partialBytes) {
    size_t part = p.partialBytes < n ? p.partialBytes : n;
    p.wire.append(static_cast<const char *>(buf), part);
    p.partialBytes = 0; p.blocked = true;
    return part;
  }
  if (p.blocked) { errno = EAGAIN; return -1; }
  p.wire.append(static_cast<const char *>(buf), n);
  return n;
}
int lwip_shutdown(int fd, int) { peers.at(fd)->live = false; return 0; }
enum { WSC_NOT_CONNECTED, WSC_CONNECTED, WSC_HEADER };
using WSopcode_t = unsigned;
constexpr WSopcode_t WSop_text = 1;
struct WSclient_t {
  unsigned num = 0;
  int status = WSC_NOT_CONNECTED;
  Tcp *tcp = nullptr;
  bool cIsClient = false;
  String base64Authorization;
};
class WebSockets {
protected:
  virtual size_t write(WSclient_t *, uint8_t *, size_t) = 0;
  virtual void clientDisconnect(WSclient_t *) = 0;
  void clientDisconnect(WSclient_t *c, unsigned) { clientDisconnect(c); }
  uint8_t createHeader(uint8_t *, WSopcode_t, size_t, bool, uint8_t[4], bool);
  bool sendFrame(WSclient_t *, WSopcode_t, uint8_t *, size_t, bool, bool);
};
class WebSocketsServerCore : public WebSockets {
protected:
  WSclient_t _clients[WEBSOCKETS_SERVER_CLIENT_MAX];
  bool clientIsConnected(WSclient_t *);
  Server mockServer;
  Server *_server = &mockServer;
  bool _runnning = true;
  void handleHeader(WSclient_t *, String *) {}
  void handleWebsocket(WSclient_t *) {}
  void handleHBPing(WSclient_t *) {}
  void handleHBTimeout(WSclient_t *) {}
  WSclient_t *handleNewClient(Tcp *tcp) {
    for (auto &c : _clients) {
      if (!clientIsConnected(&c)) {
        c.tcp = tcp; c.status = WSC_HEADER;
        return &c;
      }
    }
    delete tcp;
    return nullptr;
  }
  void clientDisconnect(WSclient_t *c) override {
    if (c->tcp) c->tcp->live = false;
    c->tcp = nullptr;
    c->status = WSC_NOT_CONNECTED;
  }
public:
  WebSocketsServerCore(int) {
    for (unsigned i = 0; i < WEBSOCKETS_SERVER_CLIENT_MAX; ++i) _clients[i].num = i;
  }
  int connectedClients(bool = false);
  bool sendPing(uint8_t) { return true; }
  void offer(Tcp &p) {
    p.id = peers.size(); peers.push_back(&p); mockServer.waiting.push_back(&p);
  }
  void completeHandshake(unsigned i) { _clients[i].status = WSC_CONNECTED; }
  bool isHeader(unsigned i) const { return _clients[i].status == WSC_HEADER; }
  void connect(unsigned i, Tcp &p) {
    p.id = peers.size();
    peers.push_back(&p);
    p.live = true;
    _clients[i] = {i, WSC_CONNECTED, &p, false};
  }
  void disconnect(uint8_t i) { clientDisconnect(&_clients[i]); }
  bool sendTXT(uint8_t, uint8_t *, size_t, bool = false);
  bool sendTXT(uint8_t, const char *, size_t);
};
using WebSocketsServer = WebSocketsServerCore;
using configMESSAGE_BUFFER_LENGTH_TYPE = uint32_t;
struct StaticMessageBuffer_t {
  size_t capacity = 0, used = 0;
  std::deque<std::string> items;
};
using MessageBufferHandle_t = StaticMessageBuffer_t *;
using portMUX_TYPE = int;
#define portMUX_INITIALIZER_UNLOCKED 0
#define portENTER_CRITICAL(p)
#define portEXIT_CRITICAL(p)
MessageBufferHandle_t xMessageBufferCreateStatic(size_t n, uint8_t *, StaticMessageBuffer_t *q) {
  q->capacity = n - 1;
  return q;
}
size_t xMessageBufferSpacesAvailable(MessageBufferHandle_t q) { return q->capacity - q->used; }
bool xMessageBufferIsEmpty(MessageBufferHandle_t q) { return q->items.empty(); }
size_t xMessageBufferSend(MessageBufferHandle_t q, const char *s, size_t n, int) {
  size_t cost = n + sizeof(configMESSAGE_BUFFER_LENGTH_TYPE);
  if (cost > xMessageBufferSpacesAvailable(q)) return 0;
  q->items.emplace_back(s, n); q->used += cost; return n;
}
size_t xMessageBufferReceive(MessageBufferHandle_t q, char *s, size_t n, int) {
  if (q->items.empty() || q->items.front().size() > n) return 0;
  const auto &item = q->items.front();
  size_t got = item.size(); memcpy(s, item.data(), got);
  q->used -= got + sizeof(configMESSAGE_BUFFER_LENGTH_TYPE);
  q->items.pop_front(); return got;
}
struct PublicationLock {};
'''
TESTS = r'''
static std::string current = "0";
static bool publishWhileSnapshot = false;
bool sendInitialSocketValues(uint8_t num) {
  // Mock only the state source. Real sendInitialSocketText and sendTXT
  // frame this value in the same format as the initial production snapshot.
  bool sent = sendInitialSocketText(num, String("stable#") + current);
  if (sent && publishWhileSnapshot) {
    publishWhileSnapshot = false;
    current = "during";
    if (!trySendSocket("stable", current, true)) std::abort();
  }
  return sent;
}
std::vector<std::string> frames(const Tcp &p) {
  std::vector<std::string> result;
  const std::string &wire = p.wire;
  for (size_t pos = 0; pos < wire.size();) {
    if (wire.size() - pos < 2 || uint8_t(wire[pos++]) != 0x81) std::abort();
    size_t n = uint8_t(wire[pos++]);
    if (n == 126) {
      if (wire.size() - pos < 2) std::abort();
      n = (uint8_t(wire[pos]) << 8) | uint8_t(wire[pos + 1]); pos += 2;
    } else if (n >= 127) std::abort();
    if (wire.size() - pos < n) std::abort();
    result.push_back(wire.substr(pos, n)); pos += n;
  }
  return result;
}
unsigned checks = 0, errors = 0, violations = 0;
void check(bool ok, const char *label) {
  ++checks; errors += !ok;
  std::cout << (ok ? "PASS " : "FAIL ") << label << '\n';
}
void requirement(bool ok, const char *label) {
  violations += !ok;
  std::cout << (ok ? "PASS " : "VIOLATION ") << label << '\n';
}
void tick(unsigned ms = 0) { now_ms += ms; loopSocketBroadcast(); }
void clearClients() {
  for (unsigned i = 0; i < WEBSOCKETS_SERVER_CLIENT_MAX; ++i) webSocket.disconnect(i);
  now_ms += 100;
}
void extendedCases() {
  clearClients();
  Tcp p[5];
  for (unsigned i = 0; i < 5; ++i) webSocket.connect(i, p[i]);
  // Distinct failure counts 0, 1, 2, 3, 4. Exact mask of all five slots.
  for (unsigned i = 1; i < 5; ++i) p[i].blocked = true;
  check(trySendSocket("state","five",false), "five slots: queued");
  for (unsigned i = 0; i < 4; ++i) {
    tick(i == 0 ? 0 : 100);
    if (i < 3) p[i + 1].blocked = false;
    for (unsigned j = 0; j < 5; ++j)
      check(p[j].attempts == (j <= i ? j + 1 : i + 1), "five slots: attempts by slot and round");
  }
  for (unsigned i = 0; i < 4; ++i)
    check(p[i].live && frames(p[i]) == std::vector<std::string>{"state#five"}, "transient 0..3 EAGAIN: single delivery");
  check(!p[4].live && p[4].wire.empty(), "four EAGAIN: only failed slot closed");
  p[4].blocked = false;
  Tcp new4;
  webSocket.connect(4, new4);
  check(trySendSocket("state","fresh",false), "fresh message queued");
  tick(100);
  for (unsigned i = 0; i < 4; ++i)
    check(frames(p[i]) == std::vector<std::string>({"state#five","state#fresh"}), "fresh mask restores successful slots");
  check(frames(new4) == std::vector<std::string>{"state#fresh"}, "fresh mask reaches fifth slot");

  clearClients();
  Tcp partial, hard, invalid, good, handshake;
  webSocket.connect(0, partial); partial.partialBytes = 2;
  webSocket.connect(1, hard); hard.hardError = true;
  webSocket.connect(2, invalid); invalid.invalidFd = true;
  webSocket.connect(3, good);
  webSocket.offer(handshake); webSocket.loop();
  check(webSocket.isHeader(4), "fifth client waits for handshake");
  check(trySendSocket("state","errors",false), "error test queued");
  uint32_t start = now_ms;
  tick();
  check(!partial.live && partial.wire.size() == 2 && now_ms - start == 500,
        "partial frame times out, shuts down and closes once");
  check(!hard.live && hard.attempts == 1, "hard error closes immediately");
  check(!invalid.live && invalid.attempts == 0, "invalid fd closes without TCP write");
  check(frames(good) == std::vector<std::string>{"state#errors"}, "healthy slot unaffected");
  check(handshake.live && handshake.attempts == 0, "handshake-only slot receives no event");
  unsigned pa = partial.attempts; tick(100);
  check(partial.attempts == pa && hard.attempts == 1 && invalid.attempts == 0,
        "error slots not retried");
  check(frames(good).size() == 1, "no repeat after hard errors");
  webSocket.completeHandshake(4); connectedSnapshot(4);
  check(frames(handshake) == std::vector<std::string>{"stable#2"}, "handshake client receives only initial snapshot");

  clearClients();
  Tcp old, observer, reused;
  webSocket.connect(0, old); old.blocked = true;
  webSocket.connect(1, observer);
  check(trySendSocket("stable","before-reuse",true), "slot reuse: queued");
  tick();
  webSocket.disconnect(0);
  now_ms += 100;
  webSocket.offer(reused); webSocket.loop();
  check(webSocket.isHeader(0), "real DeviceWebSocketsServer::loop accepts replacement");
  current = "after-reuse";
  webSocket.completeHandshake(0); connectedSnapshot(0);
  check(frames(reused) == std::vector<std::string>{"stable#after-reuse"}, "replacement snapshot current");
  tick();
  check(frames(reused) == std::vector<std::string>{"stable#after-reuse"}, "replacement does not inherit pending bit");
  check(frames(observer) == std::vector<std::string>{"stable#before-reuse"}, "observer gets no repeat on reuse");
  check(trySendSocket("stable","after-reuse",true), "new frame after reuse queued");
  tick();
  check(frames(reused) == std::vector<std::string>({"stable#after-reuse","stable#after-reuse"}),
        "replacement included in next frame");

  clearClients();
  Tcp ufast, uslow;
  webSocket.connect(0, ufast); webSocket.connect(1, uslow);
  uslow.blocked = true;
  check(trySendSocket("state","uptime",false), "uptime FIFO: state queued");
  tick();
  now_ms += 30000;
  std::string uptime = "millis#" + std::to_string(now_ms);
  loopSocketUptime();
  check(frames(ufast) == std::vector<std::string>{"state#uptime"} && queuedSocketMessages() == 1,
        "uptime waits in FIFO behind pending state");
  check(uslow.live && uslow.wire.empty(), "queue preserves blocked peer");
  uslow.blocked = false;
  tick(99);
  check(frames(uslow) == std::vector<std::string>{"state#uptime"}, "oldest state delivered before uptime");
  tick(1);
  check(frames(uslow) == std::vector<std::string>({"state#uptime",uptime}), "slow client receives uptime in order");
  check(frames(ufast) == std::vector<std::string>({"state#uptime",uptime}), "fast client receives uptime once in order");

  clearClients();
  check(trySendSocket("state","nobody",false), "no clients: queued");
  tick();
  check(xMessageBufferIsEmpty(socketQueue), "no clients: queue drained");
  Tcp fresh;
  webSocket.connect(0, fresh);
  tick();
  check(fresh.wire.empty(), "new client does not receive previous orphan frame");
  check(trySendSocket("state","heap",false), "low heap: queued");
  heap_free = 15999; heap_largest = 7999;
  tick();
  check(fresh.wire.empty() && !xMessageBufferIsEmpty(socketQueue), "low heap prevents dequeue and write");
  heap_free = 24000; heap_largest = 11999;
  tick(99);
  check(fresh.wire.empty() && !xMessageBufferIsEmpty(socketQueue), "low heap backoff 99 ms");
  tick(1);
  check(fresh.wire.empty() && !xMessageBufferIsEmpty(socketQueue), "largest block hysteresis at 11999");
  heap_free = 23999; heap_largest = 12000;
  tick(100);
  check(fresh.wire.empty() && !xMessageBufferIsEmpty(socketQueue), "free heap hysteresis at 23999");
  heap_free = 24000;
  tick(100);
  check(frames(fresh) == std::vector<std::string>{"state#heap"} && xMessageBufferIsEmpty(socketQueue),
        "heap at recovery limits drains exactly once");
  clearClients();
}
void fifoSnapshotCases() {
  clearClients();
  Tcp old, observer, joining, later;
  webSocket.connect(0, old);
  webSocket.connect(1, observer);
  old.blocked = true;
  check(trySendSocket("stable","pending",true), "FIFO: active pending state queued");
  tick();
  check(trySendSocket("stable","older",true), "FIFO: older state queued");
  queueSocketBroadcast("event#old");
  check(trySendSocket("stable","latest",true), "FIFO: latest state queued");
  current = "latest";
  now_ms += 100;
  webSocket.offer(joining); webSocket.loop(); webSocket.completeHandshake(2);
  publishWhileSnapshot = true;
  connectedSnapshot(2);
  check(frames(joining) == std::vector<std::string>{"stable#latest"},
        "FIFO: new client sees current snapshot (update queued during snapshot)");
  check(current == "during", "FIFO: update during snapshot really occurred");
  webSocket.offer(later); webSocket.loop(); webSocket.completeHandshake(3);
  connectedSnapshot(3);
  check(frames(later) == std::vector<std::string>{"stable#during"},
        "FIFO: second joining client sees newer snapshot");
  check(trySendSocket("stable","future",true), "FIFO: newer state queued");
  queueSocketBroadcast("event#new");
  old.blocked = false;
  for (int i = 0; i < 7; ++i) tick();
  const std::vector<std::string> all = {"stable#pending","stable#older","event#old",
      "stable#latest","stable#during","stable#future","event#new"};
  check(frames(old) == all, "FIFO: recovered client gets every original item once");
  check(frames(observer) == all, "FIFO: observer gets every original item once");
  check(frames(joining) == std::vector<std::string>({"stable#latest","stable#during",
        "stable#future","event#new"}), "FIFO: first joining client skips only pre-snapshot items");
  check(frames(later) == std::vector<std::string>({"stable#during","stable#future","event#new"}),
        "FIFO: second joining client skips different pre-snapshot items");
  check(xMessageBufferIsEmpty(socketQueue), "FIFO: queue drained");
  check(socketQueueFull == 0, "FIFO: no additional overflow");
  clearClients();
}
int main(int argc, char **) {
  Tcp fast, slow, replacement;
  webSocket.connect(0, fast); connectedSnapshot(0);
  webSocket.connect(1, slow); connectedSnapshot(1);
  check(frames(fast) == std::vector<std::string>{"stable#0"} &&
        frames(slow) == frames(fast), "both clients receive initial state");
  fast.wire.clear(); slow.wire.clear();

  current = "1"; slow.blocked = true;
  check(trySendSocket("stable", "1", false), "changed state enters queue");
  tick();
  unsigned attempts = slow.attempts;
  tick(99);
  check(slow.attempts == attempts, "100 ms global backoff");
  tick(1); tick(100); tick(100);
  check(xMessageBufferIsEmpty(socketQueue), "queue item removed after attempts");
  check(socketQueueFull == 0, "queue overflow counter stays zero");
  auto f = frames(fast);
  std::cout << "OBSERVE fast frames=" << f.size() << " slow frames=" << frames(slow).size()
            << " slow connected=" << slow.live << '\n';
  requirement(f == std::vector<std::string>{"stable#1"}, "fast receives changed state once");
  slow.blocked = false;
  for (int i = 0; i < 100; ++i) {
    if (!trySendSocket("stable", "1", false)) std::abort();
    tick(100);
  }
  requirement(!slow.live || frames(slow) == std::vector<std::string>{"stable#1"},
              "slow client receives stable state or is disconnected");
  std::cout << "OBSERVE after 100 equal publications: fast frames=" << frames(fast).size()
            << " slow frames=" << frames(slow).size() << '\n';
  // For the known baseline, four complete fast frames and zero slow frames
  // demonstrate the actual failure, not just a failed acceptance assertion.
  if (argc == 2) {
    check(f == std::vector<std::string>(4, "stable#1"), "baseline: four duplicate frames");
    check(slow.live && frames(slow).empty(), "baseline: connected stale client");
    check(frames(fast) == f, "baseline: equal state does not enqueue again");
  }

  if (argc == 2) {
    check(trySendSocket("stable", "1", true), "forced equal publication enters queue");
    tick();
    check(frames(slow) == std::vector<std::string>{"stable#1"}, "forced equal publication repairs stale state");
  }
  webSocket.disconnect(1);
  webSocket.connect(1, replacement); connectedSnapshot(1);
  check(frames(replacement) == std::vector<std::string>{"stable#1"}, "reconnect snapshot repairs state");
  fast.wire.clear(); replacement.wire.clear();
  current = "2"; replacement.blocked = true;
  check(trySendSocket("stable", "2", false), "next changed state enters queue");
  tick(); tick(100); replacement.blocked = false; tick(100);
  requirement(frames(fast) == std::vector<std::string>{"stable#2"}, "transient failure: no repeat to fast client");
  requirement(!replacement.live || frames(replacement) == std::vector<std::string>{"stable#2"},
              "transient failure: slow receives state or disconnects");
  if (argc == 2) {
    check(frames(fast) == std::vector<std::string>(3, "stable#2"), "baseline: three frames after transient failure");
    check(frames(replacement) == std::vector<std::string>{"stable#2"}, "baseline: slow receives once after recovery");
    check(violations == 3, "baseline: three delivery requirement violations reproduced");
  }
  if (argc == 1) { extendedCases(); fifoSnapshotCases(); }
  std::cout << checks << " checks / " << errors << " unexpected FAIL / " << violations << " requirement violations\n";
  return errors || (argc != 2 && violations);
}
'''


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--source-root", type=Path, default=ROOT / "src")
    parser.add_argument("--local-source", type=Path, default=ROOT / "src/base/local_tasks.h")
    parser.add_argument("--library", type=Path, default=LIB)
    parser.add_argument("--expect-known-defect", action="store_true")
    args = parser.parse_args()
    src = (args.source_root / "main.cpp").read_text()
    local = args.local_source.read_text()
    lib = (args.library / "WebSockets.cpp").read_text()
    server = (args.library / "WebSocketsServer.cpp").read_text()
    methods = "\n".join(extract_function(source, signature) for source, signature in (
        (lib, "uint8_t WebSockets::createHeader("),
        (lib, "bool WebSockets::sendFrame("),
        (server, "bool WebSocketsServerCore::clientIsConnected(WSclient_t *"),
        (server, "int WebSocketsServerCore::connectedClients("),
        (server, "bool WebSocketsServerCore::sendTXT(uint8_t num, uint8_t * payload"),
        (server, "bool WebSocketsServerCore::sendTXT(uint8_t num, const char * payload"),
    ))
    start = src.index("class DeviceWebSocketsServer : public WebSocketsServer {")
    end = src.index("\n#else\nusing DeviceWebSocketsServer", start)
    transport = src[start:end]
    if "void loop()" not in transport:
        transport = transport.replace("public:", "public:\n  void loop() {}", 1)
    transport += "\nDeviceWebSocketsServer webSocket(81);\n"
    queue = "#if defined(ESP32) && defined(TWO_CORE)\n" + local[
        local.index("#ifdef SYSTEM_STATUS\nstatic uint32_t socketQueueFull"):local.index("\nvoid ModelSetLocalStart")]
    cache = local[local.index("#define SOCKET_VALUE_CACHE_MAX"):local.index("\n#if defined(TAC11xx_SERIAL) || defined(KWS306L_SERIAL)", local.index("#define SOCKET_VALUE_CACHE_MAX"))]
    snapshot = ("bool sendInitialSocketValues(uint8_t);\n"
                + extract_function(local, "bool sendInitialSocketText(")
                + "\nvoid connectedSnapshot(uint8_t num) {\n"
                + local[local.index("#if defined(ESP32) && defined(TWO_CORE)", local.index("case WStype_CONNECTED:")):local.index("  }break;", local.index("case WStype_CONNECTED:"))]
                + "\n}\n")
    with TemporaryDirectory() as path:
        cpp = Path(path) / "test.cpp"
        exe = Path(path) / "test"
        cpp.write_text(HOST + methods + "\n" + transport + queue + cache + snapshot
                       + extract_function(local, "void loopSocketUptime()") + TESTS)
        run(["g++", "-std=c++17", "-O2", str(cpp), "-o", str(exe)], check=True)
        return run([str(exe)] + (["known-defect"] if args.expect_known_defect else [])).returncode


if __name__ == "__main__":
    raise SystemExit(main())
