"""Проверка защиты префиксов MQTT до команд и сохранения настроек."""
from pathlib import Path
from tempfile import TemporaryDirectory
import subprocess

from test_resender_dispatch import ROOT, part
from test_settings_storage import fixture
from test_storage import host

bus = ROOT / "src/module/my_485/http.h"
floor = ROOT / "src/module/floor_heating.h"
boiler = ROOT / "src/module/boiler_ctrl.h"
source = host.split("using Disk =")[0] + fixture.split("struct WS_DIDGI")[0]
source += part(ROOT / "src/base/convert.h", "bool parseByteField", "byte splitChannel")
source += part(boiler, "struct FloorBoilerManagerSourceConfig {", "struct FloorBoilerManagerConfig {")
source += '''
#define BOILER_CTRL_MAX_SOURCES 4
bool sourceRequest() {
  struct { FloorBoilerManagerSourceConfig sources[BOILER_CTRL_MAX_SOURCES]; } next;
'''
source += part(boiler, "    uint8_t name_i = 0,", "    next.source_count = name_i;").replace(
    ".startsWith(", ".starts_with(").replace("v.toInt()", "atoi(v.c_str())")
source += "  return false;\n}\n"
source += part(boiler, "struct FloorBoilerManagerConfig {", "  String enable_on_value;") + "};\n"
source += '''
struct Device { String mqtt_prefix = "old"; } device;
#define FLOOR_HEATING_MAX_ZONES 2
struct FloorHeatingConfig {
  String ha_mqtt_prefix = "old", pump_addr = "pump";
  byte zone_count = 0;
  struct { String valve_addr; } zones[FLOOR_HEATING_MAX_ZONES];
} cfg;
bool boilerRequest(const JsonDocument* raw = nullptr) {
  FloorBoilerManagerConfig cfg;
  cfg.out_enable_addr = "boiler";
'''
source += part(boiler, '  bool write = false;', '  if (server.hasArg("save_settings"))').replace(
    '.startsWith(', '.starts_with(').replace('.endsWith(', '.ends_with(')
source += '''
  FloorBoilerManagerConfig next = cfg;
  if (raw && raw->containsKey("out_enable_addr"))
    next.out_enable_addr = (*raw)["out_enable_addr"].as<String>();
  return !checkOutputs(next, raw);
}
bool busDetail() {
  auto *dev = &device;
'''
source += part(bus, "  bool seen_prefix", "  if (server.uri()")
source += "  return false;\n}\nbool registry() {\n"
source += part(bus, '  if (server.hasArg("mqtt_prefix")', '  DynamicJsonDocument root(8352)')
source += "  return false;\n}\nbool heating() {\n"
source += part(floor, "  bool seen_prefix", '  if (server.hasArg("export"))')
source += r'''
  return false;
}
void setDefaults(FloorHeatingConfig &tmp) { tmp.ha_mqtt_prefix = ""; }
void parseConfig(JsonDocument &root, FloorHeatingConfig &out) {
'''
source += part(ROOT / "src/base/define.h", "#ifndef loadStr", "#ifndef loadFloat")
source += part(floor, '  loadStr(out.pump_addr', '  if (root.containsKey("boiler_feedback_enabled"))')
source += '''
  out.zone_count = 0;
  for (JsonObject zone : root["zones"].as<JsonArray>()) {
    if (out.zone_count >= FLOOR_HEATING_MAX_ZONES) break;
    loadStr(out.zones[out.zone_count].valve_addr, "valve_addr", zone);
    out.zone_count++;
  }
'''
source += part(floor, '  loadStr(out.ha_mqtt_prefix', '  loadFloat(out.supply_min_c')
source += r'''
}
bool importConfig(String input) {
  DynamicJsonDocument incoming(512);
  assert(!deserializeJson(incoming, input));
'''
source += part(floor, "      FloorHeatingConfig tmp;\n      setDefaults(tmp);", "      String verr;")
source += r'''
  assert(tmp.ha_mqtt_prefix == "old");
  return false;
}
void check(bool (*validate)(), String key) {
  server.fields = {{"command","5"}};
  assert(!validate());
  server.fields.push_back({key,"old"});
  assert(!validate());
  server.fields.push_back({key,"old"});
  assert(validate() && server.status == 400);
  server.fields.pop_back();
  for (String prefix : {"","new"}) {
    server.status = 0;
    server.fields.back().second = prefix;
    assert(validate() && server.status == 400);
  }
  server.fields.back() = {key+"[]","old"};
  assert(validate() && server.status == 400);
}
int main() {
  assert(!importConfig("{}"));
  assert(!importConfig(R"({"ha_mqtt_prefix":"old"})"));
  assert(importConfig(R"({"ha_mqtt_prefix":"changed"})") && server.status == 400);
  assert(importConfig(R"({"ha_mqtt_prefix":null})") && server.status == 400);
  check(busDetail, "mqtt_prefix");
  check(heating, "ha_mqtt_prefix");
  server.fields = {{"command","1"},{"address","4"}};
  assert(!registry());
  server.fields.push_back({"device_mqtt_prefix[]","new"});
  assert(registry() && server.status == 400);
  server.fields = {{"cmd","open"},{"raw_json","{}"}};
  assert(heating() && server.status == 400);
  server.fields = {{"save_general","1"}};
  assert(heating());
  server.fields = {{"save_settings","1"}};
  assert(boilerRequest());
  server.verb = HTTP_POST;
  assert(!boilerRequest());
  server.fields.push_back({"save_sources","1"});
  assert(boilerRequest());
  server.fields.back() = {"out_enable_addr","other"};
  assert(boilerRequest());
  server.fields.back().second = "boiler";
  assert(!boilerRequest());
  server.fields = {{"raw_json","{}"}};
  DynamicJsonDocument raw(512);
  assert(!boilerRequest(&raw));
  raw["out_enable_addr"] = "other";
  assert(boilerRequest(&raw));
  cfg.zone_count = 2;
  cfg.zones[1].valve_addr = "second";
  server.fields = {{"save_zone","1"}};
  assert(heating());
  server.fields.push_back({"zone_index","1"});
  assert(!heating());
  server.fields.push_back({"cmd","open"});
  assert(heating());
  server.fields.back() = {"valve_addr","other"};
  assert(heating());
  server.fields.pop_back();
  server.fields.back().second = "2";
  assert(heating());
  assert(!importConfig(R"({"zones":[{},{}]})"));
  assert(importConfig(R"({"zones":[{}]})"));
  assert(importConfig(R"({"zones":[{},{},{}]})"));
  assert(importConfig(R"({"zones":[{},{"valve_addr":"other"}]})"));
  assert(importConfig(R"({"pump_addr":"other","zones":[{},{}]})"));
  server.fields = {{"save_sources","1"}};
  assert(sourceRequest());
  server.fields.push_back({"clear_sources","1"});
  assert(!sourceRequest());
  server.fields.back().second = "0";
  assert(sourceRequest());
  server.fields.pop_back();
  for (int row = 1; row <= 5; row++) {
    server.fields.insert(server.fields.end(), {
      {"source[]","Floor"},{"source_enabled[]","1"},{"source_enable_addr[]","lfloor"},
      {"source_supply_addr[]",""},{"source_load_addr[]",""},{"source_relative_addr[]",""},
      {"source_turbo_addr[]",""},{"source_quality_addr[]",""},{"source_stale_s[]","120"}});
    assert(sourceRequest() == (row > 4));
    server.fields.push_back({"clear_sources","1"});
    assert(sourceRequest());
    server.fields.pop_back();
    server.fields.pop_back();
    assert(sourceRequest());
    server.fields.push_back({"source_stale_s[]","120"});
  }
}
'''
with TemporaryDirectory() as tmp:
    binary = Path(tmp) / "prefix"
    subprocess.run(["g++", "-std=c++20", "-I", ROOT / ".pio/libdeps/industrial_panel_eth01/ArduinoJson/src",
                    "-x", "c++", "-", "-o", binary], input=source, text=True, check=True)
    subprocess.run([binary], cwd=tmp, check=True)
