"""Compare real ReSender page traversal in HTTP and the initial socket snapshot."""
from pathlib import Path
from subprocess import run
from tempfile import TemporaryDirectory

root = Path(__file__).resolve().parents[1]
base = (root / 'src/base/base_module.h').read_text()
socket = (root / 'src/base/local_tasks.h').read_text()
rules = (root / 'src/module/resender.h').read_text()
pre = (root / 'src/base/base_module_pre.h').read_text()
buffer = pre[pre.index('struct ValueCodeBuffer {'):pre.index('bool sendValModelResponse(')]
web = (root / 'src/base/web_server.h').read_text()
handler = web[web.index('void main_values()'):web.index('#ifdef WEB_REBOOT', web.index('void main_values()'))]
page = rules.split('  bool socketValuesPage(', 1)[1].split('\n  }', 1)[0]
http = base[base.index('class ValueResponseWriter'):base.index('bool valueTreeHasCode(')]
http = (http.replace('legacy.startsWith("[") && legacy.endsWith("]")',
                     "legacy.front() == '[' && legacy.back() == ']'")
        .replace('type.replace(".didgi", ".digital");', 'for (size_t pos; (pos=type.find(".didgi"))!=String::npos;) type.replace(pos,6,".digital");'))
snapshot = socket[socket.index('bool initialSocketCodeSeen('):socket.index('void ModelSetLocalStart(String adress')]
# Keep ArduinoJson's std::string adapter for all existing values. Only the
# frame under construction needs Arduino String's checked allocation API.
snapshot = snapshot.replace('String message;', 'FrameString message;', 1)
# Use the firmware parameter tables and formatters, with Arduino String constructors
# mapped to host formatting. The backing arrays model up to 20 devices.
meters = ''
for file, model, prefix, stop in [('tac11xx', 'TACModel', 'TAC11xx', 'class TACModel'),
                                  ('kws_306l', 'KWS306LModel', 'KWS306L', '#define KWS306L_PARAM_MODE_REALTIME')]:
    source = (root / ('src/module/' + file + '.h')).read_text()
    meters += source[source.index('#define ' + prefix + '_GET_INT'):source.index(stop)]
    body = source[source.index('bool ' + model + '::socketValuesPage('):source.index('void ' + model + '::dataIn(')]
    meters += 'struct ' + model + ' : Meter { const String *valueTableTitle() override { return &name; } bool socketValuesPage(JsonDocument&,size_t) override; };\n'
    meters += body.replace('String(', 'formatValue(')
rule = (root / 'src/module/reSender/base.h').read_text()
page_method = rule[rule.index('  virtual bool appendValPage'):rule.index('  static bool hasLocalCycle(')]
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
struct FrameString : String {
  bool reserve(unsigned n) { String::reserve(n); return true; }
  bool concat(const char *s) { append(s); return true; }
  bool concat(char c) { push_back(c); return true; }
  bool concat(const String &s) { append(s); return true; }
};
#include "signal_address.h"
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
String formatValue(int n){return to_string(n);}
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
  byte mode=1;
  String name="Rule", url, publish_unit="W", published_value;
  SignalAddress addr_out="lout";
  byte index=0;
  void appendVal(JsonDocument &root);
  JsonObject valueGroup(JsonDocument &root);
  void valueRoute(JsonObject data, const String &code, const SignalAddress &address);
  PAGE_METHOD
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
bool valueTreeRemoveDuplicateCodes(JsonVariant, ValueCodeBuffer&);
HTTP_CODE
HANDLER_CODE
SOCKET_CODE
// Verify every code, coordinate and value against the configured inputs.
// A 4 KiB page streams one cell at a time, even for 20 meters.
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
  assert(webSocket.sent.size()==1+meters+ruleCount);
  for (auto table : doc.as<JsonArray>())
    for (auto cell : table["data"].as<JsonArray>()) {
      if (!cell.containsKey("code")) continue;
      String value=cell["val"].is<const char*>() ? cell["val"].as<String>() : formatValue(cell["val"].as<float>());
      String message=cell["code"].as<String>()+"#"+value;
      assert(std::count(webSocket.sent.begin(),webSocket.sent.end(),message)==1);
    }
  std::set<String> received;
  for (const auto &message:webSocket.sent)
    assert(received.insert(message.substr(0,message.find('#'))).second);
  for (const auto &id:codes) assert(received.count(id));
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
  static_assert(sizeof(ValueCodeBuffer)<=2*sizeof(void*), "large buffer on stack");
  rejectArray=true;
  main_values();
  assert(server.status==503 && server.out.empty());
  assert(!sendInitialSocketValues(1) && webSocket.sent.empty());
  rejectArray=false;
#else
  static_assert(sizeof(ValueCodeBuffer)<=4100, "unexpected code capacity");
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
  struct BadPage : BaseModule {
    String legacy;
    String valStr() override {return legacy;}
    void val(JsonDocument &root) override {
      root["code"]="partial";
      root["val"]=1;
      root["title"]=String(5000,'x');
    }
  } bad;
  _firstModel=&bad;
  webSocket.sent.clear();
  assert(!sendInitialSocketValues(1));
  assert(webSocket.sent.size()==1 && webSocket.sent[0]=="millis#0");
  const String prefix="{\"title\":\""+String(5000,'x')+"\",\"val\":";
  for (const String &input : std::vector<String>{"", "{", "{\"title\":\""+String(5000,'x')+"\"",
                                                prefix+"[1,2}", prefix+"}", prefix+"1e}", prefix+"[0,,2]}",
                                                prefix+"01}", prefix+"1.}", prefix+"[1,]}", prefix+"1}{}",
                                                prefix+"\"\\q\"}", prefix+"true,}"}) {
    bad.legacy=input;
    server.out.clear();
    server.stopped=false;
    main_values();
    assert(server.stopped && server.out=="[");
  }
  server.stopped=false;
  server.out.clear();
  bad.legacy=prefix+R"([0,-1.25e+02,3E-4,"\u1234\n\"}",true,false,null,{},[]]})";
  main_values();
  assert(!server.stopped && server.out=="["+bad.legacy+"]");
  for(int n:{2,255,256,257,840,904}){
    bad.legacy=R"({"data":[)";
    for(int j=0;j<n;++j)
      bad.legacy+="{\"code\":\"gpio."+to_string(j)+"\",\"type\":\"in.didgi\",\"units\":\"V\",\"val\":"+(j?"0":"null")+"},";
    bad.legacy+=R"({"code":"gpio.0","val":1},{"code":"gpio.1","val":2}]})";
    server.out.clear();
    main_values();
    DynamicJsonDocument result(262144);
    assert(!server.stopped && !deserializeJson(result,server.out));
    auto data=result[0]["data"].as<JsonArray>();
    assert(data[0]["type"]=="in.digital" && data[0]["unit"]=="V" && !data[0].containsKey("units"));
    assert(data.size()==size_t(n+2) && !data[n].containsKey("code") && !data[n+1].containsKey("val"));
    webSocket.sent.clear();
    assert(sendInitialSocketValues(1) && webSocket.sent.size()==size_t(n+1));
    for(int j=0;j<n;++j)
      assert(webSocket.sent[j+1]=="gpio."+to_string(j)+(j?"#0":"#null"));
  }
  stress(15,1,0,64);
  stress(1,0,0,3);
  stress(20,0,0,64);
  stress(0,20,0,64);
  stress(20,0,1,35);
  stress(20,0,1,36);
  stress(20,0,1,37);
}
'''.replace('PAGE_METHOD', page_method).replace('socketValuesPage(PAGE', 'socketValuesPage(' + page).replace(
    'BUFFER_CODE', buffer).replace('HTTP_CODE', http).replace('HANDLER_CODE', handler).replace('SOCKET_CODE', snapshot)
default_page = base[base.index('  virtual bool socketValuesPage'):base.index('  virtual String valStr')]
code = code.replace('DEFAULT_PAGE', default_page).replace('METER_CODE', meters).replace(
    'APPEND_CODE', append.replace('String(index)', 'to_string(index)'))
# Exercise the actual catalogue formatters with controlled state and exact JSON.
catalogue = r'''
struct RSMinMaxModel : ReSenderMod { float v_out=1.5; void getVal(JsonDocument&); };
struct RSFadeModel : ReSenderMod { long values_t=-12; void getVal(JsonDocument&); };
struct RSTrimMeanModel : ReSenderMod { float value_out=2.5; void getVal(JsonDocument&); };
struct RSTDSModel : ReSenderMod { float tds=100.5; void getVal(JsonDocument&); };
struct RSNTCModel : ReSenderMod { bool valid=true; float calc_r=22.5, calc_t=23.5; void getVal(JsonDocument&); };
struct RSDiferent : ReSenderMod { String result="1.25"; float val_left=3.5,val_right=2.25;
  SignalAddress out_left="mleft", out_right="nright"; void getVal(JsonDocument&); };
struct RSInterruptsModel : ReSenderMod {
  byte chenal_count=13, mehod=1, values_method[13]={};
  bool status=true;
  String last_out="4.00", last_ch_out[13];
  SignalAddress values_out[13];
  byte channelId(byte i){return i+5;}
  bool appendValPage(JsonDocument&, size_t&);
  void getVal(JsonDocument&);
  void writeValues(JsonDocument&, byte, byte);
};
'''
for filename, start in [('min_max', 'void RSMinMaxModel::getVal('), ('fade', 'void RSFadeModel::getVal('),
                        ('trim_mean', 'void RSTrimMeanModel::getVal('), ('tds', 'void RSTDSModel::getVal('),
                        ('ntc', 'void RSNTCModel::getVal('), ('diferent', 'void RSDiferent::getVal('),
                        ('interrupts', 'bool RSInterruptsModel::appendValPage(')]:
    source = (root / f'src/module/reSender/{filename}.h').read_text()
    catalogue += '\n' + source[source.index(start):].replace('String(index)', 'to_string(index)').replace('String(channelId(i))', 'to_string(channelId(i))').replace('String(i)', 'to_string(i)')
catalogue += r'''
void testCatalogue(){
  auto check=[](auto& model, const char *expected){
    model.name="Rule"; model.index=7; model.url="rewriter";
    DynamicJsonDocument doc(4096);
    model.getVal(doc);
    String actual;
    serializeJson(doc,actual);
    assert(actual==expected);
  };
  RSMinMaxModel scale;
  RSFadeModel fade;
  RSTrimMeanModel trim;
  RSTDSModel tds;
  RSNTCModel ntc;
  RSDiferent diff;
  RSInterruptsModel interrupt;
  check(scale,R"([{"title":"Rule 7","href":"/#rewriter","type":"in.analog","val":1.5,"code":"rewriter","mqtt":"lout"}])");
  check(fade,R"([{"title":"Rule 7","href":"/#rewriter","type":"in.analog","val":-12,"code":"rewriter","mqtt":"lout"}])");
  check(trim,R"([{"title":"Rule 7","href":"/#rewriter","type":"in.analog","val":2.5,"code":"rewriter","mqtt":"lout"}])");
  check(tds,R"([{"title":"Rule 7","href":"/#rewriter","type":"in.analog","val":100.5,"code":"rewriter.u","mqtt":"lout"}])");
  check(ntc,R"([{"title":"Rule 7","href":"/#rewriter","data":[{"type":"in.didgi","title":"valid","val":255,"code":"rewriter.valid"},{"type":"in.analog","title":"R","val":22.5,"unit":"Ohm","code":"rewriter.u"},{"type":"in.analog","title":"temperature","val":23.5,"code":"rewriter","mqtt":"lout"}]}])");
  check(diff,R"([{"title":"Rule 7","href":"/#rewriter","data":[{"type":"in.analog","val":"1.25","code":"rewriter.val","mqtt":"lout"},{"type":"in.analog","val":3.5,"code":"rewriter.left","mqtt":"mleft"},{"type":"in.analog","val":2.25,"code":"rewriter.right","mqtt":"nright"}]}])");
  interrupt.values_method[0]=1; interrupt.last_ch_out[0]="1.00"; interrupt.values_out[0]="mfirst";
  interrupt.values_method[12]=1; interrupt.last_ch_out[12]="2.00"; interrupt.values_out[12]="elast";
  check(interrupt,R"([{"title":"Rule 7","href":"/#rewriter","data":[{"type":"in.didgi","val":255,"code":"rewriter.st"},{"type":"in.analog","val":"4.00","code":"rewriter.val","mqtt":"lout"},{"type":"in.analog","val":"1.00","code":"rewriter.ch_0","mqtt":"mfirst"},{"type":"in.analog","val":"2.00","code":"rewriter.ch_12","mqtt":"elast"}]}])");
  DynamicJsonDocument page(4096);
  size_t index=0;
  assert(interrupt.appendValPage(page,index) && page[0]["data"].size()==3);
  page.clear(); index=1;
  assert(interrupt.appendValPage(page,index) && page[0]["data"].size()==1 && page[0]["data"][0]["code"]=="rewriter.ch_12");
  page.clear(); interrupt.values_method[12]=0;
  assert(interrupt.appendValPage(page,index) && page.isNull());
  index=2;
  assert(!interrupt.appendValPage(page,index) && index==0);
}
'''
code = code.replace('int main(){', catalogue + '\nint main(){\n  testCatalogue();', 1)
if __name__ == '__main__':
    with TemporaryDirectory() as tmp:
        for platform in ['ESP8266', 'ESP32']:
            run(['g++', '-std=c++17', '-O2', '-D' + platform, '-I',
                 root / '.pio/libdeps/industrial_panel_eth01/ArduinoJson/src', '-I', root / 'src/base',
                 '-x', 'c++', '-', '-o', tmp+'/test'], input=code, text=True, check=True)
            run([tmp+'/test'], check=True, cwd=tmp)
    print('PASS: ReSender 64 rules, empty pages, groups, HTTP and WebSocket order')

    eth = code.split('int main(){')[0].replace('#define ETHERNET_ONLY', """
#define ETH_PHY_TYPE 1
#define NETWORK_PRIORITY_ETH_ONLY 2
struct Config { String ssid="name", rssi="-52"; int network_priority=2; } config;
String networkPriorityToString(int){return "eth";}
""") + r'''
int main(){
  struct Logs : BaseModule {
    String valStr() override {assert(false);return "";}
  } logs;
  logs.url="logs";
  _firstModel=&logs;
  for(int priority:{1,2}){
    config.network_priority=priority;
    webSocket.sent.clear();
    assert(sendInitialSocketValues(1));
    std::vector<String> expected={"wifi#name"};
    if(priority==1) expected.push_back("rssi#-52");
    expected.push_back("millis#0");
    expected.push_back("network_priority#eth");
    assert(webSocket.sent==expected);
    _firstModel=nullptr;
    server.filter.clear();
    server.out.clear();
    main_values();
    DynamicJsonDocument result(4096);
    assert(!server.stopped && !deserializeJson(result,server.out));
    auto values=result[0]["data"].as<JsonArray>();
    assert(values.size()==expected.size());
    size_t i=0;
    for(auto item:values)
      assert(item["code"].as<String>()+"#"+item["val"].as<String>()==expected[i++]);
    _firstModel=&logs;
  }
}
'''
    with TemporaryDirectory() as tmp:
        run(['g++', '-std=c++17', '-O2', '-DESP32', '-I',
             root / '.pio/libdeps/industrial_panel_eth01/ArduinoJson/src', '-I', root / 'src/base',
             '-x', 'c++', '-', '-o', tmp+'/test'], input=eth, text=True, check=True)
        run([tmp+'/test'], check=True, cwd=tmp)
    print('PASS: Ethernet, Wi-Fi and logs')
