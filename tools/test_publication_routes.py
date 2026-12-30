"""Дифференциальная проверка маршрутизации MQTT и WebSocket на host."""
from pathlib import Path
import subprocess,tempfile
import argparse
parser=argparse.ArgumentParser(description='Compare publication and WS behavior with the original header copies.')
parser.add_argument('baseline',type=Path)
baseline=parser.parse_args().baseline
current=Path(__file__).resolve().parents[1] / 'src/base'
def section(s,a,b):
    return s[s.index(a):s.index(b,s.index(a))]
HOST=r'''
#include <cstring>
#include <string>
#include <iostream>
#include <vector>
#include <algorithm>
#include <cassert>
#include <utility>
using byte=unsigned char;
struct String : std::string {
 using std::string::string;
 using std::string::operator=;
 String()=default;
 String(std::string s): std::string(std::move(s)) {}
 String(int v):std::string(std::to_string(v)){}
 String(unsigned int v):std::string(std::to_string(v)){}
 String(unsigned char v):std::string(std::to_string(v)){}
 String(float v):std::string(std::to_string(v)){}
 String(double v):std::string(std::to_string(v)){}
 bool reserve(size_t n){std::string::reserve(n);return true;}
 bool concat(const char *p,size_t n){append(p,n);return true;}
 char charAt(size_t i) const { return (*this)[i]; }
 bool startsWith(const char *s) const { return find(s)==0; }
 String substring(size_t i,size_t j=std::string::npos) const {if(i>=size()) return ""; return substr(i,j-i);}
};
struct SignalAddress {
 enum class Route : char { Unknown=0, Local='l', Mqtt='m', Narodmon='n', Module='e' };
 ROUTE
};
std::vector<std::string> events;
void pub_value(String addr,byte j,String val,uint32_t) { events.push_back("pub:"+addr+":"+std::to_string(j)+":"+val); }
void pub_value_t(String addr,byte j,String val) {events.push_back("queue:"+addr+":"+std::to_string(j)+":"+val);}
void mqtt_pub_retained(String addr,String val){events.push_back("retain:"+addr+":"+val);}
void mqtt_add_out(String addr){if(addr.length()>=4)events.push_back("sub:"+addr);}
'''
HOST=HOST.replace('ROUTE',section((current/'signal_address.h').read_text(),'static Route route(const String &source)', '  static bool valid('))

def subscription_program(source, base):
    if 'void subscribe_value(String addr)' in base:
        return HOST, section(base, 'void subscribe_value(String addr)\n', 'void loopInitAddrArhive(') + 'void finishSubscriptions() {}\n'
    # Compare actual accepted MQTT filters, not calls with invalid short text.
    start = HOST.index('struct SignalAddress {')
    stop = HOST.index('std::vector<std::string> events;', start)
    modern = HOST[:start] + f'#include "{source / "mqtt_topics.h"}"\n' + HOST[stop:]
    return modern, r'''
MqttTopicSet topics;
void subscribe_value(String addr){
#ifdef MQTT_CLIENT
 topics.add(addr);
#else
 (void)addr;
#endif
}
void finishSubscriptions(){
 struct Broker { bool subscribe(const String &a){events.push_back("sub:"+a);return true;}
  bool unsubscribe(const String&){assert(false);return false;} } broker;
 while(topics.syncStep(broker)!=MqttTopicSet::Sync::Complete){}
}
'''

TEST=r'''
int main(){
 const String addr="m/a/long/path/topic";
 const String val="some quite long string value";
 pub_value(addr,val); pub_value(addr,1u); pub_value(addr,2); pub_value(addr,3.0); pub_value(addr,4.0f); pub_value(addr,byte(5));
 pub_value_t(addr,val); pub_value_t(addr,1u);
 pub_value_retained(addr,val); pub_value_retained(addr,2u); pub_value_retained(addr,1); pub_value_retained(addr,3.0); pub_value_retained(addr,byte(4));
 pub_value_retained("llocal.address",val);
 subscribe_value(""); subscribe_value("m"); subscribe_value("l"); subscribe_value("llocal.address"); subscribe_value("nexternal"); subscribe_value("eother:local"); subscribe_value("raw"); subscribe_value("m/topic/long-path"); subscribe_value("mfoo");
 finishSubscriptions();
 assert(addr=="m/a/long/path/topic" && val=="some quite long string value");
 for(auto &e:events) std::cout<<e<<'\n';
 for (auto prefix : {"kws306l.","tac11xx.","invalid."}) for (auto tail : {"","w","wr","write","write.","write.x","write.1","write.1.","write.1.3","write.1.30","write.1.18","1.18","1.30","1.40","1.41","1.03","20.40","1.300","1.3x","1.8","x.30","1x.30","0.30","001.30"}) for(auto reading:{"1","1.00","255.00","0.00","5","0","255"}){
  String a=std::string(prefix)+tail,v=reading; meterSocketValue(a,v); std::cout<<prefix<<tail<<"="<<reading<<" -> "<<a<<"="<<v<<'\n';
 }
}
'''
with tempfile.TemporaryDirectory() as d:
 for mqtt in (False,True):
  outputs=[]
  for source in (baseline,current):
   pre=(source/'base_module_pre.h').read_text(); base=(source/'base_module.h').read_text(); local=(source/'local_tasks.h').read_text()
   support, subscriptions = subscription_program(source, base)
   code=support+section(pre,'void pub_value(String, String);','void pub_value_t(String addr, unsigned int val);')+section(base,'void pub_value(String addr, byte j, String val)\n','\n#if defined(ESP32) && defined(TWO_CORE)\nStaticSemaphore_t publicationMutexStorage;')+subscriptions+section(local,'static void meterSocketValue(', '\n#endif')+TEST
   out=Path(d)/'test'
   args=['g++','-std=c++11','-Wall','-Wextra','-O2','-x','c++','-','-o',str(out)]
   if mqtt:args.append('-DMQTT_CLIENT')
   subprocess.run(args,input=code,text=True,check=True)
   outputs.append(subprocess.check_output([out],text=True))
  assert outputs[0]==outputs[1], 'behavior differs'
  print(f'MQTT_CLIENT={mqtt}: {len(outputs[0].splitlines())} rows identical')
