"""Проверка фактических портов JBD, кадров и публикаций без оборудования."""
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory

ROOT = Path(__file__).resolve().parents[1]
SOURCE = ROOT / "src/module/JBD_BMS_.h"
JSON = ROOT / ".pio/libdeps/industrial_panel_eth01/ArduinoJson/src"

HOST = r'''
#include <ArduinoJson.h>
#include <algorithm>
#include <cassert>
#include <iostream>
#include <map>
#include <set>
#include <string>
#include <vector>
using String = std::string;
using byte = uint8_t;
using boolean = bool;
using std::min;
#include "signal_address.h"
#include "address_storage.h"

String asString() { return {}; }
template<class T> String asString(T n) { return std::to_string(n); }
#define String(...) asString(__VA_ARGS__)

using Event = std::pair<String, String>;
std::vector<Event> local, routes;
template<class T> void ModelSetLocalStart(const String &code, T value) { local.emplace_back(code, asString(value)); }
void ModelSetLocalStart(const String &code, const std::string &value) { local.emplace_back(code, value); }
template<class T> void pub_value(const String &code, T value) { routes.emplace_back(code, asString(value)); }
void pub_value(const String &code, const std::string &value) { routes.emplace_back(code, value); }
void to_debug(int, const char *) {}
void delay(unsigned) {}

struct BaseModule {
  String name = "JBD_BMS", url = "jdbbms";
};
struct FakeSerial {
  std::vector<byte> bytes;
  size_t pos = 0;
  void write(const byte*, size_t) {}
  void flush() {}
  size_t available() { return bytes.size() - pos; }
  size_t readBytes(byte *dst, size_t n) {
    n = std::min(n, available());
    for (size_t i = 0; i < n; ++i) dst[i] = bytes[pos++];
    return n;
  }
  void load(const std::vector<byte> &data) { bytes = data; pos = 0; }
} JBD_BMS;
'''

CASES = r'''
JBD_BMSModel::JBD_BMSModel() {}

std::vector<byte> frame(byte command, const std::vector<byte> &data) {
  std::vector<byte> result{JBD_PKT_START, command, 0, byte(data.size())};
  result.insert(result.end(), data.begin(), data.end());
  uint16_t crc = 0;
  for (size_t i = 2; i < result.size(); ++i) crc -= result[i];
  result.push_back(byte(crc >> 8));
  result.push_back(byte(crc));
  result.push_back(JBD_PKT_END);
  return result;
}

void word(std::vector<byte> &data, size_t offset, unsigned value) {
  data[offset] = value >> 8;
  data[offset + 1] = value;
}

int main() {
  JBD_BMSModel model;
  assert(model.out_addr.empty() && model.changer_addr.empty());
  model.out_addr = "m/bms/metrics";
  model.changer_addr = "m/bms/changer";
  model.pwr_addr = "ltest.power";
  std::vector<byte> hw(35), cells(32);
  word(hw, 0, 5200); word(hw, 2, 50); word(hw, 4, 1200); word(hw, 6, 1500);
  word(hw, 8, 11); word(hw, 10, 0x2c7c); word(hw, 14, 3); word(hw, 16, 1);
  hw[18] = 0x12; hw[19] = 80; hw[20] = 3; hw[21] = 16; hw[22] = 6;
  for (unsigned i = 0; i < 6; ++i) word(hw, 23 + 2 * i, 2931 + i);
  for (unsigned i = 0; i < 16; ++i) word(cells, 2 * i, 3000 + i);
  auto hwFrame = frame(JBD_CMD_HWINFO, hw), cellFrame = frame(JBD_CMD_CELLINFO, cells);
  JBD_BMS.load(hwFrame); model.get_hwinfo();
  JBD_BMS.load(cellFrame); model.get_cellinfo();
  assert(model.cell_count == 16 && model.temperature_sensors == 6);
  assert(local.size() == 42 && routes.size() == local.size());

  DynamicJsonDocument doc(16384);
  model.val(doc);
  assert(!doc.overflowed());
  std::map<String, String> known;
  std::set<uint32_t> ids;
  JsonArray rows = doc[0]["data"];
  assert(rows.size() == 45);
  for (JsonObject field : rows) {
    String code = field["code"].as<String>();
    auto id = LocalAddress::parseAddress(code.c_str(), true);
    char text[40];
    if (!id || (id >> 26) != 31 || ids.count(id)) std::cerr << code << " -> " << id << "\n";
    assert(id && id >> 26 == 31 && ids.insert(id).second);
    assert(LocalAddress::parseAddress(code.c_str(), false) == id);
    assert(LocalAddress::addressToCode(id, text, sizeof text) && code == text);
    known.emplace(code, field["val"].as<String>());
    SignalAddress address("l" + code);
    assert(address.localId() == id && !address.packedSize());
    String original = "{\"addr\":\"l" + code + "\"}", packed, decoded;
    assert(SignalStore::encode(original, packed));
    assert(packed == "{\"addr\":[-701," + String(id) + "]}");
    assert(SignalStore::decode(packed, decoded) && original == decoded);
    if (code == "jdbbms.changer") {
      assert(field["type"] == "out.digital" && field["mqtt"] == "m/bms/changer");
    } else {
      assert(field["type"] != "out.digital");
      if (code != "jdbbms.power_state" && code != "jdbbms.changer_state")
        assert(field["mqtt"] == "m/bms/metrics" + code.substr(6));
    }
  }
  for (size_t i = 0; i < local.size(); ++i) {
    assert(known.at(local[i].first) == local[i].second);
    assert(routes[i].first == "m/bms/metrics" + local[i].first.substr(6));
    assert(routes[i].second == local[i].second);
  }
  for (const auto bad : {"jdbbms.cell_0","jdbbms.cell_17","jdbbms.cell_01","jdbbms.cell_1x",
                         "jdbbms.t_0","jdbbms.t_7","jdbbms.t_01","jdbbms.count","jdbbms.level","jdbbms.need_change"})
    assert(!LocalAddress::parseAddress(bad, true));
  char text[40];
  for (auto bad : {LocalAddress::makeAddress(31,0,1,1,2),LocalAddress::makeAddress(31,1,0,1,2),
                   LocalAddress::makeAddress(31,0,0,17,2),LocalAddress::makeAddress(31,0,0,7,8)})
    assert(!LocalAddress::addressToCode(bad, text, sizeof text));

  local.clear(); routes.clear();
  JBD_BMS.load(hwFrame); model.get_hwinfo();
  JBD_BMS.load(cellFrame); model.get_cellinfo();
  assert(local.empty() && routes.empty());
  model.out_addr = "ljdbbms";
  word(cells, 0, 3456);
  JBD_BMS.load(frame(JBD_CMD_CELLINFO, cells)); model.get_cellinfo();
  assert(local.size() == 1 && local[0].first == "jdbbms.cell_1" && routes.empty());
  doc.clear(); model.val(doc);
  for (JsonObject field : doc[0]["data"].as<JsonArray>())
    if (field["code"] != "jdbbms.changer") assert(!field.containsKey("mqtt"));

  // Число ячеек не увеличивает размер массива, неправильный кадр не меняет значения.
  local.clear();
  hw[21] = 17;
  JBD_BMS.load(frame(JBD_CMD_HWINFO, hw)); model.get_hwinfo();
  assert(model.cell_count == 16 && local.empty());
  JBD_BMS.load(frame(JBD_CMD_HWINFO, std::vector<byte>(22))); model.get_hwinfo();
  assert(model.cell_count == 16 && local.empty());
  JBD_BMS.load(frame(JBD_CMD_CELLINFO, std::vector<byte>(31))); model.get_cellinfo();
  assert(local.empty());
  JBD_BMS.load(frame(JBD_CMD_CELLINFO, std::vector<byte>(64))); model.get_cellinfo();
  assert(local.empty());
  auto badCrc = cellFrame; badCrc[4] ^= 1;
  JBD_BMS.load(badCrc); model.get_cellinfo();
  assert(local.empty());
  auto badSize = cellFrame; badSize[3] = 30;
  JBD_BMS.load(badSize); model.get_cellinfo();
  assert(local.empty());
}
'''

def section(source, start, end):
    return source[source.index(start):source.index(end, source.index(start))]

if __name__ == "__main__":
    source = SOURCE.read_text()
    declaration = section(source, "#define JBM_CHANGER_TIMER", "JBD_BMSModel::JBD_BMSModel()")
    declaration = declaration.replace("private:", "public:", 1)
    poll = section(source, "void JBD_BMSModel::send_command", "bool JBD_BMSModel::write_register")
    poll += section(source, "bool JBD_BMSModel::get_data", "void JBD_BMSModel::get_hwver")
    catalogue = section(source, "void JBD_BMSModel::val(", "void JBD_BMSModel::dataIn")
    with TemporaryDirectory() as directory:
        executable = Path(directory) / "jbd"
        subprocess.run(["g++", "-std=c++11", "-I", JSON, "-I", ROOT / "src/base",
                        "-x", "c++", "-", "-o", executable],
                       input=HOST + declaration + poll + catalogue + CASES, text=True, check=True)
        subprocess.run([executable], cwd=directory, check=True)
    print("JBD ports OK")
