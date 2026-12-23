"""Compare real ReSender page traversal in HTTP and the initial socket snapshot."""
from pathlib import Path
from subprocess import run
from tempfile import TemporaryDirectory

root = Path(__file__).resolve().parents[1]
base = (root / 'src/base/base_module.h').read_text()
socket = (root / 'src/base/local_tasks.h').read_text()
rules = (root / 'src/module/resender.h').read_text()
pre = (root / 'src/base/base_module_pre.h').read_text()
buffer = pre[pre.index('struct ValueCodeBuffer'):pre.index('bool sendValModelResponse(')]
web = (root / 'src/base/web_server.h').read_text()
handler = web[web.index('void main_values()'):web.index('#ifdef WEB_REBOOT', web.index('void main_values()'))]
page = rules.split('  bool socketValuesPage(', 1)[1].split('\n  }', 1)[0]
http = base[base.index('class ValueResponseWriter'):base.index('bool valueTreeHasCode(')]
http = (http.replace('legacy.startsWith("[") && legacy.endsWith("]")',
                     "legacy.front() == '[' && legacy.back() == ']'")
        .replace('type.replace(".didgi", ".digital");', 'for (size_t pos; (pos=type.find(".didgi"))!=String::npos;) type.replace(pos,6,".digital");'))
snapshot = socket[socket.index('bool initialSocketCodeSeen('):socket.index('void ModelSetLocalStart(String adress')]
# Use the firmware parameter tables and formatters, with Arduino String constructors
# mapped to host formatting. The backing arrays model up to 20 devices.
meters = ''
for file, model, prefix, stop in [('tac11xx', 'TACModel', 'TAC11xx', 'class TACModel'),
                                  ('kws_306l', 'KWS306LModel', 'KWS306L', '#define KWS306L_PARAM_MODE_REALTIME')]:
    source = (root / ('src/module/' + file + '.h')).read_text()
    meters += source[source.index('#define ' + prefix + '_GET_INT'):source.index(stop)]
    body = source[source.index('String ' + model + '::valStr()'):source.index('void ' + model + '::dataIn(')]
    meters += 'struct ' + model + ' : Meter { String valStr() override; };\n'
    meters += body.replace('String(', 'formatValue(')
rule = (root / 'src/module/reSender/base.h').read_text()
append = rule[rule.index('void ReSenderMod::appendVal'):rule.index('void ReSenderMod::dataIn')]
code = r'''
#include <ArduinoJson.h>
#include <cassert>
#include <memory>
#include <vector>
#include <cstdio>
#include <algorithm>
#include <cmath>
#include <iostream>
#include <set>
using byte = uint8_t;
using std::to_string;
#include <string>
using String = std::string;
using std::min;
BUFFER_CODE
bool rejectArray=false;
void* operator new[](size_t n, const std::nothrow_t&) noexcept {
  return rejectArray ? nullptr : ::operator new[](n);
}
bool httpLowMemory(){return false;}
#define CONTENT_LENGTH_UNKNOWN -1
#define ETHERNET_ONLY
#define WEB_VALUES_PAGE_CAPACITY 4096
String millis(){return "0";}
struct Print {virtual size_t write(uint8_t) = 0;};
struct Server {
  String out;
  bool stopped = false;
  int status = 0;
  void send(int code, const char*, const char*){status=code;}
  void setContentLength(int){}
  String filter = "rewriter-0";
  int args(){return !filter.empty();}
  bool connected(){return true;}
  bool hasArg(const String& name){return name==filter;}
  void sendContent(const String& text){out+=text;}
  void sendContent(const char *text, size_t size){out.append(text,size);}
  Server& client(){return *this;}
  void stop(){stopped = true;}
} server;
struct Socket {
  std::vector<String> sent;
  bool sendTXT(uint8_t, const char *data, size_t size){sent.emplace_back(data,size); return true;}
} webSocket;
struct BaseModule {
  BaseModule *link = nullptr;
  String url = "rewriter-0";
  virtual void val(JsonDocument&) {}
  DEFAULT_PAGE
  BaseModule* next(){return link;}
  virtual String valStr(){return "";}
  String get_url(){return url;}
};
BaseModule *_firstModel;
String formatValue(const char *s){return s;}
String formatValue(byte n){return to_string(n);}
String formatValue(float n){
  char buf[48];
  snprintf(buf,sizeof(buf),"%.2f",double(n));
  return buf;
}
struct Meter : BaseModule {
  String name="Meter";
  byte addr_cnt=0, device_type[20]={}, params_settings[20][48]={}, chech_offline_by_param=255;
  int data[20][48]={};
  bool is_online[20]={};
  void setup(String id, byte count, byte type=0){
    url=id;
    addr_cnt=count;
    for(byte i=0;i<count;i++){
      device_type[i]=type;
      is_online[i]=i%2;
      for(byte j=0;j<48;j++){
        params_settings[i][j]=1;
        data[i][j]=i*1000+j;
      }
    }
  }
};
METER_CODE
struct ReSenderMod {
  ReSenderMod *link = nullptr;
  bool publish_value=false;
  String name="Rule", url, addr_out="lout", publish_unit="W", published_value;
  byte index=0;
  void appendVal(JsonDocument &root);
  unsigned id = 0;
  bool enabled(){return publish_value || id!=11;}
  ReSenderMod* next(){return link;}
  void getVal(JsonDocument &root){
    if(id==12)return;
    auto group = root.createNestedObject();
    group["title"]="Test "+std::to_string(id);
    group["href"]="/#rule-"+std::to_string(id);
    if(id==2){
      auto data = group.createNestedArray("data");
      for(unsigned j=0;j<3;j++){
        auto item=data.createNestedObject();
        item["code"]="channel."+std::to_string(j);
        item["val"]=j;
        item["type"]="in.didgi";
      }
      return;
    }
    group["val"]=id;
    group["type"]="in.analog";
    group["code"]="rule."+std::to_string(id);
    group["mqtt"]="mtest";
    group["unit"]="V";
  }
};
APPEND_CODE
struct RuleLock {};
struct ReSender: BaseModule {
  ReSenderMod *model = nullptr;
  bool socketValuesPage(PAGE
  }
};
void normalizeValueTree(JsonVariant);
void valueTreeRemoveDuplicateCodes(JsonVariant, String*, uint16_t&);
HTTP_CODE
HANDLER_CODE
SOCKET_CODE
// Verify every code, coordinate and value against the configured inputs.
// For a 4 KiB page the meter tables take the raw valStr fallback.
void stress(unsigned tacCount, unsigned kwsCount, unsigned device, unsigned ruleCount){
  TACModel tac;
  KWS306LModel kws;
  tac.setup("tac",tacCount,device);
  kws.setup("kws",kwsCount);
  ReSender sender;
  ReSenderMod rules[64];
  for(unsigned i=0;i<ruleCount;i++){
    rules[i].index=i;
    rules[i].url="rewriter-0-1:id="+to_string(i);
    rules[i].published_value=to_string(int(i)-32);
    rules[i].publish_value=true;
    if(i)rules[i-1].link=&rules[i];
  }
  sender.model=rules;
  tac.link=kwsCount ? (BaseModule*)&kws : &sender;
  kws.link=&sender;
  _firstModel=tacCount ? (BaseModule*)&tac : &kws;
  server={};
  server.filter="";
  webSocket.sent.clear();
  main_values();
  assert(server.status==200 && !server.stopped);
  DynamicJsonDocument doc(1024*1024);
  assert(!deserializeJson(doc,server.out));
  assert(doc.size()==1+(tacCount>0)+(kwsCount>0)+ruleCount);
  assert(doc[0]["data"][0]["code"]=="millis");
  unsigned pos=1;
  std::set<String> codes;
  for(Meter *m:std::vector<Meter*>{&tac,&kws}){
    if(!m->addr_cnt)continue;
    auto group=doc[pos++];
    assert(group["tpl"]=="table" && group["href"]=="/#"+m->url);
    auto cells=group["data"].as<JsonArray>();
    unsigned n=0;
    for(byte i=0;i<m->addr_cnt;i++){
      if(m==&tac){
        auto dev=cells[n++];
        assert(dev["row"]==-2 && dev["column"]==i && dev["val"]==TAC11xx_device_name(device));
      }
      auto online=cells[n++];
      String id=m->url+".online."+to_string(i);
      assert(online["code"]==id && online["column"]==i && online["row"]==-1);
      assert(online["val"]==(i%2 ? "255" : "0") && codes.insert(id).second);
      for(byte j=0;j<(m==&tac ? 23 : 41);j++){
        auto param=TAC11xx_get_param(device,j);
        if(m==&tac && !param)continue;
        bool write=m==&tac ? j==18 : j>=30;
        bool relay=m==&tac ? j==18 : j==30;
        id=m->url+(write?".write.":".")+to_string(i)+"."+to_string(j);
        auto cell=cells[n++];
        assert(cell["code"]==id && codes.insert(id).second);
        assert(cell["row"]==j && cell["column"]==i);
        assert(cell["title"]==(m==&tac ? param->name : KWS306L_data_params[j].name));
        if(relay) assert(cell["val"]=="255");
        else {
          float k=m==&tac ? param->koef : KWS306L_data_params[j].koef;
          assert(cell["unit"]==(m==&tac ? param->unit : KWS306L_data_params[j].unit));
          assert(cell["koef"].is<double>() && fabs(cell["koef"].as<double>()-stod(formatValue(k)))<1e-8);
          assert(cell["val"].is<double>());
          double expected=stod(formatValue((i*1000+j)*k));
          if(fabs(cell["val"].as<double>()-expected)>1e-8){
            std::cerr<<id<<" expected "<<expected<<" got "<<cell["val"]<<std::endl;
            assert(false);
          }
        }
      }
    }
    assert(n==cells.size());
  }
  unsigned meters=tacCount*(device ? 11 : 19)+kwsCount*42;
  assert(codes.size()==meters);
  assert(sendInitialSocketValues(1));
  for(unsigned i=0;i<ruleCount;i++){
    auto row=doc[pos++];
    const auto &rule=rules[i];
    assert(row["code"]==rule.url && row["val"]==rule.published_value && codes.insert(rule.url).second);
    assert(row["unit"]=="W" && row["mqtt"]=="lout" && row["type"]=="in.analog");
    assert(row["href"]=="/#"+rule.url && row["title"]=="Rule "+to_string(i));
    assert(std::count(webSocket.sent.begin(),webSocket.sent.end(),rule.url+"#"+rule.published_value)==1);
  }
  assert(codes.size()==meters+ruleCount);
  assert(webSocket.sent.front()=="millis#0");
  for(const auto &message:webSocket.sent)
    assert(message=="millis#0" || codes.count(message.substr(0,message.find('#'))));
  std::cout<<"HTTP "<<codes.size()<<"/"<<meters+ruleCount<<", initial WS meters "
           <<webSocket.sent.size()-ruleCount-1<<"/"<<meters<<", rules "<<ruleCount<<std::endl;
}
int main(){
  ReSender sender;
  _firstModel=&sender;
  DynamicJsonDocument doc(4096);
  assert(!sender.socketValuesPage(doc,0));
  ReSenderMod rules[64];
  for(unsigned i=0;i<64;i++){
    rules[i].id=i;
    if(i)rules[i-1].link=&rules[i];
    rules[i].appendVal(doc);
  }
  assert(doc.overflowed());
  doc.clear();
  sender.model=rules;
  assert(!sender.socketValuesPage(doc,64));
  assert(sender.socketValuesPage(doc,11) && doc.isNull());
  assert(sender.socketValuesPage(doc,12) && doc.isNull());
#ifdef ESP8266
  static_assert(sizeof(ValueCodeBuffer)==sizeof(void*), "large buffer on stack");
  rejectArray=true;
  main_values();
  assert(server.status==503 && server.out.empty());
  assert(!sendInitialSocketValues(1) && webSocket.sent.empty());
  rejectArray=false;
#else
  static_assert(sizeof(ValueCodeBuffer)==256*sizeof(String), "unexpected code capacity");
#endif
  main_values();
  assert(server.status==200 && !server.stopped);
  DynamicJsonDocument result(65536);
  assert(!deserializeJson(result, server.out));
  assert(result.size()==62);
  assert(sendInitialSocketValues(1));
  assert(webSocket.sent.size()==65 && webSocket.sent[0]=="millis#0");
  unsigned index=0, sent=1;
  for(unsigned i=0;i<64;i++){
    if(i==11 || i==12)continue;
    auto group=result[index++];
    assert(group["title"]=="Test "+std::to_string(i));
    assert(group["href"]=="/#rule-"+std::to_string(i));
    if(i==2){
      assert(group["data"].size()==3);
      for(unsigned j=0;j<3;j++){
        assert(group["data"][j]["type"]=="in.digital");
        assert(webSocket.sent[sent++]=="channel."+std::to_string(j)+"#"+std::to_string(j));
      }
    } else {
      assert(group["code"]=="rule."+std::to_string(i) && group["val"]==i);
      assert(webSocket.sent[sent++]=="rule."+std::to_string(i)+"#"+std::to_string(i));
    }
  }
  stress(15,1,0,64);
  stress(1,0,0,3);
  stress(20,0,0,64);
  stress(0,20,0,64);
  stress(20,0,1,35);
  stress(20,0,1,36);
  stress(20,0,1,37);
}
'''.replace('socketValuesPage(PAGE', 'socketValuesPage(' + page).replace(
    'BUFFER_CODE', buffer).replace('HTTP_CODE', http).replace('HANDLER_CODE', handler).replace('SOCKET_CODE', snapshot)
default_page = base[base.index('  virtual bool socketValuesPage'):base.index('  virtual String valStr')]
code = code.replace('DEFAULT_PAGE', default_page).replace('METER_CODE', meters).replace(
    'APPEND_CODE', append.replace('String(index)', 'to_string(index)'))
with TemporaryDirectory() as tmp:
    for platform in ['ESP8266', 'ESP32']:
        run(['g++', '-std=c++17', '-O2', '-D' + platform, '-I',
             root / '.pio/libdeps/industrial_panel_eth01/ArduinoJson/src',
             '-x', 'c++', '-', '-o', tmp+'/test'], input=code, text=True, check=True)
        run([tmp+'/test'], check=True, cwd=tmp)
print('PASS: ReSender 64 rules, empty pages, groups, HTTP and WebSocket order')
