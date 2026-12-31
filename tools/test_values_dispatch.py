"""Host checks for BaseModule dispatch, /values compatibility and code limits."""
from pathlib import Path
from subprocess import run
from tempfile import TemporaryDirectory

root = Path(__file__).resolve().parents[1]
base = (root / 'src/base/base_module.h').read_text()
pre = (root / 'src/base/base_module_pre.h').read_text()
buffer = pre[pre.index('struct ValueCodeBuffer {'):pre.index('bool sendValModelResponse(')]
dispatch = base[base.index('void sensorModel('):base.index('bool valueTreeHasCode(')]
archive = base[base.index('void loopInitAddrArhive('):base.index('LocalRoute localAddrBase')]
# Map the four Arduino String operations to std::string for this host test.
dispatch = (dispatch.replace('group.substring(1, group.length() - 1)', 'group.substr(1, group.length() - 2)')
            .replace('legacy.startsWith("[") && legacy.endsWith("]")', "legacy.front() == '[' && legacy.back() == ']'")
            .replace('type.replace(".didgi", ".digital");', '''
              for (size_t i = 0; (i = type.find(".didgi", i)) != String::npos; i += 8)
                type.replace(i, 6, ".digital");''')
            )
code = r'''
#include <ArduinoJson.h>
#include <cassert>
#include <chrono>
#include <string>
#include <cstdio>
#include <vector>
using String = std::string;
using std::min;
struct Print {
  virtual size_t write(uint8_t) = 0;
};
struct {
  String out;
  bool hasArg(String name) {return name == "b";}
  void sendContent(const char *ptr, size_t len) {out.append(ptr, len);}
} server;
struct BaseModule {
  BaseModule *link = nullptr;
  String id, legacy;
  bool ready = false, uniquePages = false;
  std::vector<String> pages;
  static String visits;
  String get_url(){return id;}
  BaseModule *next(){return link;}
  bool sensor(){visits+=id;return ready;}
  void loop(){visits+=id;}
  virtual void loopFast(){visits+=id;}
  void loopSecond(){visits+=id;}
  void render(){visits+=id;}
  void initAddrArhive(){visits+=id;}
  void menuItem(JsonDocument&){visits+=id;}
  bool config_http(String path){visits+=id;return path==id;}
  bool json(String path){return config_http(path);}
  void haDiscovery(bool remove){assert(remove);visits+=id;}
  const String *valueTableTitle(){return nullptr;}
  bool uniqueValuesPage(size_t){return uniquePages;}
  String valStr(){return legacy;}
  bool socketValuesPage(JsonDocument& doc, size_t page){
    if(page >= pages.size()) return false;
    assert(!deserializeJson(doc,pages[page]));
    return true;
  }
  void val(JsonDocument &doc){visits+=id;socketValuesPage(doc,0);}
};
String BaseModule::visits;
BaseModule *_firstModel,*_lastSensor;
const size_t webValuesCapacity=4096;
BUFFER_CODE
void normalizeValueTree(JsonVariant);
bool valueTreeRemoveDuplicateCodes(JsonVariant, ValueCodeBuffer&);
#define TIME_MODULE_CALL(hook, call) call
DISPATCH
ARCHIVE
String response(BaseModule *first,bool filtered=false){
  DynamicJsonDocument root(4096);
  bool emitted=false;
  server.out.clear();
  ValueCodeBuffer codes;
  assert(sendValModelResponse(first,filtered,emitted,root,codes));
  return "["+server.out+"]";
}
void checkVisits(String expected){
  assert(BaseModule::visits==expected);
  BaseModule::visits.clear();
}
struct IdleModule : BaseModule { void loopFast() override {} };
__attribute__((noinline)) void idleCost(BaseModule *first,unsigned count){
  using Clock = std::chrono::steady_clock;
  auto start = Clock::now();
  for(unsigned i=0;i<100000;i++)loopModelFast(first);
  auto ns = std::chrono::duration_cast<std::chrono::nanoseconds>(Clock::now()-start).count();
  printf("%u empty hooks: %.1f ns/pass on host\n",count,ns/100000.0);
}
int main(){
  IdleModule empty[64];
  for(unsigned n: {1u, 16u, 32u, 64u}){
    for(unsigned i=1;i<n;i++)empty[i-1].link=empty+i;
    idleCost(empty,n);
  }
  BaseModule a,b,c;
  _firstModel=&a;
  a.id="a";b.id="b";c.id="c";a.link=&b;b.link=&c;
  sensorModel(nullptr);assert(_lastSensor==&a);checkVisits("");
  b.ready=true;sensorModel(&a);assert(_lastSensor==&c);checkVisits("ab");
  sensorModel(&c);assert(_lastSensor==&a);checkVisits("c");
  c.ready=true;sensorModel(&c);assert(_lastSensor==&a);checkVisits("c");
  loopModel(&a);loopModelFast(&a);loopSecondModel(&a);renderModel(&a);
  haDiscoveryModel(&a,true);loopInitAddrArhive(&a);
  DynamicJsonDocument root(4096);
  navModel(&a,root);valModel(&a,root);checkVisits("abcabcabcabcabcabcabcabc");
  assert(httpModel(&a,"b") && jsonModel(&a,"a") && !httpModel(&a,"x"));
  checkVisits("abaabc");
  assert(!httpModel(nullptr,"a") && !jsonModel(nullptr,"a") && response(nullptr)=="[]");
  a.legacy=R"({"code":"x","val":0,"type":"in.didgi","units":"V"})";
  b.pages={R"([{"code":"x","val":1,"type":"in.analog"}])",R"([{"code":"y","val":2}])"};
  assert(valModelStr(&a,true)==R"({"code":"x","val":1,"type":"in.analog"},)");
  assert(response(&a)==R"([{"code":"x","val":0,"type":"in.digital","unit":"V"},{"type":"in.analog"},{"code":"y","val":2}])");
  assert(response(&a,true)==R"([{"code":"x","val":1,"type":"in.analog"},{"code":"y","val":2}])");
  // The fallback must preserve a large manually generated legacy table byte for byte.
  a.legacy="{\"code\":\"x\",\"title\":\""+String(5000,'a')+"\"}";
  assert(response(&a)=="["+a.legacy+R"(,{"code":"x","val":1,"type":"in.analog"},{"code":"y","val":2}])");
  // One oversized table and several small rule pages exercise different paths.
  String table=R"({"tpl":"table","data":[)";
  for(int i=0;i<20;i++){
    for(int j=-1;j<18;j++){
      if(i||j>=0)table+=",";
      String key=j<0 ? "online."+std::to_string(i) : std::to_string(i)+"."+std::to_string(j);
      table+="{\"code\":\"tac11xx."+key+"\",\"type\":\"in.analog\",\"val\":1}";
    }
  }
  a.legacy=table+"]}";
  b.pages.clear();
  for(unsigned i=0;i<64;i++)
    b.pages.push_back("[{\"code\":\"recalc_"+std::to_string(i)+"\",\"val\":1}]");
  auto result=response(&a);
  assert(result.substr(1,a.legacy.size())==a.legacy);
  DynamicJsonDocument decoded(131072);
  assert(!deserializeJson(decoded, result));
  assert(decoded.size()==65 && decoded[0]["data"].size()==380);
  for(unsigned n: {255u,256u,257u,380u,444u,840u}){
    ValueCodeBuffer keys;
      auto add=[&](unsigned j){
      root.clear();
      root["code"]=j<380 ? "tac11xx."+std::to_string(j/19)+"."+std::to_string(j%19)
                         : "recalc_"+std::to_string(j-380);
      assert(valueTreeRemoveDuplicateCodes(root.as<JsonVariant>(),keys));
      return root.containsKey("code");
    };
    for(unsigned i=0;i<n;i++)assert(add(i));
    printf("%u codes, %u bytes stored\n",n,keys.used);
    for(unsigned j=0;j<n;j++)assert(!add(j));
  }
  // Large pages whose codes are unique do not consume the shared duplicate buffer.
  a.legacy=R"({"code":"legacy.unique","val":1})";
  b.pages.clear();
  b.uniquePages=true;
  c.pages={R"([{"code":"legacy.unique","val":2}])"};
  for(unsigned dev=1;dev<=16;dev++){
    for(unsigned first=1;first<=63;first+=8){
      String page="[";
      for(unsigned channel=first;channel<first+8 && channel<=63;channel++){
        for(auto kind: {"param","cmd"}){
          if(page!="[")page+=",";
          page+="{\"code\":\"my_485.dev"+std::to_string(dev)+"."+kind+std::to_string(channel)+"\",\"val\":1}";
        }
      }
      b.pages.push_back(page+"]");
    }
  }
  result=response(&a);
  DynamicJsonDocument large(300000);
  assert(!deserializeJson(large,result));
  assert(large.size()==2017);
  assert(large[2016]["code"]=="my_485.dev16.cmd63");
  ValueCodeBuffer dictionary;
  for (auto key: {"ab","a","abcdef","abc","abd","b","beta","xyz","xy","x"}) {
    assert(dictionary.add(key));
    assert(!dictionary.add(key));
  }
  for (int i=0;i<4096 && !dictionary.full;i++)
    dictionary.add(("long.test.code."+std::to_string(i)).c_str());
  assert(dictionary.full);
}
'''.replace('BUFFER_CODE',buffer).replace('DISPATCH', dispatch).replace('ARCHIVE', archive)
with TemporaryDirectory() as tmp:
    run(['g++', '-std=c++17', '-O2', '-DENABLE_UNIQUE_VALUE_PAGES', '-I', root / '.pio/libdeps/industrial_panel_eth01/ArduinoJson/src',
         '-x', 'c++', '-', '-o', tmp+'/test'], input=code, text=True, check=True)
    run([tmp+'/test'], check=True, cwd=tmp)
print('PASS: dispatcher, response, filtering, legacy fallback, code limits')
