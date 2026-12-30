"""Single rule HTTP form, RAM files and local dispatch only."""
from pathlib import Path
from tempfile import TemporaryDirectory
import subprocess
from test_resender_group import HTTP
from test_resender_dispatch import ROOT, program, part

src = ROOT / 'src'
host = program(src).split('int main()')[0]
# Exercise the firmware queue, including cancellation and millis() rollover.
host = host.replace('void pub_value_t(String addr, String val) { calls.push_back(addr + "=" + val); }', """
bool useQueue = false;
namespace publication { void pub_value_t(String, byte, String); }
void pub_value(String addr, String val) { calls.push_back(addr + "=" + val); }
void pub_value_t(String addr, String val) {
  if (useQueue) publication::pub_value_t(addr,255,val);
  else pub_value(addr,val);
}
""")
start = host.index('void delaySendCancel(')
end = host.index('}', host.index('void delaySendAdd(')) + 1
host = host[:start] + 'struct PublicationLock {};\n' + (src/'base/delaySend.h').read_text() + host[end:]
host = host.replace('void ModelSetLocalStart(String, String) {}', """
std::vector<String> localCodes;
std::vector<String> localValues;
void ModelSetLocalStart(String code, String value) {localCodes.push_back(code);localValues.push_back(value);}
void ModelSetLocalStart(String code, int) {localCodes.push_back(code);}
""")
host += 'using std::isfinite;\n' + (src/'module/reSender/logic.h').read_text() + '\n'
host += (src/'module/reSender/interrupts.h').read_text() + '\n' + (src/'module/reSender/diferent.h').read_text() + '\n'
host += '#include <algorithm>\n#define VCC 3.3f\n#define T_PERIOD 1\n'
for model in ('min_max', 'trim_mean', 'ntc', 'fade'):
    host += (src/f'module/reSender/{model}.h').read_text() + '\n'
host = host.replace('  int toInt()', '''
  explicit String(float value, int decimals = 2) {
    char result[48];
    snprintf(result,sizeof(result),"%.*f",decimals,value);
    assign(result);
  }
  explicit String(unsigned value) : std::string(std::to_string(value)) {}
  explicit String(long value) : std::string(std::to_string(value)) {}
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
  {
    RSMinMaxModel scale("lin",0,3);
    RSTrimMeanModel filter("lin",1,14);
    RSNTCModel temperature("lin",2,11);
    RSFadeModel fade("lin",3,5);
    ReSenderMod *rules[]={&scale,&filter,&temperature,&fade};
    for (auto *rule : rules) {
      String code="rewriter-0-"+String(rule->getType())+":id="+String(rule->getIndex());
      rule->setUrl(code);
      for (int publish:{0,1}) {
        String config=R"({"mode":1,"param":1,"addr_out":"l)"+code+R"(","publish_value":)"+String(publish);
        assert(rule->setParams(config+R"(,"delay":0})"));
        rule->dataIn("lin",publish ? "3":"1");
        rule->run();
        assert(std::count(localCodes.begin(),localCodes.end(),code)==1);
        expect({});
        DynamicJsonDocument values(2048);
        rule->appendVal(values);
        JsonObject result=values[0].as<JsonObject>();
        if (result.containsKey("data")) result=result["data"][2].as<JsonObject>();
        assert(result["code"]==code && result["mqtt"].as<String>()=="l"+code);
        localCodes.clear();
        assert(rule->setParams(config+R"(,"delay":25})"));
        rule->dataIn("lin",publish ? "4":"2");
        rule->run();
        assert(std::count(localCodes.begin(),localCodes.end(),code)==0 && calls.empty());
        testNow+=26;
        delaySendLoopStart();
        assert(calls.size()==1 && calls.front().startsWith("l"+code+"="));
        calls.clear();
        localCodes.clear();
      }
    }
    localValues.clear();
    ReSenderMod direct("lin",4,1);
    direct.setUrl("rewriter-0-1:id=4");
    assert(direct.setParams(R"({"addr_out":"lrewriter-0-1:id=4","delay":25,"publish_value":1})"));
    RSInterruptsModel interrupt("lin",1,9);
    interrupt.setUrl("rewriter-0-9:id=1");
    assert(interrupt.setParams(R"({"addr_out":"lrewriter-0-9:id=1.val","delay":25,"mode":1,"mehod":3,
      "values":["lin"],"values_out":["lrewriter-0-9:id=1.ch_0"],"values_method":[1],"values_mode":[1]})"));
    RSDiferent diff("lin",2,10);
    diff.setUrl("rewriter-0-10:id=2");
    assert(diff.setParams(R"({"addr_out":"lrewriter-0-10:id=2.val","delay":25,
      "out_left":"lrewriter-0-10:id=2.left","out_right":"lrewriter-0-10:id=2.right"})"));
    direct.dataIn("lin","7");
    interrupt.dataIn("lin","7");
    diff.dataIn("lin","7");
    assert(localCodes == std::vector<String>{"rewriter-0-9:id=1.st"});
    expect({});
    testNow += 26;
    delaySendLoopStart();
    expect({"lrewriter-0-1:id=4=7","lrewriter-0-9:id=1.val=255","lrewriter-0-9:id=1.ch_0=0.00",
            "lrewriter-0-10:id=2.val=0.00","lrewriter-0-10:id=2.left=7.00","lrewriter-0-10:id=2.right=7.00"});
    localCodes.clear();
    useQueue=true;
    direct.dataIn("lin","1");
    direct.dataIn("lin","0");
    delaySendAdd(25,"m/other","1");
    delaySendAdd(25,"m/other","0");
    testNow += 26;
    delaySendLoopStart();
    publication::pub_value_t_send();
    expect({"lrewriter-0-1:id=4=1","lrewriter-0-1:id=4=0","m/other255=0"});
    assert(direct.setParams(R"({"addr_out":"lrewriter-0-1:id=4","delay":25,"publish_value":0})"));
    direct.dataIn("lin","1");
    direct.dataIn("lin","0");
    assert(localCodes.empty());
    testNow+=26;
    delaySendLoopStart();
    publication::pub_value_t_send();
    expect({"lrewriter-0-1:id=4=1","lrewriter-0-1:id=4=0"});
    localValues.clear();
    assert(direct.setParams(R"({"addr_out":"lrewriter-0-1:id=4","delay":0,"publish_value":0})"));
    direct.dataIn("lin","1");
    direct.dataIn("lin","0");
    assert((localValues == std::vector<String>{"1","0"}));
    publication::pub_value_t_send();
    expect({});
    useQueue=false;
    localCodes.clear();
    assert(direct.setParams(R"({"addr_out":"lgpio.2","publish_value":0,"delay":0})"));
    direct.dataIn("lin","8");
    expect({"lgpio.2=8"});
    assert(localCodes == std::vector<String>{"rewriter-0-1:id=4"});
    localCodes.clear();
    localValues.clear();
    assert(direct.setParams(R"({"addr_out":"lrewriter-0-1:id=4","delay":0,"publish_value":1})"));
    direct.dataIn("lin","1");
    direct.dataIn("lin","0");
    assert((localValues == std::vector<String>{"1","0"}));
    assert(diff.setParams(R"({"addr_out":"lrewriter-0-10:id=2.val","delay":0,
      "out_left":"lrewriter-0-10:id=2.left","out_right":"lrewriter-0-10:id=2.right"})"));
    diff.dataIn("lin","3");
    assert(localCodes.size()==5 && localCodes.back()=="rewriter-0-10:id=2.right");
    expect({});
    localCodes.clear();
    assert(direct.setParams(R"({"addr_out":"m/other","publish_value":1,"delay":0})"));
    direct.dataIn("lin","8");
    expect({"m/other=8"});
    assert(localCodes == std::vector<String>{"rewriter-0-1:id=4"});
  }
  {
    RSInterruptsModel trigger("lin",7,9);
    trigger.setUrl("rewriter-0-9:id=7");
    auto *diff = new RSDiferent("laux",8,10);
    trigger.next(diff);
    diff->setUrl("rewriter-0-10:id=8");
    assert(trigger.setParams(R"({"addr_out":"lmain","mehod":1,"values":["lsample"],"values_out":["laux"]})"));
    assert(diff->setParams(R"({"addr_out":"lexternal","out_left":"lin"})"));
    assert(ReSenderMod::hasLocalCycle(&trigger));
    assert(diff->setParams(R"({"addr_out":"lexternal","out_left":"lsample","out_right":"lother","input2":"lother"})"));
    assert(!ReSenderMod::hasLocalCycle(&trigger));
    for (String suffix : {".val",".left",".right"}) {
      RSDiferent self("lrewriter-0-10:id=12"+suffix,12,10);
      self.setUrl("rewriter-0-10:id=12");
      assert(self.setParams(R"({"addr_out":"lother"})"));
      assert(ReSenderMod::hasLocalCycle(&self));
    }
    for (String suffix : {".st",".val",".ch_0",".ch_1",".ch_01"}) {
      RSInterruptsModel self("lrewriter-0-9:id=7"+suffix,7,9);
      self.setUrl("rewriter-0-9:id=7");
      assert(self.setParams(R"({"mehod":1,"values":["la","lb"],"values_out":["","lx"]})"));
      assert(ReSenderMod::hasLocalCycle(&self)==(suffix!=".ch_1" && suffix!=".ch_01"));
    }
  }
  {
    RSDiferent side("lin",0,10);
    RSLogicModel logic("lin",0,16);
    for (auto *rule : {static_cast<ReSenderMod*>(&side), static_cast<ReSenderMod*>(&logic)}) {
      String type = String(rule->getType());
      rule->setUrl("rewriter-0-"+type+":id=0");
      assert(rule->setParams(R"({"addr_out":"lx","input2":"lu"})"));
      ReSender candidate{rule};
      stored=R"([{"type":)"+type+R"(,"addr":"lin","param":{"addr_out":"lx","input2":"lu"}}])";
      const String old=stored;
      server.fields={{"id","0"},{"type",type},{"addr_out","lx"},{"rs_revision",ruleRevision(candidate.url)}};
      if (rule==&side) server.fields.push_back({"out_right","lin"});
      else server.fields.push_back({"input2","lx"});
      server.status=0;
      assert(candidate.config_http("/rewriter-0-"+type) && server.status==400 && stored==old);
      assert(!ReSenderMod::hasLocalCycle(rule));
    }
    server.status=0;
  }
  ReSender group{nullptr};
  stored=R"([{"type":1,"addr":"la","param":"{\"addr_out\":\"lb\",\"future\":123}"},{"type":1,"addr":"lc","param":{"extra":42,"addr_out":"ld"}}])";
  DynamicJsonDocument doc(5000);
  assert(readStored(doc));
  auto rows=doc.as<JsonArray>();
  group.init(rows);
  const String before=stored;
  server.fields={{"id","0"}};
  assert(group.config_http("/rewriter-0-1") && server.status==200);
  DynamicJsonDocument response(2048);
  assert(!deserializeJson(response,server.response));
  String revision = response["rs_revision"].as<String>();
  assert(revision.length()==8);
  server.fields={{"id","0"},{"type","1"},{"addr_out","lx"},{"rs_revision",revision}};
  server.status=0;
  server.fields[2].second="la";
  assert(group.config_http("/rewriter-0-1") && server.status==400 && stored==before);
  server.fields[2].second="lx";
  {
    stored=R"([{"type":1,"addr":"la","param":{"addr_out":"lb"}},{"type":1,"addr":"lx","param":{"addr_out":"la"}}])";
    assert(readStored(doc));
    auto chain=doc.as<JsonArray>();
    assert(group.init(chain));
    const String saved=stored;
    server.fields[3].second=ruleRevision(group.url);
    server.fields.push_back({"delay","25"});
    server.status=0;
    assert(group.config_http("/rewriter-0-1") && server.status==400 && stored==saved);
    group.dataIn("la","7");
    expect({"lb=7"});
    server.fields.pop_back();
    stored=R"([{"type":1,"addr":"la","param":{"addr_out":"lx"}},{"type":1,"addr":"lx","param":{"addr_out":"la"}},{"type":1,"addr":"ly","param":{"addr_out":"ly"}}])";
    assert(readStored(doc));
    auto legacy=doc.as<JsonArray>();
    assert(group.init(legacy));
    group.dataIn("la","7");
    expect({});
    server.fields[3].second=ruleRevision(group.url);
    server.fields.push_back({"disabled","1"});
    server.status=0;
    assert(group.config_http("/rewriter-0-1") && server.status==200 && group.model->disabled());
    server.fields[3].second=ruleRevision(group.url);
    server.fields[0].second="2";
    server.fields[2].second="ly";
    server.status=0;
    assert(group.config_http("/rewriter-0-1") && server.status==200 && group.model->next()->next()->disabled());
    server.fields[0].second="0";
    server.fields[2].second="lx";
    server.fields[3].second=ruleRevision(group.url);
    server.fields.back().second="0";
    const String off=stored;
    server.status=0;
    assert(group.config_http("/rewriter-0-1") && server.status==400 && stored==off && group.model->disabled());
    server.fields.pop_back();
    server.fields[3].second=revision;
    stored=before;
    assert(readStored(doc));
    rows=doc.as<JsonArray>();
    assert(group.init(rows));
  }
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
  {
    const auto fields=server.fields;
    server.fields={{"id","0"},{"type","1"},{"rs_revision",revision}};
    server.status=0;
    assert(group.config_http("/rewriter-0-1") && server.status==400 && stored==before);
    server.fields=fields;
    server.fields.push_back({"id","1"});
    server.status=0;
    assert(group.config_http("/rewriter-0-1") && server.status==400 && stored==before);
    server.fields=fields;
    server.fields.push_back({"if_v1[]","lsensor"});
    server.status=0;
    assert(group.config_http("/rewriter-0-1") && server.status==400 && stored==before);
    server.fields=fields;
  }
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
  assert(readStored(doc));
  assert(doc[1]["param"]["extra"]==42);
  DynamicJsonDocument decoded(1024);
  assert(!deserializeJson(decoded,doc[0]["param"].as<const char*>()));
  assert(decoded["future"]==123 && decoded["addr_out"]=="lx");
  assert(!decoded.containsKey("rs_revision"));
  {
    auto request = [&](int status) {
      server.fields[3].second=ruleRevision(group.url);
      const String prior=stored;
      server.status=0;
      assert(group.config_http("/rewriter-0-1") && server.status==status);
      if (status!=200) assert(stored==prior);
      assert(readStored(doc));
      assert(!deserializeJson(decoded,doc[0]["param"].as<const char*>()));
      assert(decoded["future"]==123 && !decoded.containsKey("clear_conditions"));
      assert(doc[1]["param"]["extra"]==42);
    };
    server.fields.push_back({"if_v1[]","1"});
    server.fields.push_back({"if_mode[]","="});
    server.fields.push_back({"if_v2[]","2"});
    request(200);
    assert(decoded["if_mode"].size()==1);
    const auto full=server.fields;
    for (int mask=1; mask<7; ++mask) {
      server.fields.resize(4);
      if (mask & 1) server.fields.push_back({"if_v1[]","2"});
      if (mask & 2) server.fields.push_back({"if_mode[]","!="});
      if (mask & 4) server.fields.push_back({"if_v2[]","1"});
      request(400);
    }
    server.fields=full;
    server.fields.push_back({"clear_conditions","1"});
    request(400);
    server.fields.resize(4);
    server.fields.push_back({"unit","V"});
    request(200);
    assert(decoded["if_v1"][0]=="1" && decoded["if_mode"][0]=="=" && decoded["if_v2"][0]=="2");
    group.dataIn("la","7");
    expect({});
    server.fields.back()={"clear_conditions[]","1"};
    request(400);
    server.fields.back()={"clear_conditions","0"};
    request(400);
    server.fields.back().second="1";
    for (String key:{"if_v1","if_v2[]","if_mode[]","clear_conditions"}) {
      server.fields.push_back({key,"1"});
      request(400);
      server.fields.pop_back();
    }
    request(200);
    assert(!decoded.containsKey("if_v1") && !decoded.containsKey("if_mode") && !decoded.containsKey("if_v2"));
    group.dataIn("la","7");
    expect({"lx=7"});
    rows=doc.as<JsonArray>();
    assert(group.init(rows));
    group.dataIn("la","8");
    expect({"lx=8"});
    server.fields.resize(4);
  }
  auto latest=stored;
  server.status=0;
  assert(group.config_http("/rewriter-0-1") && server.status==409 && stored==latest);
  server.fields.push_back({"disabled","1"});
  for (int disabled : {1,0}) {
    server.fields[3].second=ruleRevision(group.url);
    server.fields.back().second = String(disabled);
    server.status=0;
    assert(group.config_http("/rewriter-0-1") && server.status==200);
    assert(readStored(doc));
    rows=doc.as<JsonArray>();
    assert(group.init(rows));
    assert(group.model->disabled()==bool(disabled));
    group.dataIn("la","8");
    if (disabled) expect({});
    else expect({"lx=8"});
  }
  server.fields.pop_back();
  auto delayPost = [&](String value, int status, bool duplicate = false) {
    const String prior = stored;
    server.fields.resize(4);
    server.fields[3].second=ruleRevision(group.url);
    server.fields.push_back({"delay",value});
    if (duplicate) server.fields.push_back({"delay[]","25"});
    server.status=0;
    assert(group.config_http("/rewriter-0-1") && server.status==status);
    if (status!=200) assert(stored==prior);
  };
  delayPost("25",200);
  testNow = UINT32_MAX-10;
  group.dataIn("la","8");
  const unsigned priorWrites = writes;
  delayPost("25",200);
  assert(writes==priorWrites);
  testNow+=24;
  delaySendLoopStart();
  expect({});
  testNow++;
  delaySendLoopStart();
  expect({});
  testNow++;
  delaySendLoopStart();
  expect({"lx=8"});
  delaySendLoopStart();
  expect({});
  for (String bad : {"-1","1.5","25x","2147483648","nan","1e2"}) delayPost(bad,400);
  delayPost("25",400,true);
  delayPost("2147483647",200);
  delayPost("0",200);
  delayPost("",200);
  group.dataIn("la","8");
  expect({"lx=8"});
  server.fields.pop_back();
  stored=R"([{"type":1,"addr":"la","param":{}},{"type":1,"addr":"lc","param":")"+String(8500,'q')+R"("}])";
  assert(!deserializeJson(doc, "[]"));
  DynamicJsonDocument loader(10000);
  assert(readStored(loader));
  server.fields[3].second=ruleRevision(group.url);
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
  server.fields={{"id","0"},{"pause_status","1"}};
  server.status=0;
  assert(group.config_http("/rewriter-0-1") && server.status==200 && !group.model->paused());
  server.fields={{"id","0"},{"pause_s","2"},{"rs_revision",revision}};
  server.status=0;
  assert(group.config_http("/rewriter-0-1") && server.status==409 && !group.model->paused());
  server.fields.back().second=ruleRevision(group.url);
  server.status=0;
  assert(group.config_http("/rewriter-0-1") && server.status==200 && group.model->paused());
  pause("0",200);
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
  server.fields={{"id","0"},{"type","1"},{"disabled","1"},{"addr_out","lx"},{"rs_revision",revision}};
  stored="[]";
  server.status=0;
  assert(group.config_http("/rewriter-0-1") && server.status==409 && stored=="[]");
  stored="";
  server.status=0;
  backup="";
  assert(group.model->setParams(R"({"addr_out":"lx","if_v1":["1"],"if_mode":["="],"if_v2":["2"]})"));
  server.fields={{"id","0"},{"type","1"},{"addr_out","lx"},{"rs_revision",ruleRevision(group.url)}};
  assert(group.config_http("/rewriter-0-1") && server.status==200 && stored.length());
  assert(!deserializeJson(response,server.response));
  assert(response["if_v1"][0]=="1" && response["if_mode"][0]=="=" && response["if_v2"][0]=="2");
  delete group.model;
  std::cout<<"Single form: failures, extensions and conflict passed"<<std::endl;
}
'''
with TemporaryDirectory() as tmp:
    binary=Path(tmp)/'single'
    subprocess.run(['g++','-std=c++11','-I',ROOT/'.pio/libdeps/industrial_panel_eth01/ArduinoJson/src','-x','c++','-','-o',binary],
                   input=host+http+"using std::isfinite;\n"+methods+handler+cases, text=True,check=True)
    subprocess.run([binary],cwd=tmp,check=True)
