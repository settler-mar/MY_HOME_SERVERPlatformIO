"""Host checks for BaseModule dispatch, /values compatibility and code limits."""
from pathlib import Path
from subprocess import run
from tempfile import TemporaryDirectory

root = Path(__file__).resolve().parents[1]
base = (root / 'src/base/base_module.h').read_text()
dispatch = base[base.index('void sensorModel('):base.index('bool valueTreeHasCode(')]
archive = base[base.index('void loopInitAddrArhive('):base.index('String localAddrBase')]
# Map the four Arduino String operations to std::string for this host test.
dispatch = (dispatch.replace('group.substring(1, group.length() - 1)', 'group.substr(1, group.length() - 2)')
            .replace('legacy.startsWith("[") && legacy.endsWith("]")', "legacy.front() == '[' && legacy.back() == ']'")
            .replace('type.replace(".didgi", ".digital");', '''
              for (size_t i = 0; (i = type.find(".didgi", i)) != String::npos; i += 8)
                type.replace(i, 6, ".digital");''')
            .replace('if (knownCodes[i] == code)', 'if ((++comparisons, knownCodes[i] == code))'))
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
  bool ready = false;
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
unsigned comparisons;
void normalizeValueTree(JsonVariant);
void valueTreeRemoveDuplicateCodes(JsonVariant, String*, uint16_t&);
#define TIME_MODULE_CALL(hook, call) call
DISPATCH
ARCHIVE
String response(BaseModule *first,bool filtered=false){
  DynamicJsonDocument root(4096);
  bool emitted=false;
  server.out.clear();
  String codes[256];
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
  comparisons=0;
  auto result=response(&a);
  assert(result.substr(1,a.legacy.size())==a.legacy);
  assert(comparisons==64*63/2);
  DynamicJsonDocument decoded(131072);
  assert(!deserializeJson(decoded, result));
  assert(decoded.size()==65 && decoded[0]["data"].size()==380);
  for(unsigned n: {255u,256u,257u,380u,444u,840u}){
    String keys[256];
    uint16_t count=0;
    comparisons=0;
    auto add=[&](unsigned j){
      root.clear();
      root["code"]=j<380 ? "tac11xx."+std::to_string(j/19)+"."+std::to_string(j%19)
                         : "recalc_"+std::to_string(j-380);
      valueTreeRemoveDuplicateCodes(root.as<JsonVariant>(),keys,count);
      return root.containsKey("code");
    };
    for(unsigned i=0;i<n;i++)assert(add(i));
    assert(count==min(n,256u));
    assert(comparisons==count*(count-1)/2+(n-count)*256);
    printf("%u codes, %u comparisons, %u stored\n",n,comparisons,count);
    assert(!add(0));
    assert(add(n-1)==(n>256));
  }
}
'''.replace('DISPATCH', dispatch).replace('ARCHIVE', archive)
with TemporaryDirectory() as tmp:
    run(['g++', '-std=c++17', '-O2', '-I', root / '.pio/libdeps/industrial_panel_eth01/ArduinoJson/src',
         '-x', 'c++', '-', '-o', tmp+'/test'], input=code, text=True, check=True)
    run([tmp+'/test'], check=True, cwd=tmp)
print('PASS: dispatcher, response, filtering, legacy fallback, code limits')
