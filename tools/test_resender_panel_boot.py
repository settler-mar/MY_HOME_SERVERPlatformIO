"""Начальная загрузка трёх ReSender с числовыми ID. Без сети и плат."""
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory

from test_resender_dispatch import program, part, ROOT

SRC = ROOT / 'src'
BASE = SRC / 'module/reSender/base.h'
GROUP = SRC / 'module/resender.h'

# В этом тесте тип 9 недоступен. Используем реальные типы 3 и 14.
GROUP_HOST = r'''
struct RSInterruptsModel: ReSenderMod {
  struct Channels { byte count=0, next=0, ids[maxLineCount]={}; } channels;
  bool prepareChannels(const RSInterruptsModel*, JsonArrayConst) { assert(false); return false; }
  bool validChannelRoutes() const { assert(false); return false; }
};
#define CaseReSenderModule if (param["type"] == 3) res = new RSMinMaxModel(addr,i,3); else if (param["type"] == 14) res = new RSTrimMeanModel(addr,i,14); else res = nullptr
struct ReSender {
  ReSenderMod *model = nullptr;
  bool ruleCycle=false, cycleBlocked=false, slotFull=false;
  uint16_t nextSlot=0;
  String url="rewriter-0";
  bool init(JsonArray&,const String* = nullptr,JsonArrayConst = JsonArrayConst(),bool = false,const byte* = nullptr);
  void load();
  bool addDefaultRule(JsonArray);
  bool saveRules(const String&,bool*) { assert(false); return false; }
};
bool saveJsonFileAtomic(const String&,JsonDocument&,StorageGroup) { assert(false); return false; }
'''

CONFIG = r'''
#define LOCAL_ADDRESS_ID
#define PANEL_SIGNAL_MIGRATION
#define ADS1115_ADDR {0x48}
#define ADS1115_MODE {1}
#define RESENDER_DEFAULT_EXTRA_RULE R"json({"type":3,"addr":[-701,1744863234],"param":{"addr_out":[-701,2415952721],"publish_value":1}})json"
'''

TEST = r'''
int main(){
 // Синтетические коэффициенты: 0..10 -> 0..20 и 0..30. Форматы param смешанные.
 stored=R"([{"type":3,"addr":[-701,1744879618],"param":"{\"addr_out\":[-701,2415919953],\"in_min\":\"0.0\",\"in_max\":\"10.0\",\"out_min\":\"0.0\",\"out_max\":\"20.0\",\"publish_value\":1}"},{"type":14,"addr":[-701,604618798],"param":"{\"addr_out\":[-701,2415939153],\"depth\":3,\"trim_lo\":1,\"trim_hi\":1,\"publish_value\":1}"},{"type":3,"addr":[-701,1744863234],"param":{"addr_out":[-701,2415952721],"in_min":0,"in_max":10,"out_min":0,"out_max":30,"publish_value":1}}])";
 const String before=stored;
 // Тот же порядок проверки владельцев, что при начальной загрузке платы.
 SignalStore::panelAliases=false;
 DynamicJsonDocument info(10000);
 SignalStore::panelAliases=loadJsonFile(primary,info) && SignalStore::panelLayout(info);
 SignalStore::panelChannel2=info.size()==3;
 assert(SignalStore::panelAliases && SignalStore::panelChannel2);
 ReSender group;
 group.load();
 assert(!group.cycleBlocked && group.nextSlot==3 && group.model);
 const char *input[]={"lads1115-48.3","lcounter-39.rate","lads1115-48.2"};
 const char *output[]={"rewriter-0-3:id=0","rewriter-0-14:id=1","rewriter-0-3:id=2"};
 const byte type[]={3,14,3};
 MqttTopicSet collected; for(auto *rule=group.model;rule;rule=rule->next()) rule->collectMqtt(collected);
 assert(collected.sources.size()==3 && topicRequests==1);
 unsigned count=0;
 for(auto *rule=group.model;rule;rule=rule->next()){
  auto i=rule->getIndex();
  assert(i==count++ && i<3 && rule->enabled() && rule->getAddr()==input[i] && rule->getType()==type[i]);
 }
 assert(count==3);
 DynamicJsonDocument values(3000);
 values.to<JsonArray>(); ReSenderVal(group.model,values);
 assert(values.size()==3);
 for(int i=0;i<3;i++) {
  assert(values[i]["code"]==output[i]);
  assert(values[i]["mqtt"]==String("l")+output[i]);
 }
 assert(publications.empty());
 for(int i=0;i<3;i++) {
  assert(collected.sources[i]==input[i]);
  ReSenderDataIn(group.model,input[i],"2");
 }
 assert(publications.size()==3 && calls.empty());
 values.clear(); values.to<JsonArray>(); ReSenderVal(group.model,values);
 assert(values.size()==3);
 const float expected[]={4,2,6};
 for(int i=0;i<3;i++) {
  assert(values[i]["code"]==output[i]);
  assert(fabs(StringToFloat(values[i]["val"].as<String>())-expected[i])<0.01);
  assert(publications[i].find(String(output[i])+"=")==0);
 }
 assert(stored==before && !writes);
 delete group.model;
 std::cout<<"ReSender boot 3/14/3: PASS\n";
}
'''


def panel_program():
    # Дополняем модель String и наблюдаем источники правил и локальные публикации.
    host = program(SRC).split('#define CaseReSenderModule')[0]
    host = host.replace('  int toInt() const', '''  String(float v, int digits=2) { char b[80]; snprintf(b,sizeof(b),"%.*f",digits,double(v)); assign(b); }
  void remove(size_t offset, size_t count=std::string::npos) { erase(offset,count); }
  int toInt() const''')
    host = host.replace('void to_debug(int, const char*) {}', '''void to_debug(int, const char*) {}
void to_debug(int, const char*, const String&) {}''')
    host = host.replace('void mqttRequestTopics() {}\nvoid ModelSetLocalStart(String, String) {}', '''#define MQTT_CLIENT
unsigned topicRequests;
std::vector<String> publications;
void mqttRequestTopics() { ++topicRequests; }
struct MqttTopicSet { std::vector<String> sources; void add(const String &source) {
  if(!source.empty()) sources.push_back(source);
}};
void ModelSetLocalStart(String code, String value) { publications.push_back(code+"="+value); }''')
    base = BASE.read_text()
    values = base[base.index('void ReSenderVal(ReSenderMod *r, JsonDocument &root)'):]
    return ''.join((CONFIG, host, (BASE.parent / 'min_max.h').read_text(),
                    (BASE.parent / 'trim_mean.h').read_text(), GROUP_HOST,
                    (BASE.parent / 'slots.h').read_text().replace('#pragma once', ''),
                    part(SRC / 'base/config_f.h', 'inline bool loadJsonFile', '// Compare the serialized stream'),
                    part(GROUP, 'bool ReSender::init(', 'void ReSender::loop('),
                    part(GROUP, '#ifdef RESENDER_DEFAULT_EXTRA_RULE\nbool ReSender::addDefaultRule', 'bool ReSender::save('),
                    values, TEST))


if __name__ == '__main__':
    with TemporaryDirectory() as folder:
        binary = Path(folder) / 'panel_boot'
        subprocess.run(['g++', '-std=c++11', '-I', ROOT / '.pio/libdeps/industrial_panel_eth01/ArduinoJson/src',
                        '-x', 'c++', '-', '-o', binary], input=panel_program(), text=True, check=True)
        subprocess.run([binary], check=True, timeout=10)
