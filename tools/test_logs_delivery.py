"""Проверка записи и отправки журнала на ПК. HTTP и файлы работают в памяти."""
from pathlib import Path
from tempfile import TemporaryDirectory
import os
import subprocess

from test_resender_dispatch import ROOT, part

logs = ROOT / 'src/module/logs.h'
host = r'''
#include <ArduinoJson.h>
#include <cassert>
#include <climits>
#include <string>
#include <vector>
#include <memory>
#include <iostream>
#include <cstdlib>
using byte = uint8_t;
using boolean = bool;
struct String : std::string {
  using std::string::string;
  using std::string::operator=;
  String(const std::string &s): std::string(s) {}
  explicit String(int n): std::string(std::to_string(n)) {}
  bool operator==(const String &s) const { return compare(s) == 0; }
  bool operator==(const char *s) const { return compare(s) == 0; }
  void trim() {
    erase(0, find_first_not_of(" \t\r\n"));
    erase(find_last_not_of(" \t\r\n") + 1);
  }
  char charAt(size_t i) const { return at(i); }
};
#include "signal_address.h"
#define ESP32
#define MAX_LOGS_TASK 50
#define GS_LINE_IN_BATCH 2
#define HTTPC_FORCE_FOLLOW_REDIRECTS 1
struct BaseModule { String url = "logs", name = "LOGS"; };
void yield() {}
void to_debug(int, const String &) {}
int millis() { return 42; }
int esp_get_free_heap_size() { return 10000; }
struct { void println(String) {} } Serial;
String GetMacAddress() { return "mock"; }
bool wifiIsConnected = true;

struct {
  std::vector<String> urls;
  int failBegin = -1, failGet = -1, badReply = -1;
  String count = "0";
  bool reuse = false;
  bool begin(const String &url) {
    urls.push_back(url);
    return int(urls.size()) != failBegin;
  }
  void setReuse(bool on) { reuse = on; }
  void setFollowRedirects(int) {}
  void clearAllCookies() {}
  void end() {}
  int GET() { return int(urls.size()) == failGet ? 503 : 200; }
  String getString() {
    if (int(urls.size()) == badReply) return "error";
    if (urls.back().find("transaction_status") != String::npos) return count;
    return "ok";
  }
} http;

String contents;
String configDisk, backupDisk, pageDisk;
bool failSettingsSave = false, failSettingsLoad = false, preserveBackup = false;
int settingsWrites = 0;
bool failOpen = false, failRemove = false, failWrite = false;
int removes = 0;
struct File {
  bool valid;
  size_t pos = 0;
  size_t fileSize = 0;
  explicit File(bool ok = false, size_t length = 0): valid(ok), fileSize(length) {}
  operator bool() const { return valid; }
  bool available() const { return pos < contents.size(); }
  String readStringUntil(char c) {
    auto end = contents.find(c, pos);
    String s = contents.substr(pos, end - pos);
    pos = end == String::npos ? contents.size() : end + 1;
    return s;
  }
  void print(const String &s) { if (!failWrite) contents += s; }
  void print(int i) { print(String(i)); }
  int println() { print("\n"); return 1; }
  bool getWriteError() const { return failWrite; }
  void close() {}
  size_t size() const { return fileSize; }
  File openNextFile() { return File(false); }
};
struct {
  bool exists(String path) {
    if (path == "/config/logs.json") return !configDisk.empty();
    if (path == "/config/logs.json.bak") return !backupDisk.empty();
    return path == "/logs/logs.txt" && !contents.empty();
  }
  File open(String path) { assert(path == "/logs/"); return File(true); }
  File open(String path, String mode) {
    if (path == "/config/logs.json") return File(exists(path),configDisk.size());
    if (path == "/config/logs.json.bak") return File(exists(path),backupDisk.size());
    assert(path == "/logs/logs.txt");
    return File(!failOpen && (mode == "a" || exists(path)));
  }
  bool remove(String path) {
    assert(exists(path));
    ++removes;
    if (failRemove) return false;
    contents.clear();
    return true;
  }
} FileFS;
#define while_dir() while(false)
#define getEntry File file;
#define dir_name() ""
enum { StorageOther };
bool loadJsonFile(const String &path, JsonDocument &root, bool *recovered = nullptr) {
  if (path == "/pages_base/blank.json") return !deserializeJson(root,"{\"type\":\"form\",\"data\":[]}");
  assert(path == "/config/logs.json");
  if (failSettingsLoad) return false;
  if (!configDisk.empty() && !deserializeJson(root,configDisk.c_str())) {
    if (recovered) *recovered = false;
    return true;
  }
  if (!backupDisk.empty() && !deserializeJson(root,backupDisk.c_str())) {
    if (recovered) *recovered = true;
    return true;
  }
  return false;
}
bool saveJsonFileAtomic(const String &path, JsonDocument &root, int group = StorageOther, bool recovered = false) {
  if (failSettingsSave || root.overflowed()) return false;
  std::string output; serializeJson(root,output);
  if (path == "/pages/logs.json") { pageDisk = output; return true; }
  assert(path == "/config/logs.json");
  ++settingsWrites; preserveBackup = recovered;
  if (!recovered) backupDisk = configDisk;
  configDisk = output;
  return true;
}
#define tryLoad(name, path, json, size) DynamicJsonDocument json(size); if (!loadJsonFile(path,json)) return false; File configFile;
enum { HTTP_GET, HTTP_POST, HTTP_PUT };
struct {
  std::vector<std::pair<String,String>> fields;
  int verb = HTTP_GET, status = 0;
  String body;
  int method() { return verb; }
  int args() { return fields.size(); }
  String argName(int i) { return fields.at(i).first; }
  String arg(int i) { return fields.at(i).second; }
  String arg(const char *key) {
    for (auto &field : fields) if (field.first == key) return field.second;
    return "";
  }
  void send(int code, const String &, const String &text) { status = code; body = text; }
} server;
'''
host += part(logs, 'class LOGSModel', 'LOGSModel::LOGSModel()').replace('private:', 'public:')
host += 'LOGSModel::LOGSModel() {}\n'
host += part(ROOT / 'src/base/convert.h', 'bool parseByteField(', '// Старый интерфейс')
host += part(logs, 'boolean LOGSModel::configJson()', 'void LOGSModel::init()')
host += part(logs, 'String urlencode(', 'bool LOGSModel::config_http(')
host += part(logs, 'bool LOGSModel::config_http(', 'String LOGSModel::valStr()')
host += part(logs, 'void LOGSModel::save_log(', 'void LOGSModel_init()')
host += r'''
int main() {
  LOGSModel model;
  model.is_loading = 0;
  model.count_out = 1;
  model.logs_addr[0] = "lpanel.pressure";
  model.logs_time_type[0] = 1;
  model.log_send_gs[0] = 1;
  model.logs_save_type[0] = 1;
  model.logs_prev_val_is_set[0] = false;
  model.log_type[0] = 0;
  model.dataIn("mpanel.pressure", "9");
  model.dataIn("lpanel.Pressure", "9");
  assert(contents.empty());
  failOpen = true;
  model.dataIn("lpanel.pressure", "9");
  failOpen = false;
  failWrite = true;
  model.dataIn("lpanel.pressure", "9");
  failWrite = false;
  assert(!model.logs_prev_val_is_set[0] && contents.empty());
  model.dataIn("lpanel.pressure", "9");
  model.dataIn("lpanel.pressure", "9");
  model.log_type[0] = 1;
  model.dataIn("lpanel.pressure", "0");
  model.log_type[0] = 2;
  model.dataIn("lpanel.pressure.2", "1", "lpanel.pressure", 2);
  const String original = "42,\tlpanel.pressure,\t9\n42,\t0\n42,\tlpanel.pressure.2\n";
  assert(contents == original);

  auto rejected = [&] {
    assert(!model.sendLog());
    assert(contents == original && !removes && !http.reuse);
    http = {};
  };
  wifiIsConnected = false;
  rejected();
  wifiIsConnected = true;
  failOpen = true;
  rejected();
  failOpen = false;
  // Запрос состояния, две партии и подтверждение.
  for (int i = 1; i <= 4; ++i) {
    http.failBegin = i;
    rejected();
    http.failGet = i;
    rejected();
    if (i != 1) {
      http.badReply = i;
      rejected();
    }
  }
  http.count = "4";
  rejected();
  failRemove = true;
  assert(!model.sendLog() && removes == 1 && contents == original);
  assert(http.urls.size() == 4 && http.urls[0].find("transaction_status") != String::npos);
  assert(http.urls[1].find("&data=" + urlencode(original.substr(0, original.rfind("42,") - 1))) != String::npos);
  assert(http.urls[3].find("transaction_end&count=3") != String::npos);
  failRemove = false;
  http = {};
  http.count = " 2\r\n";
  assert(model.sendLog() && removes == 2 && contents.empty());
  assert(http.urls.size() == 3 && http.urls[1].find("&data=" + urlencode("42,\tlpanel.pressure.2")) != String::npos);
  assert(http.urls.back().find("transaction_end&count=3") != String::npos);
  assert(model.sendLog() && http.urls.size() == 3 && removes == 2);

  for (const char *bad : {"", "abc", "1x", "-1", "4294967296"}) {
    contents = original;
    removes = 0;
    http = {};
    http.count = bad;
    assert(!model.sendLog() && http.urls.size() == 1);
    assert(contents == original && !removes && !http.reuse);
  }

  // Generated form and old raw local codes. Do not change an old file on read.
  LOGSModel settings;
  assert(settings.configJson());
  DynamicJsonDocument reply(20000);
  assert(!deserializeJson(reply,pageDisk.c_str()) && reply["ports"] == true);
  auto row = reply["types"]["log_param"][0];
  assert(row["type"] == "signal" && row["direction"] == "in" && row["name"] == "@parent");
  int marker = 0, sources = 0;
  for (JsonObject field : reply["data"].as<JsonArray>()) {
    if (field["name"] == "local_addresses") { assert(field["type"] == "hidden"); marker++; }
    if (field["name"] == "time_addr" || field["name"] == "send_addr") {
      assert(field["type"] == "signal" && field["direction"] == "in"); sources++;
    }
  }
  assert(marker == 1 && sources == 2);
  configDisk = R"({"time_addr":"m/time","send_addr":"m/trigger","apps_script":"old","logs":[{"addr":"panel.pressure","val":"","file":"","time_type":1,"save_type":0,"type":0,"gs":0},{"addr":"light.event","val":"","file":"","time_type":1,"save_type":0,"type":0,"gs":0}]})";
  const String oldConfig = configDisk;
  assert(settings.load() && settings.count_out == 2);
  assert(settings.logs_addr[0] == "lpanel.pressure" && settings.logs_addr[1] == "llight.event");
  assert(settings.time_addr == "m/time" && settings.send_addr == "m/trigger");
  assert(configDisk == oldConfig && settingsWrites == 0);

  auto request = [&](int status, const char *uri = "/logs") {
    assert(settings.config_http(uri) && server.status == status);
    reply.clear();
    if (status == 200 && String(uri) == "/logs") assert(!deserializeJson(reply,server.body.c_str()));
  };
  auto headers = [&] {
    server.fields = {{"url","logs"},{"local_addresses","1"},{"time_addr","m/time"},
      {"send_addr","m/trigger"},{"apps_script","old"}};
  };
  auto addRow = [&](String addr, String gs = "0") {
    server.fields.push_back({"out[]",addr});
    server.fields.push_back({"out_val[]",""});
    server.fields.push_back({"out_time_type[]","1"});
    server.fields.push_back({"out_save_type[]","0"});
    server.fields.push_back({"out_file_name[]",""});
    server.fields.push_back({"out_type[]","0"});
    server.fields.push_back({"out_send_gs[]",gs});
  };
  headers();
  for (int i = 0; i <= MAX_LOGS_TASK; ++i) addRow("lbad");
  server.verb = HTTP_GET;
  request(200);
  assert(reply["local_addresses"] == 1 && reply["out"].size() == 2);
  assert(reply["out"][0] == "lpanel.pressure" && reply["out"][1] == "llight.event");
  assert(configDisk == oldConfig && settingsWrites == 0);
  http = {}; int beforeRemove = removes;
  request(405,"/logs/send_gs");
  assert(http.urls.empty() && removes == beforeRemove);

  // Channel and exact events enter the existing two dispatch paths.
  settings.is_loading = 0; contents.clear();
  settings.dataIn("lpanel.pressure.2","9","lpanel.pressure",2);
  settings.dataIn("lpanel.pressure.2","9");
  settings.dataIn("llight.event","on");
  settings.dataIn("light.event","not local");
  assert(contents == "42,\tlpanel.pressure.2,\t9\n42,\tllight.event,\ton\n");
  LOGSModel indexed;
  DynamicJsonDocument indexedConfig(1024);
  assert(!deserializeJson(indexedConfig,R"({"local_addresses":1,"logs":[{"addr":"lpanel.pressure","time_type":1},{"addr":"lpanel.pressure.2","time_type":1}]})"));
  assert(indexed.applySettings(indexedConfig,false) == 200);
  indexed.is_loading = 0; contents.clear();
  indexed.dataIn("lpanel.pressure.2","9","lpanel.pressure",2);
  indexed.dataIn("lpanel.pressure.2","9");
  indexed.dataIn("lother.2","9","lother",2);
  indexed.dataIn("lother.2","9");
  assert(contents == "42,\tlpanel.pressure.2,\t9\n42,\tlpanel.pressure.2,\t9\n");

  server.verb = HTTP_POST;
  headers(); addRow("lpanel.pressure"); addRow("llight.event");
  server.fields.erase(server.fields.begin()+1); request(409);
  assert(settingsWrites == 0 && configDisk == oldConfig);
  headers(); addRow("lpanel.pressure"); server.fields.pop_back(); request(400);
  headers(); addRow("lpanel.pressure","2"); request(400);
  headers(); addRow("lpanel.pressure"); server.fields[1].second = "2"; request(409);
  headers(); addRow("m/invalid-log-source"); request(400);
  headers(); addRow("lpanel.pressure"); server.fields.push_back({"time_addr","lother"}); request(400);
  assert(settingsWrites == 0 && configDisk == oldConfig && settings.count_out == 2);

  headers(); addRow("lpanel.pressure"); addRow("llight.event");
  request(200);
  assert(settingsWrites == 1 && reply["msg"] == "Data updated." && settings.logs_prev_val_is_set[0]);
  String savedConfig = configDisk;
  LOGSModel reload;
  assert(reload.load() && reload.logs_addr[0] == "lpanel.pressure" && reload.logs_addr[1] == "llight.event");
  assert(configDisk == savedConfig && settingsWrites == 1);
  headers(); addRow("lother"); failSettingsSave = true; request(500);
  assert(settings.count_out == 2 && settings.logs_addr[0] == "lpanel.pressure" && configDisk == savedConfig);
  assert(settings.logs_prev_val_is_set[0] && settingsWrites == 1);
  failSettingsSave = false;

  headers();
  for (int i = 0; i < MAX_LOGS_TASK; ++i) addRow("llog.channel." + String(i));
  assert(server.args() > 255);
  request(200);
  assert(settings.count_out == MAX_LOGS_TASK && reply["out"].size() == MAX_LOGS_TASK);
  assert(settings.logs_addr[MAX_LOGS_TASK - 1] == "llog.channel.49");
  LOGSModel full;
  assert(full.load() && full.count_out == MAX_LOGS_TASK);
  savedConfig = configDisk; int beforeWrite = settingsWrites;
  addRow("loverflow"); request(400);
  assert(settings.count_out == MAX_LOGS_TASK && configDisk == savedConfig && settingsWrites == beforeWrite);
  headers(); request(200);
  assert(settings.count_out == 0 && reply["out"].size() == 0 && settings.logs_addr[49].empty());

  // Corrupt or unreadable settings cannot be replaced by a default response.
  const String emptySaved = configDisk;
  failSettingsLoad = true;
  assert(!settings.load() && settings.settingsInvalid);
  beforeWrite = settingsWrites; request(409);
  assert(configDisk == emptySaved && settingsWrites == beforeWrite);
  failSettingsLoad = false;
  configDisk = "invalid"; backupDisk = "";
  assert(!settings.load() && settings.settingsInvalid);
  beforeWrite = settingsWrites; request(409);
  assert(configDisk == "invalid" && settingsWrites == beforeWrite);
  backupDisk = savedConfig;
  assert(settings.load() && settings.recovered && settings.count_out == MAX_LOGS_TASK);
  headers(); request(200);
  assert(preserveBackup && backupDisk == savedConfig && !settings.recovered);
  if (getenv("MYHOME_PRINT_LOGS_SCHEMA")) std::cout << pageDisk << '\n';
}
'''

if __name__ == '__main__':
    with TemporaryDirectory(dir=ROOT / '.pio') as temp:
        exe = Path(temp) / 'logs'
        subprocess.run(['g++', '-std=c++11', '-I', ROOT / 'src/base', '-I',
                        ROOT / '.pio/libdeps/industrial_panel_eth01/ArduinoJson/src',
                        '-x', 'c++', '-', '-o', exe], input=host, text=True,
                       env=dict(os.environ, TMPDIR=temp), check=True)
        subprocess.run([exe], cwd=temp, check=True, timeout=10)
    print('Пройдено. Форматы журнала, доставка, миграция адресов, HTTP, 0/50/51 строк, атомарное сохранение и восстановление.')
