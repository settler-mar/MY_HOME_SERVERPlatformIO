"""Проверка числа сканирований LittleFS и JSON GET /status на ПК."""
import json
from pathlib import Path
from subprocess import run
import sys
from tempfile import TemporaryDirectory

ROOT = Path(__file__).resolve().parents[1]


HOST = r'''
#include <cassert>
#include <cstring>
#include <iostream>
#include <string>

#define F(text) text
#define FS_Name "LittleFS"
struct String : std::string {
  using std::string::string;
  using std::string::operator=;
  using std::string::operator+=;
  String &operator+=(size_t value) {
    std::string::operator+=(std::to_string(value));
    return *this;
  }
};

enum Scenario { NORMAL, EMPTY, ERROR_TOTAL, ERROR_USED };
Scenario scenario = NORMAL;
unsigned scans = 0;
using esp_err_t = int;
constexpr esp_err_t ESP_OK = 0;
esp_err_t esp_littlefs_info(const char *label, size_t *total, size_t *used) {
  assert(label && !strcmp(label, "spiffs"));
  ++scans;
  // При ошибке имитируем частично заполненный результат API.
  if (scenario == ERROR_TOTAL) {
    *total = 4096;
    return -1;
  }
  if (scenario == ERROR_USED) {
    *used = 123;
    return -1;
  }
  *total = 4096;
  *used = scenario == EMPTY ? 0 : 123;
  return ESP_OK;
}

struct FSInfo { size_t totalBytes, usedBytes; };
struct FileSystem {
  // Arduino ESP32 LittleFS.cpp:112–126: каждый метод вызывает info().
  size_t totalBytes() {
    size_t total, used;
    return esp_littlefs_info("spiffs", &total, &used) == ESP_OK ? total : 0;
  }
  size_t usedBytes() {
    size_t total, used;
    return esp_littlefs_info("spiffs", &total, &used) == ESP_OK ? used : 0;
  }
  bool info(FSInfo &result) {
    return esp_littlefs_info("spiffs", &result.totalBytes, &result.usedBytes) == ESP_OK;
  }
} FileFS;

struct Server {
  int status;
  std::string mime, body;
  void send(int code, const char *type, const String &value) {
    status = code; mime = type; body = value;
  }
} server;
'''


CASES = r'''
void check(Scenario value, const char *name) {
  scenario = value;
  scans = 0;
  server = Server();
  handleStatus();
  std::cout << name << '\t' << scans << '\t' << server.status << '\t'
            << server.mime << '\t' << server.body << '\n';
}
int main() {
  check(NORMAL, "success");
  check(EMPTY, "empty");
#ifdef ESP32
  check(ERROR_TOTAL, "error partial total");
  check(ERROR_USED, "error partial used");
#endif
}
'''


if __name__ == '__main__':
    source = Path(sys.argv[1]) if len(sys.argv) > 1 else ROOT / 'src/base/web_server.h'
    text = source.read_text()
    start = text.index('void handleStatus()')
    end = text.index('void handleFileList()', start)
    failed = False
    with TemporaryDirectory() as folder:
        binary = Path(folder) / 'http_fs_status'
        for platform in ('ESP32', 'ESP8266'):
            run(['g++', '-std=c++11', '-D' + platform, '-x', 'c++', '-', '-o', binary],
                text=True, input=HOST + text[start:end] + CASES, check=True)
            output = run([binary], cwd=folder, text=True, capture_output=True, check=True, timeout=10)
            for line in output.stdout.splitlines():
                name, scans, status, mime, body = line.split('\t', 4)
                expected = {'type': 'LittleFS', 'isOk': 'true',
                            'totalBytes': '0' if name.startswith('error') else '4096',
                            'usedBytes': '123' if name == 'success' else '0'}
                ok = scans == '1' and status == '200' and mime == 'application/json' and json.loads(body) == expected
                print('PASS' if ok else 'FAIL', platform, name, 'scans=' + scans, body)
                failed |= not ok
    # ESP8266: реальный отказ FS.info оставляет FSInfo неинициализированным.
    # Не моделируем неопределённые значения и не меняем прежнюю ветвь.
    sys.exit(1 if failed else 0)
