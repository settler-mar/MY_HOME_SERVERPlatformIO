"""Проверка постоянных ID INA3221 и загрузки конфигурации на ПК."""
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory

ROOT = Path(__file__).resolve().parents[1]
SOURCE = (ROOT / 'src/module/INA3221_.h').read_text()
DEFINE = (ROOT / 'src/base/define.h').read_text()


def part(text, start, end):
    begin = text.index(start)
    return text[begin:text.index(end, begin)]


def program():
    code = r'''
#include <ArduinoJson.h>
#include <cassert>
#include <cmath>
#include <string>
#include <vector>
#include <utility>
#include <iostream>
using std::isfinite;
using String = std::string;
using boolean = bool;
using byte = uint8_t;
#include "signal_address.h"
#include "address_storage.h"
#include "mqtt_topics.h"
#define INA3221_COUNT 2
#define T_PERIOD 10
#define MQTT_CLIENT
bool mqtt_connect=true;
uint32_t now_ms=0;
uint32_t millis() { return now_ms; }
struct WireMock {
  int result = 0, bytes = 2, ready = 2;
  byte high = 0x12, low = 0x34;
  bool automatic = false, converted = true;
  byte reg = 0, failed_reg = 255;
  int read_count = 0;
  void beginTransmission(byte) { read_count = 0; }
  void write(byte value) { reg = value; }
  int endTransmission(bool) { return reg == failed_reg ? 2 : result; }
  int requestFrom(byte, byte) { return bytes; }
  int available() { return ready; }
  int read() {
    uint16_t value = (uint16_t(high) << 8) | low;
    if (automatic) {
      if (reg == 0) value = 0x7127;
      else if (reg == 15) value = converted ? 1 : 0;
      else value = reg % 2 ? 8 : 12000;
    }
    return read_count++ ? value & 255 : value >> 8;
  }
} Wire;
enum { INA3221_REG_CONF=0, INA3221_REG_MASK_ENABLE=15,
       INA3221_REG_CH1_SHUNTV=1, INA3221_REG_CH1_BUSV=2 };
unsigned publications=0;
void ModelSetLocalStart(const String&, const String&) { publications++; }
struct INA3221 {
  byte addr = 64;
  byte getAddr() { return addr; }
};
struct BaseModule {
  String url = "ina3221";
  virtual void collectMqtt(MqttTopicSet&) {}
};
struct File {};
String disk;
bool loadJsonFile(const String&, JsonDocument& doc) { return SignalStore::read(doc, disk); }
bool saveJsonFileAtomic(const String&, JsonDocument& doc) { return SignalStore::prepare(doc, disk); }
void to_debug(int, String, String) {}
long StringToInt(String value) { return strtol(value.c_str(), nullptr, 10); }
struct Server {
  std::vector<std::pair<String,String>> data;
  size_t args() { return data.size(); }
  String argName(unsigned i) { return data[i].first; }
  String arg(unsigned i) { return data[i].second; }
  String arg(const char* key) {
    for (const auto& pair : data) if (pair.first == key) return pair.second;
    return "";
  }
} server;
'''
    code += part(DEFINE, '#ifndef loadStr', '#ifndef varToDictArr')
    code += part(DEFINE, '#ifndef tryLoad', '#ifndef sensor_test')
    code += part(SOURCE, 'class INA3221Model', 'INA3221Model::INA3221Model()').replace('private:', 'public:')
    code += '''
INA3221Model::INA3221Model() {
  for (byte i = 0; i < channel_count; i++) {
    shunt[i] = filter[i] = 10;
    voltag_k[i] = current_k[i] = 100;
    current_d[i] = 0;
  }
}
'''
    code += part(SOURCE, 'boolean INA3221Model::load()', 'float INA3221Model::get_voltage').replace('String(k)', 'std::to_string(k)')
    code += part(SOURCE, 'bool INA3221Model::save()', 'void INA3221Model::init()')
    code += part(SOURCE, 'bool INA3221Model::readRegister(', 'bool INA3221Model::rowFresh(').replace(
        'url + ".ch" + address + "." + j', 'url + ".ch" + std::to_string(address) + "." + std::to_string(j)').replace(
        'String(current, 3)', 'std::to_string(current)').replace(
        'String(voltage, 2)', 'std::to_string(voltage)').replace(
        'String(voltage_shunt, 2)', 'std::to_string(voltage_shunt)')
    code += part(SOURCE, 'bool INA3221Model::rowFresh(', '// расчет значений для каналов')
    code += part(SOURCE, 'bool INA3221Model::validateSetting(', 'bool INA3221Model::config_http(').replace(
        'key.endsWith("[]")', 'key.size() >= 2 && key.compare(key.size() - 2, 2, "[]") == 0').replace(
        'key.remove(key.length() - 2)', 'key.erase(key.length() - 2)')
    code += r'''
void row(String id, String plus, String minus, String mask, String min, String normal, String max) {
  for (const auto& pair : std::vector<std::pair<String,String>> {
       {"out_id",id}, {"out_plus",plus}, {"out_minus",minus}, {"out_current",mask},
       {"out_min",min}, {"out_half",""}, {"out_normal",normal},{"out",max},{"out_balance",""}})
    server.data.push_back(pair);
}
int main() {
  INA3221Model a;
  a.ina3221[0].addr = 66;
  a.ina3221[1].addr = 64;
  disk = R"({"out_gr":1,"gr":2,"ch":[{"voltag":205},{"voltag":100},{"voltag":100},{"voltag":50}],"out":[{"plus":0,"minus":254,"cur":254,"min_val":19,"max_val":28.5,"normal_val":25.37,"addr_balance":"lgpio"},{"plus":3,"minus":0,"cur":1,"min_val":9.5,"max_val":14.6,"normal_val":12.68,"addr_balance":"lgpio-27.5"},{"plus":0,"minus":3,"cur":2,"min_val":9.5,"max_val":14.6,"normal_val":12.68,"addr_balance":"lgpio-27.5"}]})";
  String invalid = disk;
  assert(!a.load() && disk == invalid); // маска 254 не соответствует заданным каналам
  disk.replace(disk.find("\"cur\":254"), 9, "\"cur\":62");
  assert(a.load());
  assert(a.next_id==3 && a.count_out==3 && a.row_id[2]==2);
  assert(a.val_cur[0]==62 && a.channelId(0)==6 && a.channelId(3)==0);
  assert(a.val_minus[0]==254 && a.val_minus[1]==0);
  assert(a.save());
  DynamicJsonDocument doc(8192);
  assert(!deserializeJson(doc, disk));
  assert(doc["next_id"]==3 && doc["out"][0]["id"]==0);
  assert(!doc.containsKey("power_addr"));
  doc["power_addr"] = "m/INA3221Model/power";
  serializeJson(doc, disk = "");
  assert(a.load() && a.power_addr.empty() && !a.power_route_configured);
  assert(doc["ch"][0]["channel"]==6 && doc["ch"][3]["channel"]==0);
  assert(doc["out"][1]["plus"]==0 && doc["out"][1]["minus"]==6 && doc["out"][1]["cur"]==64);
  assert(doc["out"][0]["addr_balance"][0]==-702);

  INA3221Model b;
  b.ina3221[0].addr=64;
  b.ina3221[1].addr=66;
  assert(b.load());
  assert(b.voltag_k[0]==50 && b.voltag_k[3]==205);
  assert(b.val_plus[1]==0 && b.val_minus[1]==3 && b.val_cur[1]==8);
  assert(b.val_minus[0]==254 && b.addr_balance[1]==b.addr_balance[2]);
  assert(b.save());
  String saved=disk;
  assert(b.load() && b.save() && disk==saved);

  server.data={{"out_gr","1"},{"gr","2"},{"changer","90"},{"con_method","0"},{"balance","8"},
               {"min_time_change","3600"},{"min_balance_time","5"},{"balance_d","0.3"},{"min_balance_current","0.2"}};
  for (int i=0; i<b.channel_count; i++)
    for (const auto& pair : std::vector<std::pair<String,String>>{
         {"ch_k","100"},{"ch_i_k","100"},{"ch_i_d","0"},{"ch_shunt","10"},{"ch_filter","10"}})
      server.data.push_back(pair);
  row("2","3","0","1","1","2","3");
  row("0","0","254","0","1","2","3");
  row("","5","254","1","1","2","3");
  row("","0","0","0","","","");
  row("","0","0","0","","","");
  byte rows=0;
  b.config_valid = true;
  assert(!b.validateForm(rows)); // нельзя изменить первый ID при включённой функции зарядки
  b.changer = 0;
  assert(!b.validateForm(rows)); // нельзя изменить состав действующей группы
  b.balance = 0;
  assert(b.validateForm(rows) && rows==3); // после отключения функций изменения разрешены
  server.data[5].second="-1";
  assert(!b.validateForm(rows));
  server.data[5].second="3600";
  server.data.push_back({"addr_changer","bad route"});
  assert(!b.validateForm(rows));
  server.data.pop_back();
  b.next_id=256;
  assert(!b.validateForm(rows)); // ID не возвращается в оборот
  b.next_id=3;
  // Дубликат ID, неверный канал и лишняя колонка.
  const unsigned first=9+b.channel_count*5;
  server.data[first+9].second="2";
  assert(!b.validateForm(rows));
  server.data[first+9].second="0";
  server.data[first+1].second="6";
  assert(!b.validateForm(rows));
  server.data[first+1].second="3";
  server.data.push_back({"out_plus","0"});
  assert(!b.validateForm(rows));

  uint16_t raw=0;
  assert(b.readRegister(64, 2, raw) && raw==0x1234);
  Wire.result=2;
  assert(!b.readRegister(64, 2, raw));
  Wire.result=0; Wire.bytes=1;
  assert(!b.readRegister(64, 2, raw));
  Wire.bytes=2; Wire.ready=1;
  assert(!b.readRegister(64, 2, raw));
  Wire.ready=2; Wire.automatic=true;
  b.read();
  assert(b.fresh_channels==63 && publications>0);
  const unsigned previous=publications;
  b.read();
  assert(publications==previous); // неизменённые значения не публикуются повторно
  Wire.converted=false;
  b.read();
  assert(b.fresh_channels==0 && publications==previous);
  Wire.converted=true; Wire.failed_reg=2;
  b.read();
  assert(b.fresh_channels==54 && publications==previous); // обе микросхемы потеряли первый канал
  Wire.failed_reg=255;
  b.config_valid=true;
  b.fresh_channels=0;
  assert(!b.canCharge());
  b.fresh_channels=0xfff;
  b.ch_voltage[b.val_plus[0]]=12;
  assert(b.rowFresh(0) && !b.canCharge()); // адрес контроля питания ещё не задан
  b.power_addr="m/charger/power";
  b.power_route_configured=true;
  assert(!b.canCharge()); // питание неизвестно
  b.power_known=true; b.power_state=255;
  assert(b.canCharge());
  mqtt_connect=false;
  assert(!b.canCharge()); // потеря связи с источником питания
  mqtt_connect=true;
  now_ms=201;
  assert(!b.canCharge()); // устаревшее измерение
  now_ms=0;
  b.ch_voltage[b.val_plus[0]]=0;
  assert(!b.canCharge()); // 0 В
  b.ch_voltage[b.val_plus[0]]=12;
  b.fresh_channels &= ~(1 << b.val_plus[0]);
  assert(!b.canCharge()); // нет свежего измерения
  b.fresh_channels=0xfff; b.power_state=0;
  assert(!b.canCharge()); // питание выключено
  b.power_addr="";
  b.power_known=false;
  assert(b.canCharge()); // владелец явно отключил проверку питания

  // Не разрешаем привязку при пропаже физической микросхемы.
  b.ina3221[1].addr=67;
  assert(!b.load());
  std::cout<<"INA3221: physical channels, masks, row IDs, persistence, I2C and charging interlocks\n";
}
'''
    return code


if __name__ == '__main__':
    with TemporaryDirectory() as temp:
        exe = Path(temp) / 'ina'
        subprocess.run(['g++', '-std=c++11', '-I', ROOT / 'src/base', '-I',
                        ROOT / '.pio/libdeps/industrial_panel_eth01/ArduinoJson/src',
                        '-x', 'c++', '-', '-o', exe], input=program(), text=True, check=True)
        subprocess.run([exe], cwd=temp, check=True)
    assert 'url + ".out." + row_id[k]' in SOURCE
    assert 'url + ".ch" + byte(ina3221[i].getAddr())' in SOURCE
    assert 'if (val_minus[row] < channel_count)' in SOURCE
