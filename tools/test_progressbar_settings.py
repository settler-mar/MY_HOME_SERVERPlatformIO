"""Actual-source Progressbar tests with RAM filesystem and recorded publications."""
import argparse
import json
from pathlib import Path
from tempfile import TemporaryDirectory
import subprocess

from test_settings_storage import ROOT, base, host, part

fixture = r'''
using byte = uint8_t;
using boolean = bool;
#define maxLineCount 30
#define elif else if
struct BaseModule { String name, url; virtual void dataIn(const String&, const String&) {} };
void to_debug(int, const char*) {}
void to_debug(int, const char*, const char*) {}
long StringToInt(String value) { return strtol(value.c_str(),nullptr,10); }
float StringToFloat(const String& value) { return atof(value.c_str()); }
long StringHEXToInt(String value) {
  long result=0;
  for (char c: value) {
    if (c>='0' && c<='9') result=result*16+c-'0';
    else if (c>='a' && c<='f') result=result*16+c-'a'+10;
    else if (c>='A' && c<='F') result=result*16+c-'A'+10;
  }
  return result;
}
struct Event { String prefix; unsigned index; String value; };
std::vector<Event> published;
void pub_value(const String& prefix, byte index, String value) {
  published.push_back({prefix,index,value});
}
enum Method { HTTP_GET, HTTP_POST };
struct Request {
  Method verb=HTTP_GET;
  std::vector<std::pair<String,String>> fields;
  String body;
  int status=0;
  Method method() { return verb; }
  int args() { return fields.size(); }
  String argName(int i) { return fields.at(i).first; }
  String arg(int i) { return fields.at(i).second; }
  String arg(const String& name) {
    for (auto& f: fields) if (f.first==name) return f.second;
    return "";
  }
  bool hasArg(const String& name) {
    for (auto& f: fields) if (f.first==name) return true;
    return false;
  }
  void send(int code, const char*, String data) { status=code; body=data; }
} server;
bool shortResponse=false;
template<class... Args> size_t serializeModelJson(Args&&... args) {
  return serializeJson(std::forward<Args>(args)...);
}
size_t serializeModelJson(DynamicJsonDocument& doc, String& out) {
  size_t size=serializeJson(doc,out);
  if (shortResponse && size) { out.resize(out.size()-1); return size-1; }
  return size;
}
#define serializeJson serializeModelJson
'''
common = r'''
const String path="/config/progressbar-0.json", url="/progressbar-0";
const String legacy=R"JSON({"addr_out":"m/legacy/out","addr_br":"m/legacy/br","mqtt_status":"lclock.timestamp","br":"7","led_cnt":8,"addr":["e/old/input"],"mode":["1"],"mode_min":["0"],"mode_max":[100],"color_min":[255],"color_max":[256],"color_val":[-1]})JSON";
DynamicJsonDocument response(16384);
void get() { server.verb=HTTP_GET; server.fields.clear(); }
void post(std::initializer_list<std::pair<String,String>> fields) { server.verb=HTTP_POST; server.fields=fields; }
void request(Progressbar& d,int code) {
  server.status=0;
  assert(d.config_http(url));
  if (server.status!=code) std::cerr<<"Expected "<<code<<", got "<<server.status<<": "<<server.body<<"\n";
  assert(server.status==code && !deserializeJson(response,server.body));
}
void row(const String& route="e/old/input", bool oldKeys=false, const String& min="0",
         const String& max="100",const String& cmin="ff",const String& cmax="100",const String& cval="") {
  const String suffix=oldKeys ? "" : "[]";
  for(auto f: std::initializer_list<std::pair<String,String>>{{"mode",route},{"mode_mode","1"},
      {"mode_min",min},{"mode_max",max},{"mode_cmin",cmin},{"mode_cmax",cmax},{"mode_cval",cval}})
    server.fields.push_back({f.first+suffix,f.second});
}
void setup(const String& data=legacy, bool page=true) {
  disk.clear(); published.clear();
  if (!data.empty()) disk[path]=data;
  if (page) disk["/pages_base/progressbar.json"]=schema;
}
'''
baseline = r'''
int main() {
  setup(legacy,false);
  Progressbar d(0);
  unsigned count=writes;
  get(); server.fields={{"id","progressbar"},{"addr_out","m/legacy/out"},{"addr_br","m/legacy/br"},
      {"mqtt_status","lclock.timestamp"},{"br","8"},{"led_cnt","8"}};
  row(); request(d,200);
  if (disk[path]!=legacy || writes!=count) {
    std::cerr<<"FAIL: GET id changes persistent settings\n";
    return 1;
  }
  std::cout<<"PASS: GET id read-only\n";
}
'''
checks = r'''
void assertRows(const String& route="e/old/input") {
  assert(response["addr_out"]=="m/legacy/out" && response["addr_br"]=="m/legacy/br");
  assert(response["mode"].size()==1 && response["mode"][0]==route && response["mode_mode"][0]==1);
  assert(response["mode_cmin"][0]=="ff" && response["mode_cmax"][0]=="100" && response["mode_cval"][0]=="");
  assert(response["mode_min"][0]==0 && response["mode_max"][0]==100);
}
void routes() {
  setup(); Progressbar d(0,"Progress Test");
  DynamicJsonDocument page(4096);
  assert(!deserializeJson(page,disk["/pages/progressbar-0.json"]));
  assert(page["title"]=="Progress Test" && page["url"]==url && page["ports"]==true);
  unsigned count=writes;
  get(); server.fields={{"id","progressbar"},{"br","99"}};
  request(d,200); assertRows();
  assert(response["br"]==7 && writes==count && disk[path]==legacy && published.empty());
  post({{"id","progressbar"},{"addr_out","m/legacy/out"},{"addr_br","m/legacy/br"},{"br","7"},{"led_cnt","8"}});
  row("e/old/input",true); request(d,200); assertRows();
  assert(disk[path]==legacy && writes==count && published.empty());
  post({{"br","11"}}); request(d,200); assertRows();
  assert(response["br"]==11 && writes==count+1 && published.empty());
  DynamicJsonDocument saved(16384);
  assert(loadJsonFile(path,saved));
  assert(saved["addr"][0]=="e/old/input" && saved["color_min"][0]==255 && saved["color_val"][0]==-1);
  assert(disk[path].find("[-701,")!=String::npos && disk[path].find("[-702,")!=String::npos);
  Progressbar reload(0,"Progress Test");
  get(); request(reload,200); assertRows(); assert(response["br"]==11);
  post({}); row("lclock.timestamp",false,"0","100","#FF","0x100","-1");
  request(d,200); assertRows("lclock.timestamp");
  assert(published.empty());
  post({{"clear_progress_modes","1"}}); request(d,200);
  assert(response["mode"].size()==0 && response["addr_out"]=="m/legacy/out" && published.empty());
  d.dataIn("lclock.timestamp","100"); assert(published.empty());
  Progressbar empty(0,"Progress Test"); get();request(empty,200);assert(response["mode"].size()==0);
}
void failures() {
  setup(); Progressbar d(0); auto before=disk;
  unsigned count=writes;
  for(auto fields: std::vector<std::vector<std::pair<String,String>>>{
    {{"br","256"}},{{"br","-1"}},{{"br","x"}},{{"br","1"},{"br","2"}},
    {{"led_cnt","0"}},{{"led_cnt","256"}},{{"led_cnt","-1"}},{{"led_cnt","2x"}},
    {{"addr_out","m/other"}},{{"addr_br","m/other"}},{{"mqtt_status",String("x\0y",3)}},
    {{"clear_progress_modes","0"}},{{"clear_progress_modes","1"},{"clear_progress_modes","1"}},
    {{"mode","a"}},{{"mode_cmax","a"}},{{"mode_mode","1"}},{{"id","x"},{"id","y"}}
  }) { server.verb=HTTP_POST;server.fields=fields;request(d,400); }
  for (const String& bad: {"nan","inf","1x","1e9999","-"}) {
    post({});row("e/old/input",false,bad);request(d,400);
  }
  for (const String& bad: {"-2","ffz","80000000","0x","#"}) {
    post({});row("e/old/input",false,"0","100",bad);request(d,400);
  }
  post({});row("e/old/input",false,"100","100");request(d,400);
  post({});row("e/old/input",false,"101","100");request(d,400);
  post({{"clear_progress_modes","1"}});row();request(d,400);
  post({});for(int i=0;i<31;i++)row();request(d,400);
  assert(disk==before && writes==count && published.empty());
  post({{"br","15"}});
  shortResponse=true;request(d,500);shortResponse=false;
  failOpen=true;request(d,500);failOpen=false;
  full=true;request(d,500);full=false;
  for(int failure:{1,2}) { failRename=renames+failure;request(d,500);assert(disk==before); }
  assert(disk==before && published.empty());
  get();request(d,200);assertRows(); assert(response["br"]==7);
  post({});for(int i=0;i<30;i++)row("e/mode/"+std::to_string(i));request(d,200);
  assert(response["mode"].size()==30 && published.empty());
  Progressbar reload(0);get();request(reload,200);assert(response["mode"].size()==30);
  std::cout<<"30 rows packed bytes: "<<disk[path].size()<<"\n";
  post({});for(int i=0;i<30;i++)row("m/"+std::to_string(i)+String(186,'x'));
  request(d,200);assert(response["mode"].size()==30);
  Progressbar longest(0);get();request(longest,200);assert(response["mode"].size()==30);
  std::cout<<"30 long routes packed bytes: "<<disk[path].size()<<"\n";
  post({{"br","0"}});request(longest,200);assert(response["br"]==0);
  auto longBefore=disk;
  post({{"mqtt_status",String(7000,'x')}});request(longest,500);assert(disk==longBefore);
}
void recovery() {
  setup("!");disk[path+".bak"]=legacy;
  Progressbar d(0);get();request(d,200);assertRows();
  unsigned count=writes;
  post({{"br","7"}});request(d,200);
  assert(writes==count+1 && disk[path+".bak"]==legacy && disk[path]!="!");
  for (const String& bad: {"!","[]",R"({"led_cnt":0})",R"({"addr":["e/x"],"mode":[1]})",R"({"addr":["e/x"],"mode":[1],"mode_min":[1],"mode_max":[1],"color_min":[0],"color_max":[0],"color_val":[0]})"}) {
    setup(bad);disk[path+".bak"]="!";Progressbar invalid(0);
    count=writes;get();request(invalid,409);post({{"br","2"}});request(invalid,409);
    invalid.dataIn("m/modes/status","1");assert(writes==count && published.empty() && disk[path]==bad);
  }
  setup("");Progressbar absent(0);get();request(absent,200);
  assert(response["mode"].size()==0 && response["led_cnt"]==8 && !disk.count(path));
  absent.dataIn("m/modes/status","1");assert(published.empty());
}
void runtime() {
  setup();Progressbar d(0);
  BaseModule& module = d;
  module.dataIn("e/unknown/input","50");assert(published.empty());
  module.dataIn("e/old/input","50");
  // The old output route and brightness protocol remain unchanged. A configured
  // cmax is enabled even when cval is disabled; all 8 LEDs are addressed.
  assert(published.size()==16);
  for (unsigned i=0;i<8;i++) {
    assert(published[2*i].prefix=="m/legacy/br" && published[2*i].index==i && published[2*i].value=="7");
    assert(published[2*i+1].prefix=="m/legacy/out" && published[2*i+1].index==i && published[2*i+1].value=="7");
  }
  published.clear(); d.dataIn("e/old/input","50");assert(published.empty());
  post({{"led_cnt","255"}});request(d,200);assert(published.empty());
  d.dataIn("e/old/input","51");assert(published.size()==510);
  for(auto e:published)assert(e.index<255);
  published.clear();post({});row("e/new/input",false,"0","100","ff","","a");request(d,200);assert(published.empty());
  d.dataIn("e/old/input","50");assert(published.empty());
  d.dataIn("e/new/input","100");assert(published.size()==510);
  published.clear();d.dataIn("lclock.timestamp","-1");assert(published.empty());
  post({{"led_cnt","1"}});request(d,200);assert(published.empty());
  d.dataIn("e/new/input","0");assert(published.size()==2 && published[0].index==0 && published[1].index==0);
  published.clear();
  post({{"led_cnt","8"}});row("e/new/input",false,"-3e38","3e38","ff","","");request(d,200);
  d.dataIn("e/new/input","1");
  assert(published.size()==12);
  for(unsigned i=0;i<4;i++)assert(published[2*i].index==i && published[2*i].value=="7");
  for(unsigned i=0;i<4;i++)assert(published[8+i].index==i+4 && published[8+i].value=="0");
}
int main() { routes();failures();recovery();runtime();std::cout<<"PASS Progressbar settings and runtime\n"; }
'''
if __name__=='__main__':
    parser=argparse.ArgumentParser()
    parser.add_argument('--baseline',action='store_true')
    args=parser.parse_args()
    page=ROOT/'data/pages_base/progressbar.json'
    schema=json.loads(page.read_text())
    if not args.baseline:
        assert schema['ports'] is True
        assert not any(f['name']=='led_d' for f in schema['data'])
        assert all(f['type']=='text' for f in schema['data'] if f['name'] in ('addr_out','addr_br'))
        assert next(f for f in schema['data'] if f['name']=='mqtt_status')['direction']=='in'
        assert next(f for f in schema['types']['progress_mode'] if f['name']=='@parent')['direction']=='in'
    source=host.split('#include "storage_status.h"')[0].replace('int(disk[path][pos++])','int((unsigned char)disk[path][pos++])')
    source+=part(base/'config_f.h','inline bool loadJsonFile','\n#endif')
    source+=part(base/'define.h','#ifndef loadStr','#ifndef serverGetArrInt')
    source+=fixture+part(base/'helpers.h','void setMaxListLen','void setParamToInput')
    source+=f'const char* schema=R"JSON({page.read_text()})JSON";\n'
    source+=part(ROOT/'src/module/progressbar.h','class Progressbar','void Progressbar_Model_init()')
    for token in ('pin','0','br','settings.br'):
        source=source.replace(f'String({token})',f'std::to_string({token})')
    with TemporaryDirectory() as tmp:
        binary=Path(tmp)/'test'
        subprocess.run(['g++','-std=c++11','-fsanitize=undefined','-fno-sanitize-recover=all','-I',base,'-I',
                        ROOT/'.pio/libdeps/industrial_panel_eth01/ArduinoJson/src','-x','c++','-','-o',binary],
                       input=source+common+(baseline if args.baseline else checks),text=True,check=True)
        subprocess.run([binary],cwd=tmp,check=True)
