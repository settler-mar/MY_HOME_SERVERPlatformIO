"""Проверка очереди HTTP-клиентов на ПК. Сеть и сборка прошивки не нужны."""
from pathlib import Path
from subprocess import run
import sys
from tempfile import TemporaryDirectory

ROOT = Path(__file__).resolve().parents[1]


HOST = r'''
#include <climits>
#include <cstdio>
#include <cstring>
#include <cstdint>
#include <deque>
#include <iostream>
#include <memory>
#include <utility>
#include <vector>

constexpr unsigned long HTTP_MAX_DATA_WAIT = 5000;
constexpr unsigned long HTTP_MAX_CLOSE_WAIT = 5000;
static unsigned long now_ms;
unsigned long millis() { return now_ms; }

struct Peer {
  int id;
  bool ready = false, connected = true, sse = false;
  unsigned served = 0;
  unsigned long served_at = 0;
  Peer(int id_, bool ready_) : id(id_), ready(ready_) {}
};

// NetworkClient копирует общий дескриптор. Последняя копия закрывает его.
struct Socket {
  std::shared_ptr<Peer> peer;
  explicit Socket(std::shared_ptr<Peer> p) : peer(p) {}
  ~Socket() { peer->connected = false; }
};

struct NetworkClient {
  std::shared_ptr<Socket> socket;
  NetworkClient() = default;
  explicit NetworkClient(std::shared_ptr<Peer> peer) : socket(std::make_shared<Socket>(peer)) {}
  bool connected() { return socket && socket->peer->connected; }
  operator bool() { return connected(); }
  int available() { return connected() && socket->peer->ready; }
  bool isSSE() { return connected() && socket->peer->sse; }
  void stop() {
    if (socket) socket->peer->connected = false;
    socket.reset();
  }
};

struct NetworkServer {
  std::deque<NetworkClient> pending;
  NetworkClient cached;
  std::shared_ptr<Peer> ready_on_accept;
  bool hasClient() {
    // NetworkServer.cpp:141–161 принимает сокет, а accept() возвращает его.
    if (!cached && !pending.empty()) {
      cached = pending.front();
      pending.pop_front();
      if (ready_on_accept) ready_on_accept->ready = true;
    }
    return bool(cached);
  }
  NetworkClient accept() {
    if (cached) {
      NetworkClient client = cached;
      cached = NetworkClient();
      return client;
    }
    if (pending.empty()) return NetworkClient();
    NetworkClient client = pending.front();
    pending.pop_front();
    return client;
  }
};

enum HTTPClientStatus { HC_NONE, HC_WAIT_READ, HC_WAIT_CLOSE };
using PGM_P = const char *;

class WebServer {
protected:
  NetworkServer _server;
  NetworkClient _currentClient;
  HTTPClientStatus _currentStatus = HC_NONE;
  bool _chunked = false;
  unsigned long _statusChange = 0;

  virtual size_t _currentClientWrite(const char *b, size_t n) { return transfer(b, n); }
  virtual size_t _currentClientWrite_P(PGM_P b, size_t n) { return transfer(b, n); }

public:
  // Модель NetworkClient::write в SDK 3.3.12: десять попыток, если send вернул 0.
  unsigned calls = 0, selects = 0, wait_ms = 0;
  bool writable = true;
  size_t transfer(const char *, size_t n) {
    ++calls;
    selects += n && writable ? 1 : 10;
    if (!writable) wait_ms += 10000;
    return writable ? n : 0;
  }
  size_t writeRam(const char *b, size_t n) { return _currentClientWrite(b, n); }
  size_t writeFlash(PGM_P b, size_t n) { return _currentClientWrite_P(b, n); }

  explicit WebServer(int) {}
  // Модель WebServer.cpp:423–507 (Arduino ESP32 3.x). Разбор полного
  // запроса и отправку ответа заменяет счётчик обслуженных запросов.
  virtual void handleClient() {
    if (_currentStatus == HC_NONE) {
      _currentClient = _server.accept();
      if (!_currentClient) return;
      _currentStatus = HC_WAIT_READ;
      _statusChange = millis();
    }
    bool keepCurrentClient = false;
    if (_currentClient.connected()) {
      switch (_currentStatus) {
        case HC_NONE: break;
        case HC_WAIT_READ:
          if (_currentClient.available()) {
            auto &peer = *_currentClient.socket->peer;
            ++peer.served;
            peer.served_at = millis();
            peer.ready = false;
            if (_currentClient.isSSE()) {
              _currentStatus = HC_WAIT_CLOSE;
              _statusChange = millis();
              keepCurrentClient = true;
            }
          } else if (millis() - _statusChange <= HTTP_MAX_DATA_WAIT) {
            keepCurrentClient = true;
          }
          break;
        case HC_WAIT_CLOSE:
          if (_currentClient.isSSE()) _statusChange = millis();
          keepCurrentClient = millis() - _statusChange <= HTTP_MAX_CLOSE_WAIT;
          break;
      }
    }
    if (!keepCurrentClient) {
      _currentClient = NetworkClient();
      _currentStatus = HC_NONE;
    }
  }

  // Средства моделирования событий сети; прошивка их не использует.
  std::shared_ptr<Peer> enqueue(int id, bool ready = false) {
    auto peer = std::make_shared<Peer>(id, ready);
    _server.pending.emplace_back(peer);
    return peer;
  }
  std::shared_ptr<Peer> setCurrent(int id, bool ready) {
    auto peer = std::make_shared<Peer>(id, ready);
    _currentClient = NetworkClient(peer);
    _currentStatus = HC_WAIT_READ;
    _statusChange = millis();
    return peer;
  }
  bool queueEmpty() { return _server.pending.empty() && !_server.cached; }
  void readyOnHasClient(const std::shared_ptr<Peer> &peer) { _server.ready_on_accept = peer; }
};
'''


CASES = r'''
static int failures = 0;

void check(const char *name, bool ok) {
  std::cout << (ok ? "PASS " : "FAIL ") << name << '\n';
  if (!ok) ++failures;
}

void tick(MyHomeWebServer &server, unsigned count = 1) {
  while (count--) {
    server.handleClient();
    now_ms += 10;
  }
}

void response(const std::shared_ptr<Peer> &peer, unsigned long start, const char *name) {
  const bool ok = peer->served == 1 && peer->served_at - start < 100;
  std::cout << (ok ? "PASS " : "FAIL ") << name << ": ";
  if (peer->served) std::cout << peer->served_at - start << " ms";
  else std::cout << "no response in 6000 ms";
  std::cout << '\n';
  if (!ok) ++failures;
}

void ready(MyHomeWebServer &server, const std::shared_ptr<Peer> &peer, const char *name) {
  const unsigned long start = millis();
  // Не выходим при превышении критерия: фиксируем реальную задержку.
  for (unsigned i = 0; i < 600 && !peer->served; ++i) tick(server);
  response(peer, start, name);
}

int main() {
  for (int idle = 0; idle <= 3; ++idle) {
    now_ms = 1000;
    MyHomeWebServer server(80);
    std::vector<std::shared_ptr<Peer>> peers;
    for (int i = 0; i < idle; ++i) {
      peers.push_back(server.enqueue(i));
      tick(server);  // Все idle уже приняты, готовый запрос поступает позже.
    }
    auto peer = server.enqueue(10, true);
    const char *names[] = {"0 idle + ready", "1 idle + ready", "2 idle + ready", "3 idle + ready"};
    ready(server, peer, names[idle]);
    bool kept = true;
    for (int i = 0; i < idle && i < 2; ++i)
      kept = kept && peers[i]->connected && !peers[i]->served;
    if (idle != 3) check("parked idle retained", kept);
  }
  {
    now_ms = 1000;
    MyHomeWebServer server(80);
    tick(server, 10);
    check("no queued client", server.queueEmpty());
    auto a = server.enqueue(1); tick(server);
    auto b = server.enqueue(2); tick(server);
    auto c = server.enqueue(3); tick(server, 2);
    check("full idle slots, no new client", server.queueEmpty() && a->connected && b->connected && c->connected);
    c->ready = true;
    ready(server, c, "current becomes ready without new client");
  }
  {
    now_ms = 1000;
    MyHomeWebServer server(80);
    server.enqueue(1); tick(server);
    server.enqueue(2); tick(server);
    auto peer = server.setCurrent(3, true);
    ready(server, peer, "ready current, parked slots full");
  }
  {
    now_ms = 1000;
    MyHomeWebServer server(80);
    auto a = server.enqueue(1); tick(server);
    auto b = server.enqueue(2); tick(server);
    auto c = server.enqueue(3); tick(server);
    a->ready = true;
    ready(server, a, "parked becomes ready, current idle");
    check("other parked client retained", b->connected && !b->served);
    c->ready = true;
    ready(server, c, "displaced current restored");
  }
  {
    now_ms = 1000;
    MyHomeWebServer server(80);
    auto a = server.enqueue(1); tick(server);
    auto b = server.enqueue(2); tick(server);
    server.enqueue(3); tick(server);
    server.enqueue(4);
    server.enqueue(5);
    server.enqueue(6);
    auto peer = server.enqueue(7, true);
    ready(server, peer, "chain of idle clients before ready");
    check("first two parked survive idle chain", a->connected && b->connected);
  }
  {
    now_ms = 1000;
    MyHomeWebServer server(80);
    auto sse = server.enqueue(1, true);
    sse->sse = true;
    ready(server, sse, "SSE request starts");
    auto peer = server.enqueue(2, true);
    tick(server, 510);
    check("SSE current not evicted after 5100 ms", sse->connected && !peer->served);
    sse->connected = false;
    ready(server, peer, "queued ready after SSE closes");
  }
  {
    now_ms = 1000;
    MyHomeWebServer server(80);
    server.enqueue(1); tick(server);
    server.enqueue(2); tick(server);
    auto current = server.enqueue(3); tick(server);
    auto pending = server.enqueue(4, true);
    // Пока hasClient() принимает сокет, текущий клиент получает запрос.
    server.readyOnHasClient(current);
    const unsigned long start = millis();
    for (unsigned i = 0; i < 600 && (!current->served || !pending->served); ++i) tick(server);
    response(current, start, "current receives data while pending is cached");
    response(pending, start, "cached pending accepted after current");
    check("both racing clients served once", current->served == 1 && pending->served == 1);
  }
  {
    now_ms = 1000;
    MyHomeWebServer server(80);
    auto a = server.enqueue(1); tick(server);
    auto b = server.enqueue(2); tick(server);
    a->connected = false;
    auto c = server.enqueue(3); tick(server);
    auto peer = server.enqueue(4, true);
    ready(server, peer, "disconnected parked frees slot");
    check("no response to disconnected client", !a->served && b->connected && c->connected);
  }
  {
    now_ms = 1000;
    MyHomeWebServer server(80);
    auto a = server.enqueue(1); tick(server);
    auto b = server.enqueue(2); tick(server);
    now_ms = 6001;  // Первый вышел за предел 5000 мс, второй ещё нет.
    auto c = server.enqueue(3); tick(server);
    check("expired parked released", !a->connected && !a->served && b->connected && c->connected);
    auto peer = server.enqueue(4, true);
    ready(server, peer, "expired parked frees slot");
  }
  {
    // На ПК unsigned long может иметь другую ширину, но разность временных
    // отметок имеет ту же модульную арифметику, что и на ESP32.
    now_ms = ULONG_MAX - 40;
    MyHomeWebServer server(80);
    auto a = server.enqueue(1); tick(server);
    auto b = server.enqueue(2); tick(server);
    tick(server, 10);
    check("clock wrapped, live idle retained", millis() < 1000 && a->connected && b->connected);
    b->ready = true;
    ready(server, b, "ready parked across clock wrap");
    tick(server, 501);
    check("expired after clock wrap", !a->connected && !a->served);
  }
  return failures != 0;
}
'''


if __name__ == '__main__':
    source = Path(sys.argv[1]) if len(sys.argv) > 1 else ROOT / 'src/base/web_server.h'
    text = source.read_text()
    start = text.index('class MyHomeWebServer : public WebServer {')
    end = text.index('\nMyHomeWebServer server(', start)
    with TemporaryDirectory() as folder:
        binary = Path(folder) / 'http_waiting_clients'
        run(['g++', '-std=c++11', '-x', 'c++', '-', '-o', binary],
            text=True, input=HOST + text[start:end] + CASES, check=True)
        run([binary], cwd=folder, timeout=10, check=True)
