"""Exercise the real /values writer and SDK3 chunk assembly on a host transport."""
from pathlib import Path
from subprocess import run
from tempfile import TemporaryDirectory
from test_http_waiting_clients import HOST

root = Path(__file__).resolve().parents[1]
web = (root / 'src/base/web_server.h').read_text()
base = (root / 'src/base/base_module.h').read_text()
web = web[web.index('class MyHomeWebServer : public WebServer {'):
          web.index('\nMyHomeWebServer server(')]
writer = base[base.index('class ValueResponseWriter : public Print {'):
              base.index('// ArduinoJson skips')]
host = HOST.replace('  bool writable = true;', '''  bool writable = true;
  size_t writeLimit = SIZE_MAX;
  std::vector<std::string> frames;
  NetworkClient client() { return _currentClient; }
  void chunked(bool mode) { _chunked = mode; }
  bool chunked() { return _chunked; }
  void sendContent(const char *ptr, size_t len) { transfer(ptr, len); }
  void finalize() {
    if (_chunked) {
      transfer("0\\r\\n\\r\\n", 5);
      _chunked = false;
    }
  }''').replace('  size_t transfer(const char *, size_t n) {',
               '''  size_t transfer(const char *data, size_t n) {
    size_t count = std::min(n, writeLimit);
    if (writable) frames.emplace_back(data, count);''').replace(
                   '    return writable ? n : 0;', '    return writable ? count : 0;')
common = r'''
#include <cassert>
#include <string>
#include <algorithm>
using std::min;
struct Print {
  virtual size_t write(uint8_t) = 0;
};
MyHomeWebServer server(80);
bool lowMemory = false;
bool httpLowMemory() { return lowMemory; }
'''
cases = r'''
void reset(bool chunked = true) {
  server.setCurrent(1, true);
  server.chunked(chunked);
  server.frames.clear();
  server.calls = 0;
  server.writeLimit = SIZE_MAX;
  lowMemory = false;
}
std::string expectedChunk(const std::string &data) {
  char size[20];
  snprintf(size, sizeof(size), "%zx\r\n", data.size());
  return std::string(size) + data + "\r\n";
}
int main() {
#if defined(ESP32) && ESP_ARDUINO_VERSION_MAJOR >= 3
  for (size_t n = 1; n <= 1024; ++n) {
    reset();
    ValueResponseWriter writer;
    std::string value(n, 'x');
    writer.write(reinterpret_cast<const uint8_t *>(value.data()), n);
    writer.flush();
    writer.flush();
    assert(writer.good() && server.chunked() && server.calls == 1);
    assert(server.frames == std::vector<std::string>{expectedChunk(value)});
  }
  std::cout << "PASS all chunk sizes 1 through 1024 and repeated flush\n";
  reset();
  {
    ValueResponseWriter writer;
    std::string value(10473, 'x');
    assert(writer.write(reinterpret_cast<const uint8_t *>(value.data()), value.size()) == value.size());
    writer.flush();
    assert(writer.good() && server.calls == 11);
    for (size_t i = 0; i < 11; ++i)
      assert(server.frames[i] == expectedChunk(value.substr(i * 1024, 1024)));
    server.finalize();
    assert(server.frames.back() == "0\r\n\r\n" && !server.chunked());
  }
  std::cout << "PASS 10473-byte body, 11 writes, terminator\n";
  reset(false);
  {
    ValueResponseWriter writer;
    std::string value(1025, 'z');
    writer.write(reinterpret_cast<const uint8_t *>(value.data()), value.size());
    writer.flush();
    server.finalize();
    assert(writer.good() && !server.chunked() && server.calls == 2);
    assert(server.frames[0] + server.frames[1] == value);
  }
  std::cout << "PASS unchunked HTTP/1.0\n";
  for (bool chunked : {true, false}) {
    for (size_t limit : {0u, 1u, 1023u}) {
      reset(chunked);
      server.writeLimit = limit;
      ValueResponseWriter writer;
      std::string value(2048, 'z');
      writer.write(reinterpret_cast<const uint8_t *>(value.data()), value.size());
      assert(!writer.good() && !server.chunked() && !server.client().connected());
      assert(writer.write('a') == 0);
      writer.flush();
      server.finalize();
      assert(server.calls == 1);
    }
  }
  std::cout << "PASS zero and partial writes, no next chunk or terminator\n";
  reset();
  {
    uint8_t buffer[1031]{};
    assert(server.sendValuesChunk(buffer + 5, 0));
    assert(server.chunked() && server.calls == 0);
    assert(!server.sendValuesChunk(buffer + 5, 1025));
    assert(!server.chunked() && !server.client().connected() && server.calls == 0);
  }
  std::cout << "PASS empty and oversize frame\n";
  reset();
  {
    ValueResponseWriter writer;
    lowMemory = true;
    writer.write('x');
    writer.flush();
    assert(!writer.good() && server.calls == 0 && !server.client().connected());
  }
  reset();
  {
    ValueResponseWriter writer;
    server.client().stop();
    writer.write('x');
    writer.flush();
    assert(!writer.good() && server.calls == 0);
  }
  std::cout << "PASS existing memory and disconnect guards\n";
#else
  reset(false);
  ValueResponseWriter writer;
  std::string value(10473, 'x');
  writer.write(reinterpret_cast<const uint8_t *>(value.data()), value.size());
  writer.flush();
#ifdef ESP32
  assert(server.calls == 11);
#else
  assert(server.calls == 82);
#endif
  std::string body;
  for (const auto &frame : server.frames) body += frame;
  assert(writer.good() && body == value);
  std::cout << "PASS legacy writer buffer size and raw content\n";
#endif
  std::cout << "writer bytes on host=" << sizeof(ValueResponseWriter) << '\n';
}
'''
with TemporaryDirectory() as folder:
    for label, macros in (
        ('ESP32 SDK3', ['-DESP32', '-DESP_ARDUINO_VERSION_MAJOR=3']),
        ('ESP32 SDK2', ['-DESP32', '-DESP_ARDUINO_VERSION_MAJOR=2']),
        ('ESP8266', ['-DESP8266']),
    ):
        print(label, flush=True)
        binary = Path(folder) / 'http_values_chunk'
        run(['g++', '-std=c++11', '-Wall', '-Wextra', '-fsanitize=undefined', *macros,
             '-x', 'c++', '-', '-o', binary], text=True,
            input=host + web + common + writer + cases, check=True)
        run([binary], cwd=folder, timeout=10, check=True)
