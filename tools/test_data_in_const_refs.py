"""Проверка неизменности входов dataIn. Команды RS-485 заменены заглушками."""
from pathlib import Path
from subprocess import run
from tempfile import TemporaryDirectory

ROOT = Path(__file__).resolve().parents[1]


def section(file, start, stop):
    text = (ROOT / file).read_text()
    pos = text.index(start)
    return text[pos:text.index(stop, pos)]


HOST = r'''
#include <cassert>
#include <cctype>
#include <cstdlib>
#include <cstdint>
#include <string>
#include <vector>
#include <utility>
using byte = uint8_t;
struct String : std::string {
  using std::string::string;
  using std::string::operator=;
  static unsigned trims;
  String(const std::string &s) : std::string(s) {}
  explicit String(int n) : std::string(std::to_string(n)) {}
  void trim() {
    ++trims;
    auto begin = find_first_not_of(" \t\r\n");
    if (begin == npos) { clear(); return; }
    erase(find_last_not_of(" \t\r\n") + 1);
    erase(0, begin);
  }
  void toUpperCase() { for (char &c : *this) c = char(toupper((unsigned char)c)); }
  int indexOf(const char *s) const { return int(find(s)); }
  String substring(size_t first, size_t last = npos) const { return substr(first, last-first); }
  void replace(const char *from, const char *to) {
    size_t at = 0;
    while ((at = find(from, at)) != npos) {
      std::string::replace(at, std::string(from).size(), to);
      at += std::string(to).size();
    }
  }
};
unsigned String::trims;
uint32_t millis() { return 123; }
void to_debug(int, const char *, const String &) {}
long StringToInt(const String &v) { return atol(v.c_str()); }
#define MY_485_NT18B07
constexpr int RS485_DEVICE_RELAY = 1, RS485_DEVICE_CURTAIN = 2, NT18B07_REQUEST_NONE = 0;
struct RS485Device {
  RS485Device *next = nullptr;
  uint8_t device_type = 0, address = 0, relay_channel_count = 1, relay_output_mask = 0, position = 20;
  String mqtt_prefix;
  uint32_t curtain_button_since[3]{};
};
struct MY_485_Model {
  RS485Device *devices = nullptr;
  String url = "my_485", action;
  int publishing_state = -1, nt18b07_request = 0, mode = 0;
  int commands = 0, publications = 0, target = -1;
  int localNumber(RS485Device *d) { return d->address; }
  bool parseUInt(const String &, int, int, int &);
  void dataIn(const String &, const String &);
  bool queueCurtainCommand(uint8_t, const String &cmd, int position = -1) {
    ++commands; action = cmd; target = position; return true;
  }
  void relayStartWrite(uint8_t, uint8_t, bool state) { ++commands; action = state ? "ON" : "OFF"; }
  void publishControlState(uint8_t, uint8_t, const String &, const String &) { ++publications; }
  int curtainPosition(RS485Device *, uint8_t p) { return p; }
};
constexpr unsigned T_PERIOD = 10;
struct WS_DIDGI {
  String url = "ws", addr_color = "mcolor", addr_br = "mbr", addr_dot = "mdot", addr_val = "mtxt", msg_addr = "mmsg";
  String value, msg;
  byte br = 0, dot = 0;
  unsigned save_timer = 0, msg_timer = 0, msg_time = 1;
  std::vector<std::pair<int,int>> colors;
  void dataIn(const String &, const String &);
  void setColor(int j, int value = 0) { colors.emplace_back(j, value); }
  void redraw() {}
  void dotUpdate() {}
  void setColorPixel(int, int) {}
};
'''

CASES = r'''
int main() {
  RS485Device relay, curtain;
  relay.device_type = RS485_DEVICE_RELAY; relay.address = 3; relay.mqtt_prefix = "relay";
  curtain.device_type = RS485_DEVICE_CURTAIN; curtain.address = 2; curtain.mqtt_prefix = "curtain";
  relay.next = &curtain;
  MY_485_Model bus; bus.devices = &relay;
  const String pulse = " 1 ";
  bus.dataIn("lcounter-35.rate", pulse);
  assert(bus.commands == 0 && String::trims == 0);
  bus.dataIn("lmy_485.dev2.open", pulse);
  assert(bus.commands == 1 && bus.action == "OPEN" && pulse == " 1 ");
  const String stop = " stop ";
  bus.dataIn("mcurtain/set", stop);
  assert(bus.commands == 2 && bus.action == "STOP" && stop == " stop ");
  const String position = " 55 ";
  bus.dataIn("mcurtain/set_position", position);
  assert(bus.commands == 3 && bus.action == "SET_POS" && bus.target == 55 && position == " 55 ");
  bus.dataIn("lmy_485.dev2.position", "bad");
  assert(bus.commands == 3 && bus.publications == 1);
  bus.dataIn("lmy_485.dev3.output1", pulse);
  assert(bus.commands == 4 && bus.action == "ON" && pulse == " 1 ");
  const String off = " 0 ";
  bus.dataIn("mrelay/output/1", off);
  assert(bus.commands == 5 && bus.action == "OFF" && off == " 0 ");

  WS_DIDGI display;
  const String colors = "10|20|30";
  display.dataIn("mcolor", colors);
  assert((display.colors == std::vector<std::pair<int,int>>{{0,10},{1,20},{2,30}}));
  assert(colors == "10|20|30");
  const String digits = "1:2.3,4";
  display.dataIn("mtxt", digits);
  assert(display.value == "1234" && digits == "1:2.3,4");
  display.dataIn("mmsg", digits);
  assert(display.msg == "1234" && digits == "1:2.3,4");
}
'''

if __name__ == '__main__':
    source = HOST + section('src/module/my_485.h', 'bool MY_485_Model::parseUInt(', 'bool MY_485_Model::parseFloatStrict(')
    source += section('src/module/my_485/protocol.h', 'void MY_485_Model::dataIn(', '// --------------------------- Разбор ответов slave')
    source += section('src/module/ws_didgi.h', 'void WS_DIDGI::dataIn(const String &addr, const String &val) {', 'void WS_DIDGI_Model_init(')
    with TemporaryDirectory() as tmp:
        binary = Path(tmp) / 'data_in'
        run(['g++', '-std=c++11', '-x', 'c++', '-', '-o', binary], input=source + CASES, text=True, check=True)
        run([binary], check=True)
    print('MY485 and WS_DIDGI const input passed')
