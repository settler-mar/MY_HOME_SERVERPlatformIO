"""Проверка адресов форм и слотов реле на копии без платы."""
from pathlib import Path
from subprocess import run
from tempfile import TemporaryDirectory

from test_resender_dispatch import ROOT, HOST, part

module = ROOT / 'src/module'
base = ROOT / 'src/base'
tac = module / 'tac11xx.h'
code = HOST.split('void addAddrArhive')[0].replace('  int toInt()', '''
  bool startsWith(String s) const { return find(s)==0; }
  bool endsWith(String s) const { return size()>=s.size() && compare(size()-s.size(),s.size(),s)==0; }
  String substring(size_t a,size_t b=std::string::npos) const { return substr(a,b-a); }
  void trim() {}
  void toUpperCase() {}
  int toInt()''')
code += f'#include "{base}/signal_address.h"\n#include "{base}/mqtt_topics.h"\n'
code += part(base/'convert.h', 'bool parseByteField', 'byte splitChannel')
code += part(base/'helpers.h', 'void removeItemByName', 'void removeItemByValue')
code += r'''
#define T_PERIOD 10
struct BaseModule { bool otherBusOwner(byte){return false;} } owner;
struct {
  std::vector<std::pair<String,String>> fields;
  int args(){ return fields.size(); }
  String argName(int i){ return fields.at(i).first; }
  String arg(int i){ return fields.at(i).second; }
  void send(int status,String,String){ assert(status==400); }
} server;
#include "my_485/meter_form.h"
void check(JsonDocument &doc, String key){
  assert(!doc.overflowed());
  int count=0;
  for(JsonObject field:doc["data"].as<JsonArray>()){
    assert(field["name"]!="mqtt" && field["type"]!="addr_out");
    if(field["name"].as<std::string>()==key){
      assert(field["readonly"]==true && field["type"]=="text");
      ++count;
    }
  }
  assert(count==1);
}
SignalAddress addr_counter="old", addr_reacalc="old";
String mqtt="old";
'''
for stem, start, end in [('counter','    bool seen_counter','    const float newDivision'),
                         ('ads1115','    bool seen_mqtt','    int channel = spike_channel')]:
    code += 'bool reject_'+stem+'(){\n'+part(module/(stem+'.h'),start,end)+'return false;}\n'

code += r'''
#define TAC11XX_DEVICE_KWS303L 1
byte addr_cnt=3, device_type[]={0,1,1}, addr_list[]={7,42,2};
SignalAddress out_addr="m/test";
std::vector<String> subscriptions;
struct Probe { bool subscribe(const String &s){ subscriptions.push_back("m"+s);return true;}
  bool unsubscribe(const String&){assert(false);return false;} };
int written=-1;
void write_relay(byte index,bool on){ written=index; }
'''
code += part(tac,'void TACModel::collectMqtt(', 'void TACModel::test_has_addr_send').replace('TACModel::collectMqtt','collectMqtt').replace('#endif','')
code += 'void command(const String &addr,const String &input){\n'
code += part(tac,'  for (byte i = 0; i < addr_cnt; i++)\n  {\n    if (device_type[i] != TAC11XX_DEVICE_KWS303L ||\n        addr !=','void TAC11xx_Model_init')
code += r'''
int main(){
  String name="Test", url="test";
'''
for stem, model, template, fields in [
    ('counter','CounterModule','blank',['addr_counter','addr_reacalc']),
    ('ads1115','ADS1115Model','ds2450',['address']),
    ('tac11xx','TACModel','blank',['out_addr','addr_send']),
    ('kws_306l','KWS306LModel','blank',['out_addr','addr_send']),
]:
    src = (module/(stem+'.h')).read_text()
    page = src.split('bool '+model+'::configJson()',1)[1].split('\n}',1)[0]
    schema = (ROOT/'data/pages_base'/(template+'.json')).read_text()
    code += '{DynamicJsonDocument JSON(16384); assert(!deserializeJson(JSON,R"json('+schema+')json"));\n'
    if stem in ('counter','ads1115'):
        stop = '  StorageWrite' if stem=='counter' else '  trySave('
        code += page[page.index('  JSON["title"]'):page.index(stop)]
    else:
        # Полный генератор проверяет test_bus_meter_forms.py.
        for key in fields:
            pos = page.index('data["name"] = "'+key+'"')
            code += page[page.rindex('  {',0,pos):page.index('  }',pos)+3]+'\n'
        assert 'validMeterForm(' in src and 'this, out_addr, addr_send)' in src
    for key in fields:
        code += 'check(JSON,"'+key+'");\n'
    code += '}\n'

code += r'''
  for(String key:{"addr_counter","addr_reacalc","mqtt","out_addr","addr_send"}){
    for(bool tac:{false,true}){
      auto rejected=[&](){
        if(key=="mqtt") return reject_ads1115();
        if(key=="addr_counter" || key=="addr_reacalc") return reject_counter();
        return !validMeterForm(tac,3,1,&owner,"old","old");
      };
      server.fields={{tac?"tac_addr[]":"kws_addr[]","42"}};
      assert(!rejected());
      server.fields.push_back({key,"old"}); assert(!rejected());
      server.fields.push_back({key,"old"}); assert(rejected());
      server.fields.pop_back();
      server.fields.back()={key,"new"}; assert(rejected());
      server.fields.back()={key+"[]","old"}; assert(rejected());
    }
  }
  MqttTopicSet topics; Probe probe; collectMqtt(topics);
  while(topics.syncStep(probe)!=MqttTopicSet::Sync::Complete){}
  assert(subscriptions.size()==2);
  for(byte i:{1,2}){
    byte addr_index=i;
    String topic=out_addr.text().substring(1);
    DynamicJsonDocument discovery(1024);
'''
code += part(tac,'        discovery["state_topic"] = topic + "/"','        discovery["payload_on"]')
code += 'String published = '+part(tac,'pub_value(out_addr.text() + "/"','  return true;').split('pub_value(')[1].split(',')[0]+';\n'
code += r'''
    assert(published=="m"+discovery["state_topic"].as<std::string>());
    assert(subscriptions[i-1]=="m"+discovery["command_topic"].as<std::string>());
    command(subscriptions[i-1],"1");
    assert(written==i);
  }
  written=-1;
  command("m/test/42/relay/set","1");
  assert(written==-1);
}
'''
with TemporaryDirectory() as tmp:
    binary = Path(tmp)/'addresses'
    run(['g++','-std=c++11','-I',ROOT/'.pio/libdeps/industrial_panel_eth01/ArduinoJson/src',
         '-iquote',module,'-x','c++','-','-o',binary],input=code,text=True,check=True)
    run([binary],cwd=tmp,check=True)
