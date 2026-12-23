"""Single rule HTTP form, RAM files and local dispatch only."""
from pathlib import Path
from tempfile import TemporaryDirectory
import subprocess
from test_resender_group import HTTP
from test_resender_dispatch import ROOT, program, part

src = ROOT / 'src'
host = program(src).split('int main()')[0]
host = host.replace('  int toInt()', '''
  bool startsWith(String s) const { return find(s)==0; }
  String substring(size_t i) const { return substr(i); }
  void replace(String a,String b) { auto i=find(a); if(i!=npos) std::string::replace(i,a.size(),b); }
  int toInt()''')
host = host.replace('struct MemoryFS {','String backup; bool cannotRead=false; struct MemoryFS {')
host = host.replace('return path == primary && !stored.empty();','return path==primary+".bak" ? !backup.empty() : path==primary && !stored.empty();')
host = host.replace('assert(path == primary ||', '''if(path==primary+".bak") return {&backup,0};
    if(path==primary && cannotRead) return {nullptr,0};
    assert(path == primary ||''')
host = host.replace('bool saveRules(', 'String name; bool config_http(String); bool config_http_root(){return false;} bool saveRules(')
http = HTTP.replace('  int args()', '''
  int method() { return 1; }

  String arg(String key) {
    for (auto &item:fields) if (item.first==key) return item.second;
    return "";
  }
  int args()''')
http = '#define HTTP_POST 1\n' + http
methods = part(src/'module/reSender/base.h','bool ReSenderMod::isArrParam','void ReSenderMod::appendVal')
handler = part(src/'module/resender.h','bool ReSender::config_http(String','bool ReSender::canReplaceGroup(bool& wrapped)')
cases = r'''
int main() {
  ReSender group{nullptr};
  stored=R"([{"type":1,"addr":"la","param":"{\"addr_out\":\"lb\",\"future\":123}"},{"type":1,"addr":"lc","param":{"extra":42,"addr_out":"ld"}}])";
  DynamicJsonDocument doc(5000);
  assert(!deserializeJson(doc,stored));
  auto rows=doc.as<JsonArray>();
  group.init(rows);
  const String before=stored;
  server.fields={{"id","0"},{"type","1"},{"addr_out","lx"}};
  for (String id : {"256","0x","-1",""}) {
    server.fields[0].second=id;
    server.status=0;
    assert(group.config_http("/rewriter-0-1") && server.status==400 && stored==before);
  }
  server.fields[0].second="0";
  server.status=0;
  assert(group.config_http("/rewriter-0-257") && server.status==400 && stored==before);
  server.status=0;
  assert(group.config_http("/rewriter-0-2") && server.status==400 && stored==before);
  backup=R"([{"type":1,"addr":"la","param":{"addr_out":"lold"}}])";
  cannotRead=true;
  server.status=0;
  assert(group.config_http("/rewriter-0-1") && server.status==409 && stored==before);
  group.dataIn("la","7");
  expect({"lb=7"});
  cannotRead=false;
  for (auto f:{OPEN,SHORT_WRITE,TRUNCATE,CORRUPT,READ,RENAME,OK}) {
    fault=f;
    server.status=0;
    assert(group.config_http("/rewriter-0-1"));
    assert(server.status==(f==OK?200:500));
    if(f!=OK) assert(stored==before);
    group.dataIn("la","8");
    expect({f==OK?"lx=8":"lb=8"});
  }
  assert(!deserializeJson(doc,stored));
  assert(doc[1]["param"]["extra"]==42);
  DynamicJsonDocument decoded(1024);
  assert(!deserializeJson(decoded,doc[0]["param"].as<const char*>()));
  assert(decoded["future"]==123 && decoded["addr_out"]=="lx");
  server.fields.push_back({"disabled","1"});
  for (int disabled : {1,0}) {
    server.fields.back().second = String(disabled);
    server.status=0;
    assert(group.config_http("/rewriter-0-1") && server.status==200);
    assert(!deserializeJson(doc,stored));
    rows=doc.as<JsonArray>();
    assert(group.init(rows));
    assert(group.model->disabled()==bool(disabled));
    group.dataIn("la","8");
    if (disabled) expect({});
    else expect({"lx=8"});
  }
  server.fields.pop_back();
  stored=R"([{"type":1,"addr":"la","param":{}},{"type":1,"addr":"lc","param":")"+String(8500,'q')+R"("}])";
  assert(!deserializeJson(doc, "[]"));
  DynamicJsonDocument loader(10000);
  assert(!deserializeJson(loader,stored));
  server.fields.push_back({"val",String(2000,'x')});
  const String large=stored;
  server.status=0;
  assert(group.config_http("/rewriter-0-1") && server.status==500 && stored==large);
  group.dataIn("la","8");
  expect({"lx=8"});
  auto pause = [&](String duration, int code) {
    server.fields={{"id","0"},{"pause_s",duration}};
    server.status=0;
    assert(group.config_http("/rewriter-0-1") && server.status==code && stored==large);
  };
  pause("86401",400);
  pause("-2",400);
  testNow = UINT32_MAX-500;
  pause("1",200);
  testNow+=999;
  group.model->run();
  group.dataIn("la","8");
  expect({});
  testNow++;
  group.model->run();
  group.dataIn("la","8");
  expect({"lx=8"});
  pause("-1",200);
  testNow+=100000000;
  group.model->run();
  group.dataIn("la","8");
  expect({});
  pause("0",200);
  group.dataIn("la","8");
  expect({"lx=8"});
  server.fields={{"id","0"},{"type","1"},{"disabled","1"}};
  stored="[]";
  server.status=0;
  assert(group.config_http("/rewriter-0-1") && server.status==409 && stored=="[]");
  delete group.model;
  std::cout<<"Single form: failures, extensions and conflict passed"<<std::endl;
}
'''
with TemporaryDirectory() as tmp:
    binary=Path(tmp)/'single'
    subprocess.run(['g++','-std=c++11','-I',ROOT/'.pio/libdeps/industrial_panel_eth01/ArduinoJson/src','-x','c++','-','-o',binary],
                   input=host+http+"using std::isfinite;\n"+methods+handler+cases, text=True,check=True)
    subprocess.run([binary],cwd=tmp,check=True)
