"""Exercise the real MY_HOME WebServer subclass on a fake SDK transport."""
from pathlib import Path
from subprocess import run
from tempfile import TemporaryDirectory
import sys
from test_http_waiting_clients import HOST

ROOT = Path(__file__).resolve().parents[1]
source = Path(sys.argv[1]) if len(sys.argv) > 1 else ROOT / 'src/base/web_server.h'
text = source.read_text()
start = text.index('class MyHomeWebServer : public WebServer {')
end = text.index('\nMyHomeWebServer server(', start)
# Measure modeled transport calls and wait time, not live ESP latency.
cases = r'''
int main() {
  int failures = 0;
  auto check = [&](const char *name, bool ok) {
    std::cout << (ok ? "PASS " : "FAIL ") << name << '\n';
    failures += !ok;
  };
  for (bool writable : {true, false}) {
    MyHomeWebServer server(80);
    server.writable = writable;
    check("RAM empty", server.writeRam("", 0) == 0 && server.calls == 0);
    check("flash empty", server.writeFlash("", 0) == 0 && server.calls == 0);
    check("zero length no select or wait", server.selects == 0 && server.wait_ms == 0);
    std::cout << "modeled select count=" << server.selects << " wait_ms=" << server.wait_ms << '\n';
  }
  MyHomeWebServer server(80);
  check("RAM nonempty unchanged", server.writeRam("abc", 3) == 3 && server.calls == 1);
  check("flash nonempty unchanged", server.writeFlash("abc", 3) == 3 && server.calls == 2);
  return failures != 0;
}
'''
with TemporaryDirectory() as folder:
    binary = Path(folder) / 'http_empty_write'
    run(['g++', '-std=c++11', '-x', 'c++', '-', '-o', binary],
        text=True, input=HOST + text[start:end] + cases, check=True)
    run([binary], cwd=folder, timeout=10, check=True)
