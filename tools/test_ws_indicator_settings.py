"""Host regression of WS_INDICATOR settings with the actual atomic storage helper."""
import json
from pathlib import Path
from tempfile import TemporaryDirectory
import subprocess

from test_settings_storage import ROOT, base, host, part

module = ROOT / 'src/module/ws_indicator.h'
page = ROOT / 'data/pages_base/ws_indicator.json'

fixture = r'''
using byte = uint8_t;
#define MQTT_CLIENT
#define WS_INDICATOR_LESD 3
struct MqttTopicSet {
  std::vector<String> topics;
  void add(const SignalAddress& address) { topics.push_back(address.text()); }
};
struct BaseModule {
  String name, url;
  virtual void collectMqtt(MqttTopicSet&) {}
};
void to_debug(int, const char*, const char*) {}
int StringToInt(const String& value) { return atoi(value.c_str()); }
bool operator==(const String& text, const SignalAddress& address) { return address.matches(text); }
unsigned starts, redraws;
enum Method { HTTP_GET, HTTP_POST };
struct Request {
  Method verb = HTTP_GET;
  std::vector<std::pair<String,String>> fields;
  String body;
  int status = 0;
  Method method() { return verb; }
  int args() { return fields.size(); }
  String argName(int i) { return fields.at(i).first; }
  String arg(int i) { return fields.at(i).second; }
  bool hasArg(String name) {
    for (auto& f : fields) if (f.first == name) return true;
    return false;
  }
  void send(int code, const char*, String data) { status = code; body = data; }
} server;
'''

stubs = r'''
WS_INDICATOR::WS_INDICATOR(String _name) {
  name = _name;
  url = "ws-indication";
  load();
  for (byte i = 0; i < WS_INDICATOR_LESD; i++) color[i] = br[i] = 0;
}
void WS_INDICATOR::init() { starts++; }
void WS_INDICATOR::redraw() { redraws++; }
'''

checks = r'''
int main() {
  const String path = "/config/ws-indication.json";
  const String legacy = R"JSON({"color_addr":"m/old/color","addr_br":"lold.br"})JSON";
  disk[path] = legacy;
  WS_INDICATOR d;
  DynamicJsonDocument response(2048);
  auto get = [&] { server.verb = HTTP_GET; server.fields.clear(); };
  auto run = [&](WS_INDICATOR& device, int code) {
    server.status = 0;
    assert(device.config_http("/ws-indication") && server.status == code);
    assert(!deserializeJson(response, server.body));
  };
  auto current = [&](WS_INDICATOR& device, const String& color, const String& br) {
    get();
    run(device, 200);
    assert(response["color_addr"] == color && response["addr_br"] == br);
    MqttTopicSet set;
    device.collectMqtt(set);
    assert((set.topics == std::vector<String>{br, color}));
  };

  current(d, "m/old/color", "lold.br");
  assert(disk[path] == legacy && writes == 0);
  server.fields = {{"color_addr","m/ignored"},{"addr_br","lignored"}};
  run(d, 200); // GET with parameters is read-only.
  assert(disk[path] == legacy && writes == 0 && starts == 0 && redraws == 0);

  server.verb = HTTP_POST;
  server.fields = {{"color_addr","m/old/color"},{"addr_br","lold.br"}};
  run(d, 200); // A no-op must not migrate the legacy file alone.
  assert(disk[path] == legacy && writes == 0 && starts == 0 && redraws == 0);
  server.fields = {{"color_addr","m/new/color"},{"addr_br","m/new/br"}};
  run(d, 200);
  assert(starts == 1 && redraws == 1 && writes == 1);
  const auto packed = disk;
  run(d, 200);
  assert(disk == packed && writes == 1 && starts == 1 && redraws == 1);
  WS_INDICATOR reloaded;
  current(reloaded, "m/new/color", "m/new/br");

  server.verb = HTTP_POST;
  server.fields = {{"addr_br","lnew.br"}};
  run(d, 200); // Brightness-only update retains the color address.
  current(d, "m/new/color", "lnew.br");
  assert(starts == 2 && redraws == 2);
  server.verb = HTTP_POST;
  server.fields = {{"color_addr",""}};
  run(d, 200); // Explicit clear retains the brightness address.
  current(d, "", "lnew.br");
  assert(starts == 3 && redraws == 3);
  const auto before = disk;
  const unsigned count = writes;

  server.verb = HTTP_POST;
  server.fields = {{"color_addr","m/next"},{"color_addr","m/duplicate"}};
  run(d, 400);
  assert(disk == before && writes == count && starts == 3 && redraws == 3);
  server.fields = {{"addr_br", String("lzero\0suffix",12)}};
  run(d, 400);
  assert(disk == before && writes == count && starts == 3 && redraws == 3);
  server.fields = {{"addr_br", String(2048,'x')}};
  run(d, 500);
  assert(disk == before && writes == count && starts == 3 && redraws == 3);

  server.fields = {{"color_addr","m/failure"},{"addr_br","m/failure.br"}};
  failOpen = true;
  run(d, 500);
  failOpen = false;
  assert(disk == before && writes == count && starts == 3 && redraws == 3);
  current(d, "", "lnew.br");
  server.verb = HTTP_POST;
  server.fields = {{"addr_br","m/failure.br"}};
  full = true;
  run(d, 500);
  full = false;
  assert(disk == before && starts == 3 && redraws == 3);
  current(d, "", "lnew.br");

  // Recover a saved backup and keep it when a new primary is written.
  disk[path] = "!";
  disk[path + ".bak"] = legacy;
  WS_INDICATOR recovered;
  current(recovered, "m/old/color", "lold.br");
  server.verb = HTTP_POST;
  server.fields = {{"addr_br","m/recovered.br"}};
  run(recovered, 200);
  assert(disk[path + ".bak"] == legacy);
  WS_INDICATOR verified;
  current(verified, "m/old/color", "m/recovered.br");
  // Missing and obsolete factory addresses both leave the binding empty.
  disk[path] = R"JSON({"addr_br":"llegacy.br"})JSON";
  WS_INDICATOR partial;
  current(partial, "", "llegacy.br");
  disk.clear();
  WS_INDICATOR defaults;
  current(defaults, "", "");
  disk[path] = R"JSON({"color_addr":"m/ws_indicator/color","addr_br":"llegacy.br"})JSON";
  WS_INDICATOR factoryRoute;
  current(factoryRoute, "", "llegacy.br");

  auto blocked = [&](const String& primary, const String& backup) {
    disk.clear();
    if (!primary.empty()) disk[path] = primary;
    disk[path + ".bak"] = backup;
    const auto saved = disk;
    const unsigned savedWrites = writes, savedStarts = starts, savedRedraws = redraws;
    WS_INDICATOR invalid;
    get();
    run(invalid, 409);
    server.verb = HTTP_POST;
    server.fields = {{"color_addr","m/overwrite"},{"addr_br","lreplacement"}};
    run(invalid, 409);
    assert(disk == saved && writes == savedWrites && starts == savedStarts && redraws == savedRedraws);
    MqttTopicSet topics;
    invalid.collectMqtt(topics);
    assert(topics.topics.empty());
    DynamicJsonDocument values(2048);
    invalid.val(values);
    for (JsonObject port : values[0]["data"].as<JsonArray>()) {
      assert(!port.containsKey("mqtt") && port["val"] == 0);
    }
    // Neither default nor partially valid saved prefixes can trigger commands.
    invalid.dataIn("", "27", "m/ws_indicator/color", 0);
    invalid.dataIn("", "27", "m/ws_indicator/br", 0);
    invalid.dataIn("", "27", "m/old/color", 0);
    invalid.dataIn("", "27", "lold.br", 0);
    for (byte i = 0; i < 3; i++) invalid.loop();
    assert(redraws == savedRedraws);
    values.clear();
    invalid.val(values);
    for (JsonObject port : values[0]["data"].as<JsonArray>()) assert(port["val"] == 0);
    // The fixed local address does not depend on the invalid settings.
    invalid.dataIn("", "15", "lws-indication.color", 0);
    invalid.dataIn("", "42", "lws-indication.br", 0);
    for (byte i = 0; i < 3; i++) invalid.loop();
    assert(redraws == savedRedraws + 1);
    values.clear();
    invalid.val(values);
    assert(values[0]["data"][0]["val"] == 15);
    assert(values[0]["data"][WS_INDICATOR_LESD]["val"] == 42);
    assert(disk == saved && writes == savedWrites && starts == savedStarts);
  };
  blocked("!", "!");
  blocked("", "!");
  blocked("[]", legacy);
  blocked(R"JSON({"color_addr":7,"addr_br":"lold.br"})JSON", legacy);
  blocked(R"JSON({"color_addr":"m/old/color","addr_br":null})JSON", legacy);
  blocked(R"JSON({"color_addr":"m/old/color\u0000x","addr_br":"lold.br"})JSON", "!");
  blocked(R"JSON({"color_addr":"m/old/color","addr_br":"lold.br\u0000x"})JSON", "!");
  std::cout << "PASS: WS_INDICATOR both/partial/no-op/read-only/rollback/legacy/backup/topics/invalid settings\n";
}
'''

if __name__ == '__main__':
    schema = json.loads(page.read_text())
    assert [(field['name'], field['type']) for field in schema['data']] == [
        ('color_addr', 'addr_in'), ('addr_br', 'addr_in')]
    source = host.split('#include "storage_status.h"')[0]
    source += part(base / 'config_f.h', 'inline bool loadJsonFile', '\n#endif')
    source += part(base / 'define.h', '#ifndef loadStr', '#ifndef loadIntMin')
    source += fixture
    source += part(module, 'class WS_INDICATOR', 'WS_INDICATOR::WS_INDICATOR(')
    source += stubs
    source += part(module, 'void WS_INDICATOR::load()', 'void WS_INDICATOR::init()')
    source += part(module, 'void WS_INDICATOR::loop()', 'void WS_INDICATOR_Model_init()')
    source = source.replace('String(i)', 'std::to_string(i)')
    with TemporaryDirectory() as tmp:
        binary = Path(tmp) / 'test'
        subprocess.run(['g++', '-std=c++11', '-I', base, '-I',
                        ROOT / '.pio/libdeps/industrial_panel_eth01/ArduinoJson/src',
                        '-x', 'c++', '-', '-o', binary], input=source + checks, text=True, check=True)
        subprocess.run([binary], cwd=tmp, check=True)
