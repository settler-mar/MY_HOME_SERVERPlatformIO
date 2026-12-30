"""Check fixed light output and compatibility with stored transport on both clock profiles."""
from pathlib import Path
from tempfile import TemporaryDirectory
import subprocess

from test_settings_storage import ROOT, base, host, part
from test_sensor_publication_settings import fixture

module = ROOT / 'src/module/bh1750.h'
page = ROOT / 'data/pages_base/bh1750.json'
source = host.split('#include "storage_status.h"')[0]
source += part(base / 'config_f.h', 'inline bool loadJsonFile', '\n#endif')
source += fixture
source += part(base / 'define.h', '#ifndef loadStr', '#ifndef loadIntMin')
source += part(base / 'define.h', '#ifndef sensor_test', '#ifndef add_log')
source += '''
int StringToInt(const String &s) { return atoi(s.c_str()); }
struct BH1750 {
  void setArrd(int) {}
  bool begin() { return true; }
  uint16_t readLightLevel() { return 42; }
};
'''
# std::string conversion only in host harness.
source += module.read_text().split('void BH1750Model_init()')[0].replace(
    'String(lux)', 'std::to_string(lux)')
source += r'''
int main() {
  const String path = "/config/bh1750-23.json";
  disk["/pages_base/bh1750.json"] = R"PAGE(%s)PAGE";
  disk[path] = R"({"mqtt":"m/custom/light","interval":3})";
  BH1750Model light("Light");
  DynamicJsonDocument response(2048), saved(2048);
  auto request = [&](Method verb, std::vector<std::pair<String,String>> fields, int status) {
    server.verb = verb; server.fields = fields;
    assert(light.config_http("/bh1750-23") && server.status == status);
    assert(!deserializeJson(response, server.body));
  };
  auto before = disk;
  request(HTTP_GET, {{"interval","5"},{"mqtt","m/other"}}, 200);
  assert(!response.containsKey("mqtt") && response["addr_out"]=="lbh1750-23");
  assert(response["local_name"]=="bh1750-23" && response["interval"]==3 && disk==before);
  request(HTTP_POST, {{"interval","5"},{"mqtt","m/other"}}, 400);
  assert(disk==before);
  request(HTTP_POST, {{"interval","5"},{"addr_out","lother"}}, 400);
  assert(disk==before);
  failOpen = true;
  request(HTTP_POST, {{"interval","5"}}, 200);
  assert(response["interval"]==3 && disk==before);
  failOpen = false;
  request(HTTP_POST, {{"interval","5"},{"addr_out","lbh1750-23"}}, 200);
  assert(response["interval"]==5 && response["addr_out"]=="lbh1750-23");
  assert(SignalStore::read(saved,disk[path]) && saved["mqtt"]=="m/custom/light" && saved["interval"]==5);
  DynamicJsonDocument metadata(2048);
  for (const String& route : std::vector<String>{"m/custom/light", "/home/bh1750-23", "", "lcustom", "n/custom", "ehost:path"}) {
    const String effective = route == "/home/bh1750-23" ? "" : route;
    disk[path] = "{\"mqtt\":\"" + route + "\",\"interval\":3}";
    BH1750Model device("Light");
    server.verb = HTTP_POST;
    server.fields = {{"interval","5"}};
    assert(device.config_http("/bh1750-23") && server.status == 200);
    assert(!deserializeJson(response,server.body) && response["addr_out"]=="lbh1750-23" && !response.containsKey("mqtt"));
    assert(SignalStore::read(saved,disk[path]) && saved["mqtt"]==effective && saved["interval"]==5);
    BH1750Model reloaded("Light");
    metadata.clear();
    reloaded.val(metadata);
    JsonObject port = metadata[0].as<JsonObject>();
    assert(port["code"]=="bh1750-23" && port["type"]=="in.analog" && port["units"]=="lux");
    if (effective.empty()) assert(!port.containsKey("mqtt"));
    else assert(port["mqtt"]==effective);
    published.clear();
    local.clear();
    t_sec += 100;
    assert(reloaded.sensor());
    assert((local==std::vector<String>{"bh1750-23"}));
    // The host stub records the pub_value call for an empty route.
    assert((published==std::vector<String>{effective}));
  }
  std::cout<<"PASS: fixed BH1750 signal, removed factory route, explicit routes preserved\n";
}
''' % page.read_text()

with TemporaryDirectory() as tmp:
    binary = Path(tmp) / 'test'
    for profile in ('didgi_clock', 'didgi_big_clock'):
        subprocess.run(['g++','-std=c++11','-I',base,'-I',
                        ROOT / '.pio/libdeps/didgi_clock/ArduinoJson/src',
                        '-include', ROOT / 'src/configs' / (profile + '.h'),
                        '-x','c++','-','-o',binary], input=source, text=True, check=True)
        subprocess.run([binary], cwd=tmp, check=True)
