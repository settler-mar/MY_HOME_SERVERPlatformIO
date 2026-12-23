"""Check TAC/KWS page capacity and failed save throttling without a board."""
from pathlib import Path
from subprocess import run
from tempfile import TemporaryDirectory
import re

root = Path(__file__).resolve().parents[1]
module = root/'src/module'
library = next((root/'.pio/libdeps').glob('*/ArduinoJson/src/ArduinoJson.h')).parent
source = r'''
#include <ArduinoJson.h>
#include <cassert>
#include <string>
#include <cstdio>
using byte=uint8_t;
using String=std::string;
struct {
  bool hasArg(String){return false;}
  String arg(String){return "";}
  void send(int,const char*,const char*){}
} server;
#define String(v) std::to_string(v)
#define ENABLE_ADAPTIVE_METER_POLL
#define TAC11xx_SHARED_PARAM_MASK 1
#define TAC11xx_DEFAULT_SHARED_GROUPS 1
#define TAC11xx_MAX_CNT 15
#define KWS306L_MAX_CNT 1
#include "my_485/retry_settings.h"
const char *TAC11xx_get_param(int,int){return "";}
uint32_t now;
uint32_t millis(){return now;}
unsigned slots(JsonVariant value){
  unsigned n=value.size();
  for(auto item:value.as<JsonObject>())n+=slots(item.value());
  for(auto child:value.as<JsonArray>())n+=slots(child);
  return n;
}
'''
for stem, model, prefix, start, title in [
    ('tac11xx','TACModel','TAC11xx','TAC11XX_DEVICE_TAC','Power meters'),
    ('kws_306l','KWS306LModel','KWS306L','KWS306L_GET_INT','KWS-306L'),
]:
    text=(module/(stem+'.h')).read_text()
    stop=text.index('#define '+prefix+'_PARAM_CNT')
    source+=text[text.index('#define '+start):text.index('\n',stop)]+'\n'
    page=text.split('bool '+model+'::configJson()',1)[1].split('  configFile =',1)[0]
    capacity=int(re.search(r'baseJson, JSON, (\d+)',page).group(1))
    loop=text.split('void '+model+'::loop()',1)[1].split('\n}',1)[0]
    source+='struct '+model+' {\n'
    source+=text[text.index('  bool need_save'):text.index('  uint32_t save_failed_ms = 0;')+len('  uint32_t save_failed_ms = 0;')]
    source+='''
  int attempts=0;
  bool save(){ if(++attempts<3)return false; need_save=false; return true; }
  void loop()'''+loop+'''
  }
  void form(){
    String name="'''+title+'''", url="'''+stem+'''";
    DynamicJsonDocument JSON(65536);
    assert(!deserializeJson(JSON,R"('''+(root/'data/pages_base/blank.json').read_text()+''')"));
'''
    source+=page[page.index('  JSON["title"]'):].replace('if (JSON.overflowed()) return false;', 'assert(!JSON.overflowed());')
    source+='''
    // ArduinoJson 6 ESP32 uses 16-byte slots. Keep host string lengths.
    unsigned bytes=JSON.memoryUsage()-slots(JSON.as<JsonVariant>())*(JSON_ARRAY_SIZE(1)-16);
    printf("%s: ESP32 estimate %u / %u bytes\\n", name.c_str(),bytes,'''+str(capacity)+''');
    assert(bytes<='''+str(capacity)+''');
    unsigned stats=0;
    for(auto f:JSON["data"].as<JsonArray>())
      if(f["readonly"]==true && f["type"]=="text" && f["name"].as<String>().find("bus_")==0)++stats;
    assert(stats==3);
  }
};
'''
source+=r'''
template<class T> void check(){
  T m;
  m.form();
  m.need_save=true;
  now=UINT32_MAX-100;
  m.loop();assert(m.attempts==1 && m.need_save);
  for(unsigned i=0;i<59999;++i){++now;m.loop();}
  assert(m.attempts==1);
  ++now;m.loop();assert(m.attempts==2 && m.need_save);
  now+=60000;m.loop();assert(m.attempts==3 && !m.need_save);
  now+=60000;m.loop();assert(m.attempts==3);
}
int main(){check<TACModel>();check<KWS306LModel>();}
'''
with TemporaryDirectory() as tmp:
    run(['g++','-std=c++11','-O1','-I',library,'-iquote',module,'-x','c++','-','-o',tmp+'/test'],
        check=True, text=True, input=source)
    run([tmp+'/test'], cwd=tmp, check=True)
