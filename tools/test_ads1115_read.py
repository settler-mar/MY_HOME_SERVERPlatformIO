"""Check actual ADS1115 read and publication code with a scripted I2C device."""
from pathlib import Path
from tempfile import TemporaryDirectory
import subprocess

ROOT = Path(__file__).resolve().parents[1]
MODULE = (ROOT / 'src/module/ads1115.h').read_text()
DRIVER = (ROOT / 'lib/ADS1X15/Adafruit_ADS1015.h').read_text()
CONSTANTS = ''.join(line.strip() + '\n' for line in DRIVER.splitlines()
                    if line.strip().startswith('#define ADS1X15_REG_'))

HOST = r'''
#include <ArduinoJson.h>
#include <cassert>
#include <cmath>
#include <cstdint>
#include <string>
#include <vector>
using byte = uint8_t;
using boolean = bool;
struct String : std::string {
  using std::string::string;
  using std::string::operator=;
  String(const std::string &s) : std::string(s) {}
  String(int n) : std::string(std::to_string(n)) {}
  String(unsigned n) : std::string(std::to_string(n)) {}
  String(float n) : std::string(std::to_string(n)) {}
  String(float n, byte) : std::string(std::to_string(n)) {}
};
static uint32_t now = 60000;
uint32_t millis() { return now; }
void delay(int) { ++now; }
void to_debug(int, const char *, const String &) {}
String PrintBytes(byte) { return "48"; }
#define sensor_test(x) ((void)0)
struct MockWire {
  std::vector<byte> tx;
  std::vector<int> channels;
  unsigned pos = 0;
  uint16_t value = 0;
  int channel = 0, fail_channel = -1, short_channel = -1;
  int busy = 0, busy_reads = 0;
  bool present = true;
  void beginTransmission(byte) { tx.clear(); }
  void write(byte v) { tx.push_back(v); }
  int endTransmission(bool = true) {
    if (!present) return 2;
    if (tx.size() == 3) {
      uint16_t config = (uint16_t(tx[1]) << 8) | tx[2];
      channel = ((config >> 12) & 7) - 4;
      assert(channel >= 0 && channel < 4);
      channels.push_back(channel);
      assert((config & 0x8183) == 0x8183);
      busy_reads = busy;
      if (channel == fail_channel) return 2;
    }
    return 0;
  }
  int requestFrom(byte, byte count) {
    assert(count == 2 && tx.size() == 1);
    pos = 0;
    if (channel == short_channel) return 1;
    if (tx[0] == 1) value = (busy_reads-- > 0) ? 0 : 0x8000;
    else value = uint16_t(channel == 2 ? -123 : 100 + channel);
    return 2;
  }
  int read() { return pos++ ? value & 255 : value >> 8; }
} Wire;
struct MockADS { unsigned getGain() { return 0; } unsigned getSPS() { return 0x0080; } float voltsPerBit() { return 0.0001875f; } };
struct SignalAddress {
  enum class Route { Unknown, Local, Module, Mqtt, Narodmon };
  String s;
  String text() const { return s; }
  String operator+(const char *suffix) const { return s + suffix; }
  Route route() const {
    if (s.empty()) return Route::Unknown;
    switch (s[0]) { case 'l': return Route::Local; case 'e': return Route::Module; case 'm': return Route::Mqtt; case 'n': return Route::Narodmon; default: return Route::Unknown; }
  }
};
static std::vector<String> local, external;
void ModelSetLocalStart(String s, float) { local.push_back(s); }
void ModelSetLocalStart(String s, String) { local.push_back(s); }
void pub_value(String addr, String) { external.push_back(addr); }
void pub_value(const SignalAddress &addr, byte i, String) {
  auto route = addr.route();
  if (route != SignalAddress::Route::Unknown) {
    char separator = (route == SignalAddress::Route::Local || route == SignalAddress::Route::Module) ? '.' : '/';
    external.push_back(addr.text() + separator + String(i));
  }
}
struct ADS1115Model {
  bool detect(), readRegister(byte, uint16_t &), readChannel(byte, int16_t &), sensor();
  void loop(), val(JsonDocument &);
  bool detected=false, detect_initialized=false, has_sample=false, spike_running=false, adc_continuous=false;
  int interval=3, spike_channel=-1, spike_size=0, mode=1, spike_count=0, spike_last_mv=0;
  byte i2c_addr=0x48;
  uint32_t prev_detect=0, voltage_window_started=0, spike_started=0;
  int spike_delta_adc=0;
  bool spike_pending=false;
  int16_t voltage_min=32767, voltage_max=-32768;
  int16_t adc_raw[4]={}, last_voltage_min=32767, last_voltage_max=-32768;
  float level[4]={}, a=2.1, b=0.8, c=6.53, r_bals=4700, r_nom=10000;
  bool active=true;
  MockADS ads;
  SignalAddress mqtt;
  String url="ads1115-48", name="ADC";
};
'''
CASES = r'''
int main() {
  ADS1115Model adc;
  DynamicJsonDocument doc(4096);
  adc.val(doc);
  assert(doc[0]["data"].size() == 8);
  for (JsonObject row : doc[0]["data"].as<JsonArray>()) assert(!row.containsKey("val") && !row.containsKey("mqtt"));
  Wire.present=false;
  assert(!adc.sensor() && local.empty());
  now+=60000; Wire.present=true; Wire.busy=7;
  assert(adc.sensor() && adc.has_sample && local.size()==8 && external.empty());
  assert((Wire.channels==std::vector<int>{0,1,2,3}));
  assert(adc.adc_raw[2]==-123 && std::abs(adc.level[0]-0.01875f)<0.00001f);
  doc.clear(); adc.val(doc);
  for (int i=0;i<4;++i) {
    auto raw=doc[0]["data"][i*2].as<JsonObject>();
    auto volt=doc[0]["data"][i*2+1].as<JsonObject>();
    assert(raw["code"]==String("ads1115-48.adc.")+String(i));
    assert(volt["code"]==String("ads1115-48.")+String(i));
    assert(raw.containsKey("val") && volt.containsKey("val") && !raw.containsKey("mqtt") && !volt.containsKey("mqtt"));
  }
  adc.mqtt.s="mcustom/adc"; doc.clear(); adc.val(doc);
  assert(!doc[0]["data"][0].containsKey("mqtt"));
  assert(doc[0]["data"][1]["mqtt"]=="mcustom/adc/0");
  adc.mqtt.s="lcustom"; doc.clear(); adc.val(doc);
  assert(doc[0]["data"][1]["mqtt"]=="lcustom.0");
  adc.mqtt.s=""; local.clear(); Wire.channels.clear(); Wire.fail_channel=2;
  assert(!adc.sensor() && !adc.detected && !adc.has_sample && local.empty());
  assert((Wire.channels==std::vector<int>{0,1,2}));
  now+=60000; Wire.fail_channel=-1; Wire.short_channel=1;
  assert(!adc.sensor() && local.empty());
  now+=60000; Wire.short_channel=-1; Wire.busy=100;
  uint32_t before=now;
  assert(!adc.sensor() && now-before==25 && local.empty());
  now=UINT32_MAX-10; Wire.busy=100; adc.detected=true;
  before=now; assert(!adc.sensor() && now-before==25 && local.empty());
  now+=60000; Wire.busy=7; Wire.channels.clear(); adc.spike_channel=2;
  adc.spike_running=true; adc.spike_size=2; adc.adc_continuous=true; adc.adc_raw[2]=876;
  assert(adc.sensor() && adc.adc_raw[2]==876 && local.size()==8);
  assert((Wire.channels==std::vector<int>{0,0,1,3}));

  // Exercise the production timed detector loop and compare its routes to val().
  struct RouteCase { const char *address; const char *prefix; bool active; };
  const RouteCase routes[] = {
    {"lcustom", "lcustom.", true},
    {"eother:custom", "eother:custom.", true},
    {"mcustom/adc", "mcustom/adc/", true},
    {"ncustom/adc", "ncustom/adc/", true},
    {"", "", true},
    {"/legacy/raw", "", true},
    {"mcustom/adc", "mcustom/adc/", false}
  };
  for (const auto &route : routes) {
    ADS1115Model detector;
    detector.mqtt.s=route.address;
    detector.active=route.active;
    detector.spike_channel=2;
    detector.voltage_min=100;
    detector.voltage_max=300;
    detector.spike_pending=true;
    detector.spike_delta_adc=1000;
    now=60000;
    detector.spike_started=now-250;
    local.clear(); external.clear();
    detector.loop();
    assert((local==std::vector<String>{
      "ads1115-48.2.min_1m", "ads1115-48.2.max_1m",
      "ads1115-48.spike_count", "ads1115-48.spike_mv"}));
    assert(detector.spike_count==1 && detector.spike_last_mv==188);
    const String prefix=route.prefix;
    if (!prefix.empty() && route.active) {
      assert((external==std::vector<String>{
        prefix+"2"+prefix.back()+"min_1m", prefix+"2"+prefix.back()+"max_1m",
        prefix+"spike_count", prefix+"spike_mv"}));
    } else assert(external.empty());
    doc.clear(); detector.val(doc);
    assert(doc[0]["data"].size()==12);
    JsonObject min_v=doc[0]["data"][10].as<JsonObject>();
    JsonObject max_v=doc[0]["data"][11].as<JsonObject>();
    assert(min_v["code"]=="ads1115-48.2.min_1m");
    assert(max_v["code"]=="ads1115-48.2.max_1m");
    if (prefix.empty()) {
      assert(!min_v.containsKey("mqtt") && !max_v.containsKey("mqtt"));
    } else {
      assert(min_v["mqtt"]==prefix+"2"+prefix.back()+"min_1m");
      assert(max_v["mqtt"]==prefix+"2"+prefix.back()+"max_1m");
    }
    assert(std::abs(min_v["val"].as<float>()-0.01875f)<0.00001f);
    assert(std::abs(max_v["val"].as<float>()-0.05625f)<0.00001f);
  }
}
'''

def main():
    read = MODULE[MODULE.index('bool ADS1115Model::detect()'):MODULE.index('ADS1115Model::ADS1115Model(')]
    sample = MODULE[MODULE.index('void ADS1115Model::loop()'):MODULE.index('void ADS1115_init()')]
    with TemporaryDirectory() as tmp:
        exe = Path(tmp) / 'adc'
        subprocess.run(['g++', '-std=c++11', '-I', str(ROOT / '.pio/libdeps/wather_filter/ArduinoJson/src'),
                        '-x', 'c++', '-', '-o', str(exe)], input=CONSTANTS+HOST+read+sample+CASES,
                       text=True, check=True)
        subprocess.run([exe], check=True)
    print('ADS1115: four channels, metadata, timeout, rollover, short read, NACK, cached spike and detector routes PASS')

if __name__ == '__main__':
    main()
