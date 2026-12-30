"""Host test of the MY_HOME WS transport loop; no network or ESP build.

Extract the real DeviceWebSocketsServer class and baseline loop methods from
installed WebSockets 2.7.3. Fake TCP reads use simulated time. The library's
header parser and frame handler are mocks, so this cannot certify RFC6455, HA,
or measured ESP performance.
"""
from pathlib import Path
from subprocess import run
from tempfile import TemporaryDirectory
import argparse

ROOT = Path(__file__).resolve().parents[1]
DEFAULT_LIB = ROOT / ".pio/libdeps/industrial_panel_eth01/WebSockets/src/WebSocketsServer.cpp"

HOST = r'''
#include <algorithm>
#include <cerrno>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <deque>
#include <iostream>
#include <limits>
#include <memory>
#include <new>
#include <string>
#include <utility>
#include <vector>

static uint32_t now_ms;
static unsigned blocked_reads, blocked_ms;
static bool fail_alloc;
uint32_t millis() { return now_ms; }
void delay(unsigned ms) { now_ms += ms; }

class String {
  std::string s;
public:
  String() = default;
  String(const char *v) : s(v) {}
  String(const std::string &v) : s(v) {}
  String &operator=(const char *v) { s = v ? v : ""; return *this; }
  unsigned length() const { return s.length(); }
  const char *c_str() const { return s.c_str(); }
  bool concat(char c) { if (fail_alloc) return false; s += c; return true; }
  bool concat(const char *p, unsigned n) { if (fail_alloc) return false; s.append(p, n); return true; }
  bool reserve(unsigned n) { if (fail_alloc) return false; s.reserve(n); return true; }
  void remove(unsigned start) { if (start < s.size()) s.erase(start); }
  void remove(unsigned start, unsigned count) { if (start < s.size()) s.erase(start, count); }
  String &operator+=(char c) { concat(c); return *this; }
  String &operator+=(const char *v) { concat(v, std::strlen(v)); return *this; }
};

struct Peer {
  std::deque<unsigned char> data;
  std::vector<std::string> lines;
  std::string frames;
  unsigned accepted = 0, reads = 0, upgrades = 0, disconnects = 0, pings = 0;
  bool connected = true;
  bool reject = false;
  bool require_auth = false;
  void feed(const std::string &s) { data.insert(data.end(), s.begin(), s.end()); }
};

struct NetworkClient {
  std::shared_ptr<Peer> peer;
  NetworkClient() = default;
  explicit NetworkClient(std::shared_ptr<Peer> p) : peer(std::move(p)) {}
  bool connected() const { return peer && peer->connected; }
  explicit operator bool() const { return connected(); }
  int available() const { return connected() ? int(peer->data.size()) : 0; }
  int fd() const { return connected() ? 1 : -1; }
  void setNoDelay(bool) {}
  void setTimeout(unsigned) {}
  void stop() { if (peer) peer->connected = false; }
  int read() {
    if (!available()) return -1;
    auto c = peer->data.front();
    peer->data.pop_front();
    ++peer->reads;
    return c;
  }
  int read(uint8_t *out, size_t n) {
    size_t i = 0;
    for (; i < n && available(); ++i) out[i] = read();
    return int(i);
  }
  int peek() const { return available() ? peer->data.front() : -1; }
  String readStringUntil(char terminator) {
    std::string s;
    while (available()) {
      int c = read();
      if (c == terminator) return String(s);
      s += char(c);
    }
    // Arduino Stream::timedRead waits until the configured 5000 ms timeout.
    // Simulate that interval instead of allowing a real blocking read.
    ++blocked_reads;
    blocked_ms += 5000;
    now_ms += 5000;
    return String(s);
  }
};
using WiFiClient = NetworkClient;

struct NetworkServer {
  std::deque<std::shared_ptr<Peer>> pending;
  bool hasClient() { return !pending.empty(); }
  NetworkClient accept() {
    if (!hasClient()) return NetworkClient();
    auto p = pending.front();
    pending.pop_front();
    ++p->accepted;
    return NetworkClient(p);
  }
};

#define WEBSOCKETS_NETWORK_CLASS NetworkClient
#define WEBSOCKETS_SERVER_CLIENT_MAX 5
#define NETWORK_ESP8266 1
#define NETWORK_ESP32 4
#define NETWORK_RP2040 6
#define NETWORK_WIFI_NINA 8
#define WEBSOCKETS_NETWORK_TYPE NETWORK_ESP32
#define DEBUG_WEBSOCKETS(...) do {} while(0)
#define WEBSOCKETS_YIELD() do {} while(0)
#define WSop_text 1

enum Status { WSC_NOT_CONNECTED, WSC_HEADER, WSC_CONNECTED };
struct WSclient_t {
  uint8_t num = 0;
  Status status = WSC_NOT_CONNECTED;
  NetworkClient *tcp = nullptr;
  uint32_t lastPing = 0;
  String base64Authorization;
};

class WebSockets {
protected:
  virtual void clientDisconnect(WSclient_t *client) = 0;
  void clientDisconnect(WSclient_t *client, uint16_t) { clientDisconnect(client); }
  void handleWebsocket(WSclient_t *client) {
    // The actual library parser is out of scope for this transport test.
    while (client->tcp && client->tcp->available())
      client->tcp->peer->frames += char(client->tcp->read());
  }
  void handleHBTimeout(WSclient_t *) {}
  virtual size_t write(WSclient_t *, uint8_t *, size_t) { return 0; }
  bool sendFrame(WSclient_t *, int, uint8_t *, size_t, bool, bool) { return true; }
};
class WebSocketsServerCore : protected WebSockets {
protected:
  bool _runnning = true;
  WSclient_t _clients[WEBSOCKETS_SERVER_CLIENT_MAX]{};
  void clientDisconnect(WSclient_t *client) override {
    if (client->tcp) {
      auto p = client->tcp->peer;
      if (p) { ++p->disconnects; p->connected = false; }
      delete client->tcp;
      client->tcp = nullptr;
    }
    client->status = WSC_NOT_CONNECTED;
  }
  bool clientIsConnected(WSclient_t *client) {
    if (client->tcp && client->tcp->connected() && client->status != WSC_NOT_CONNECTED)
      return true;
    if (client->tcp) clientDisconnect(client);
    return false;
  }
  WSclient_t *handleNewClient(NetworkClient *tcp) {
    for (auto &client : _clients) {
      if (clientIsConnected(&client)) continue;
      client.tcp = tcp;
      client.status = WSC_HEADER;
      client.lastPing = millis();
      return &client;
    }
    tcp->stop();
    if (tcp->peer) ++tcp->peer->disconnects;
    delete tcp;
    return nullptr;
  }
  void handleHeader(WSclient_t *client, String *line) {
    // Record exactly what the transport passes to the parser.
    auto p = client->tcp->peer;
    const std::string text = line->c_str();
    p->lines.push_back(text);
    if (text == "Authorization: Basic token\r") client->base64Authorization = "token";
    if (text.empty() || text == "\r") {
      if (p->reject || (p->require_auth && client->base64Authorization.length() == 0)) clientDisconnect(client);
      else {
        client->status = WSC_CONNECTED;
        ++p->upgrades;
      }
    }
  }
  void handleHBPing(WSclient_t *client) {
    if (client->tcp) ++client->tcp->peer->pings;
  }
  void handleClientData();
public:
  WebSocketsServerCore() {
    for (unsigned i = 0; i < WEBSOCKETS_SERVER_CLIENT_MAX; ++i) _clients[i].num = i;
  }
  virtual ~WebSocketsServerCore() {
    for (auto &client : _clients) delete client.tcp;
  }
  void loop();
};
class WebSocketsServer : public WebSocketsServerCore {
protected:
  NetworkServer net;
  NetworkServer *_server = &net;
  void handleNewClients();
public:
  explicit WebSocketsServer(int) {}
  void loop();
  std::shared_ptr<Peer> enqueue(std::string s = "") {
    auto p = std::make_shared<Peer>();
    p->feed(s);
    net.pending.push_back(p);
    return p;
  }
  unsigned pending() const { return net.pending.size(); }
};

#define MALLOC_CAP_INTERNAL 1
#define MALLOC_CAP_DMA 2
size_t heap_caps_get_free_size(uint32_t) { return 50000; }
size_t heap_caps_get_largest_free_block(uint32_t) { return 40000; }
#define MSG_DONTWAIT 0
#define SHUT_RDWR 2
long lwip_send(int, const uint8_t *, size_t n, int) { return long(n); }
void lwip_shutdown(int, int) {}
struct SerialMock { template <class... Args> void printf(const char *, Args...) {} } Serial;
'''

CASES = r'''
static unsigned passed = 0, failed = 0;
void check(const std::string &label, bool ok) {
  std::cout << (ok ? "PASS " : "FAIL ") << label << '\n';
  (ok ? passed : failed)++;
}
void reset(uint32_t start = 100) {
  now_ms = start;
  blocked_reads = blocked_ms = 0;
  fail_alloc = false;
}

const std::string upgrade =
  "GET / HTTP/1.1\r\nHost: test\r\nUpgrade: websocket\r\nConnection: Upgrade\r\n"
  "Sec-WebSocket-Key: test\r\nSec-WebSocket-Version: 13\r\nOrigin: test\r\n\r\n";

int main() {
  {
    reset();
    DeviceWebSocketsServer ws(81);
    auto p = ws.enqueue(upgrade);
    unsigned calls = 0;
    do { ws.loop(); ++calls; } while (!p->upgrades && calls < 12);
    std::cout << "Complete Upgrade loops=" << calls << " simulated blocked_ms=" << blocked_ms << '\n';
    check("complete HTTP Upgrade processed in one loop", calls == 1 && p->upgrades == 1);
    check("all eight header lines delivered in order", p->lines.size() == 8 &&
          p->lines.front() == "GET / HTTP/1.1\r" && p->lines.back() == "\r");
  }
  {
    reset();
    DeviceWebSocketsServer ws(81);
    auto p = ws.enqueue("GET / HT");
    ws.loop();
    check("fragment without LF: no blocking", blocked_reads == 0 && now_ms == 100);
    check("fragment without LF: parser not called", p->lines.empty());
    ws.loop();
    p->feed("TP/1.1\r\nHost: test\r");
    ws.loop();
    check("complete fragment delivered once", p->lines.size() == 1 && p->lines[0] == "GET / HTTP/1.1\r");
    p->feed("\n\r\n");
    ws.loop();
    check("second fragmented line and final LF accepted", p->upgrades == 1 && p->lines.size() == 3 &&
          p->lines[1] == "Host: test\r");
  }
  {
    reset();
    DeviceWebSocketsServer ws(81);
    auto p = ws.enqueue(upgrade + "frame");
    ws.loop();
    check("no frame bytes consumed by Upgrade loop", p->upgrades == 1 && p->frames.empty() && p->data.size() == 5);
    for (int i = 0; i < 8 && !p->upgrades; ++i) ws.loop();
    ws.loop();
    check("frame handled in next loop", p->frames == "frame");
  }
  {
    reset();
    DeviceWebSocketsServer ws(81);
    auto idle = ws.enqueue();
    ws.loop();
    now_ms += 4999;
    ws.loop();
    check("idle survives at 4999 ms", idle->connected);
    now_ms += 1;
    ws.loop();
    check("idle expires at 5000 ms", !idle->connected && idle->disconnects == 1);
    now_ms += 1;
    ws.loop();
    check("expired socket not disconnected twice", idle->disconnects == 1);
  }
  {
    reset(std::numeric_limits<uint32_t>::max() - 2500);
    DeviceWebSocketsServer ws(81);
    auto p = ws.enqueue("GET / HTTP");
    ws.loop();
    // Partial progress must not refresh the absolute handshake timeout.
    now_ms = std::numeric_limits<uint32_t>::max() - 200;
    p->feed("/1.1");
    ws.loop();
    now_ms = 2498;
    ws.loop();
    check("absolute deadline wraps: 4999 ms still connected", p->connected);
    now_ms = 2499;
    ws.loop();
    check("absolute deadline wraps: 5000 ms disconnects", !p->connected);
  }
  {
    reset();
    DeviceWebSocketsServer ws(81);
    auto p = ws.enqueue(std::string(1023, 'x') + "\n\r\n");
    ws.loop();
    check("1024 bytes/client/loop limit", p->reads <= 1024 && p->lines.size() <= 1);
    ws.loop();
    check("boundary line accepted", p->connected && p->upgrades == 1 && p->lines[0].size() == 1023);
  }
  {
    reset(0);
    DeviceWebSocketsServer ws(81);
    auto p = ws.enqueue(std::string(1024, 'x') + "\n\r\n");
    ws.loop();
    check("1024-character line pending until LF", p->connected && p->lines.empty() && p->reads == 1024);
    ws.loop();
    check("1024-character line accepted", p->upgrades == 1 && p->lines[0].size() == 1024);
  }
  {
    reset();
    DeviceWebSocketsServer ws(81);
    auto p = ws.enqueue(std::string(1025, 'x') + "\n");
    ws.loop(); ws.loop();
    check("oversized line is rejected", !p->connected && p->lines.empty());
  }
  {
    reset();
    DeviceWebSocketsServer ws(81);
    std::vector<std::shared_ptr<Peer>> peers;
    for (int i = 0; i < 5; ++i) { peers.push_back(ws.enqueue()); ws.loop(); }
    for (auto &p : peers) {
      for (int i = 0; i < 100; ++i) p->feed(std::string(50, 'x') + "\r\n");
    }
    ws.loop();
    unsigned reads = 0;
    bool capped = true;
    for (const auto &p : peers) { reads += p->reads; capped = capped && p->reads <= 1024; }
    std::cout << "Five pending headers, bytes read=" << reads << '\n';
    check("all per-client budgets respected", capped);
    check("available bulk work drained up to 4096 bytes", reads == 4096);
    check("global 4096 byte/loop budget", reads <= 4096);
    // Check every peer gets a chance on later loops; first four must not starve fifth.
    for (int i = 0; i < 6; ++i) ws.loop();
    check("last client gets read service by seventh loop", peers.back()->reads > 0);
  }
  {
    reset();
    DeviceWebSocketsServer ws(81);
    auto p = ws.enqueue();
    for (int i = 0; i < 4; ++i) p->feed(std::string(1022, 'x') + "\n");
    p->feed("\r\n");
    for (int i = 0; i < 5; ++i) ws.loop();
    check("request ending before 4096 bytes accepted", p->upgrades == 1 && p->connected);
  }
  {
    reset();
    DeviceWebSocketsServer ws(81);
    auto p = ws.enqueue();
    // 3 * 1024 + 1022 + 2 = 4096 bytes, including the final CRLF.
    for (int i = 0; i < 3; ++i) p->feed(std::string(1023, 'x') + "\n");
    p->feed(std::string(1021, 'x') + "\n\r\n");
    for (int i = 0; i < 5; ++i) ws.loop();
    check("exactly 4096-byte request accepted", p->upgrades == 1 && p->reads == 4096 && p->connected);
  }
  {
    reset();
    DeviceWebSocketsServer ws(81);
    auto p = ws.enqueue();
    for (int i = 0; i < 4; ++i) p->feed(std::string(1023, 'x') + "\n");
    p->feed("\r\n");
    for (int i = 0; i < 6; ++i) ws.loop();
    check("request over 4096 bytes rejected", p->upgrades == 0 && !p->connected);
  }
  {
    reset();
    DeviceWebSocketsServer ws(81);
    auto p = ws.enqueue("GET / HTTP/1.1\r\nAuthorization: Basic token\r\n\r\n");
    for (int i = 0; i < 8 && !p->upgrades; ++i) ws.loop();
    check("auth parser saw credentials", p->upgrades == 1);
    p->connected = false;
    auto next = ws.enqueue(upgrade);
    next->require_auth = true;
    for (int i = 0; i < 8 && !next->upgrades && next->connected; ++i) ws.loop();
    check("reused slot cannot inherit prior credentials", !next->connected && next->upgrades == 0);
  }
  {
    reset();
    DeviceWebSocketsServer ws(81);
    auto p = ws.enqueue("GET / broken");
    auto p2 = ws.enqueue(upgrade);
    ws.loop();
    check("only one new TCP connection accepted per loop", p->accepted == 1 && p2->accepted == 0);
    ws.loop();
    check("slow header does not block a new complete Upgrade", blocked_reads == 0 && p2->upgrades == 1);
    ws.loop();
    p2->feed("data");
    ws.loop();
    check("connected client can receive frame while slow Upgrade pending", p2->frames == "data");
    p->connected = false;
    auto next = ws.enqueue(upgrade);
    ws.loop();
    check("reused slot contains no preceding partial header", next->upgrades == 1 &&
          !next->lines.empty() && next->lines.front() == "GET / HTTP/1.1\r");
  }
  {
    reset();
    DeviceWebSocketsServer ws(81);
    std::vector<std::shared_ptr<Peer>> peers;
    for (int i = 0; i < 5; ++i) { peers.push_back(ws.enqueue()); ws.loop(); }
    auto reject = ws.enqueue(upgrade);
    ws.loop();
    bool alive = true;
    for (auto &p : peers) alive = alive && p->connected;
    check("sixth TCP rejected without losing existing sockets", !reject->connected && alive);
    peers[2]->connected = false;
    auto next = ws.enqueue(upgrade);
    ws.loop();
    check("released slot reused", next->upgrades == 1);
  }
  {
    reset();
    DeviceWebSocketsServer ws(81);
    auto p = ws.enqueue(upgrade);
    p->reject = true;
    ws.loop();
    check("library parser rejection propagated", p->upgrades == 0 && !p->connected && p->disconnects == 1);
  }
  {
    reset();
    DeviceWebSocketsServer ws(81);
    auto p = ws.enqueue("GET / HTTP/1.1\r\n");
    fail_alloc = true;
    ws.loop();
    check("header allocation failure closes affected socket", !p->connected && p->upgrades == 0);
    fail_alloc = false;
  }
  std::cout << passed << " PASS / " << failed << " FAIL\n";
  return failed != 0;
}
'''


def extract_function(source, name):
    start = source.index(name)
    pos = source.index("{", start)
    depth = 0
    # The installed bodies are simple; braces in comments/strings balance.
    for i in range(pos, len(source)):
        if source[i] == "{":
            depth += 1
        elif source[i] == "}":
            depth -= 1
            if depth == 0:
                return source[start : i + 1]
    raise ValueError(name)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("source", nargs="?", type=Path, default=ROOT / "src/main.cpp")
    parser.add_argument("--library", type=Path, default=DEFAULT_LIB)
    args = parser.parse_args()
    source = args.source.read_text()
    start = source.index("class DeviceWebSocketsServer : public WebSocketsServer {")
    end = source.index("\n#else\nusing DeviceWebSocketsServer", start)
    lib = args.library.read_text()
    methods = "\n".join(extract_function(lib, name) for name in (
        "void WebSocketsServer::handleNewClients(void)",
        "void WebSocketsServerCore::handleClientData(void)",
        "void WebSocketsServerCore::loop(void)",
        "void WebSocketsServer::loop(void)",
    ))
    with TemporaryDirectory() as folder:
        binary = Path(folder) / "ws_handshake_budget"
        run(["g++", "-std=c++11", "-Wall", "-Wextra", "-x", "c++", "-", "-o", binary],
            text=True, input=HOST + methods + source[start:end] + CASES, check=True)
        return run([binary], cwd=folder, timeout=10).returncode


if __name__ == "__main__":
    raise SystemExit(main())
