"""Host regression for the ReSender form. No board or network is required."""
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory

from test_resender_dispatch import ROOT, part, program


HTTP = r"""
void to_debug(int, const char*, const char*) {}
long StringToInt(String value) { return value.toInt(); }
struct Log { void println(int) {} } Serial;
using Fields = std::vector<std::pair<String, String>>;
struct Server {
  Fields fields;
  int status;
  String response;
  bool hasArg(String key) {
    for (const auto &item : fields)
      if (item.first == key) return true;
    return false;
  }
  int args() { return fields.size(); }
  String arg(int i) { return fields.at(i).second; }
  String argName(int i) { return fields.at(i).first; }
  void send(int code, const char*, String body) {
    assert(!status);
    status = code;
    response = body;
  }
} server;
"""

TEST = r"""
int main() {
  ReSender group{nullptr};
#ifdef ESP32
  const Fields snapshot = {{"editor","1"}};
  auto edit = [&](int method, Fields fields, int status, String result = "") {
    server.fields = fields;
    server.status = 0;
    server.verb = method;
    assert(group.config_http_root());
    if (server.status != status)
      std::cerr << "Editor HTTP " << server.status << " expected " << status << " " << server.response << std::endl;
    assert(server.status == status);
    if (status == 200) assert(server.response == "RS1\n" + result);
  };
  auto post = [](String before, String after) -> Fields {
    return {{"editor","1"}, {"editor_before",before}, {"editor_after",after}};
  };
  String first = R"([{"type":1,"addr":"la","param":"{\"addr_out\":\"lb\",\"future\":false}","extra":42}])";
  String second = R"({"version":12,"configs":[{"type":1,"addr":"la","param":{"addr_out":"lc","v":0}}]})";
  edit(HTTP_GET, snapshot, 200);
  edit(HTTP_POST, snapshot, 400);
  edit(HTTP_GET, post("",first), 400);
  edit(HTTP_POST, {{"editor","1"},{"id","rewriter-0"}}, 400);
  edit(HTTP_POST, {{"editor_before",""},{"editor_after",first},{"id","rewriter-0"}}, 400);
  edit(HTTP_POST, {{"editor","1"},{"editor_after",first},{"editor_after",first}}, 400);
  edit(HTTP_POST, post("[]",first), 409);
  for (const char *name : {"editor_before", "editor_after"}) {
    server.invalidArg = name;
    edit(HTTP_POST, post("",first), 503);
  }
  server.invalidArg = "";
  group.model = new ReSenderMod("ldefault", 0, 1);
  edit(HTTP_GET,snapshot,409);
  edit(HTTP_POST,post("",first),409);
  delete group.model;
  group.model = nullptr;
  for (String unknown : {String("["),String(R"([{"type":17,"addr":"la","param":{}}])")}) {
    stored = unknown;
    edit(HTTP_GET,snapshot,409);
    edit(HTTP_POST,post(unknown,first),409);
    assert(stored == unknown);
  }
  stored.clear();
  assert(stored.empty() && !group.model && !writes);
  failInitTest = true;
  edit(HTTP_POST,post("",first),500);
  assert(stored.empty() && !group.model && !writes);
  failInitTest = false;
  stored=first;
  edit(HTTP_GET, snapshot, 200, first);
  const String oldRevision=ruleRevision(group.url);
  edit(HTTP_POST, post(first,first), 200, first);
  assert(!writes && stored==first);
  stored.clear();
  edit(HTTP_POST, post("",first), 200, first);
  assert(stored!=first && ruleRevision(group.url)!=oldRevision);
  edit(HTTP_GET, snapshot, 200, first);
  edit(HTTP_POST, post(first,R"([{"type":1,"addr":"la","param":{"addr_out":"la"}}])"),400);
  auto old = group.model;
  assert(decodedRules(stored) == first && writes == 1);
  failInitTest = true;
  edit(HTTP_POST,post(first,second),500);
  assert(decodedRules(stored) == first && writes == 1 && group.model == old);
  group.dataIn("la","8");
  expect({"lb=8"});
  failInitTest = false;
  failReserve = true;
  edit(HTTP_GET, snapshot,503);
  edit(HTTP_POST, post(first,second),503);
  failReserve = false;
  edit(HTTP_POST, post("",second), 409);
  edit(HTTP_POST, post(first+" ",second), 409);
  edit(HTTP_POST, post(first,first), 200, first);
  for (const char *bad : {"","[","[]garbage","{}","[null]",R"([{"type":17,"addr":"la","param":{}}])",
                          R"([{"type":1,"addr":"la","param":"{"}])",R"([{"type":1,"addr":"la","param":[]}])",
                          R"([{"type":1,"addr":"la","param":"{} trailing"}])",
                          R"([{"type":1,"addr":"na","param":{}}])",
                          R"([{"type":15,"addr":"la","param":{"interval_ms":-1}}])",
                          R"([{"type":16,"addr":"la","param":{"input2":"nb"}}])"})
    edit(HTTP_POST, post(first,bad), 400);
  edit(HTTP_POST, post(first, String(2047,' ')+"[]"), 413);
  String expanded = "[";
  for (int i = 0; i < 8; i++) {
    if (i) expanded += ",";
    expanded += R"({"addr":"l)" + String(89,'a') + String(i) +
                R"(","type":9,"param":{"addr_out":"lb)" + String(i) + R"("}})";
  }
  edit(HTTP_POST, post(first,expanded + "]"),400);
  for (const char *key : {"codes", "codes_in", "codes_count", "codes_pause"}) {
    String morze = R"([{"addr":"la","type":8,"param":{")" + String(key) +
                   R"(":[1,2,3,4,5,6,7,8,9,10,11]}}])";
    edit(HTTP_POST, post(first,morze),400);
  }
  for (int type : {13,14}) {
    String large = R"([{"addr":"la","type":)" + String(type) +
                   R"(,"param":{"addr_out":"l)" + String(250,'x') + R"(","depth":8}}])";
    edit(HTTP_POST,post(first,large),400);
  }
  String extra = "[0";
  for (int i = 1; i < 128; i++) extra += ",0";
  for (int type : {3,5,6,7,8,9,10,11,12}) {
    String large = R"([{"addr":"la","type":)" + String(type) +
                   R"(,"param":{"extra":)" + extra + R"(],"addr_out":"lb"}}])";
    edit(HTTP_POST,post(first,large),400);
  }
  String eight = "[";
  for(int i=0; i<8; i++) eight += R"({"addr":"la","type":1,"param":{}},)";
  edit(HTTP_POST, post(first,eight+R"({"addr":"la","type":1,"param":{}}])"),400);
  backup = first;
  edit(HTTP_POST, post(first,second),409);
  backup.clear();
  temporary = first;
  edit(HTTP_POST, post(first,second),409);
  temporary.clear();
  assert(group.model == old && decodedRules(stored) == first && writes == 1);
  for (Fault failure : {OPEN, SHORT_WRITE, TRUNCATE, CORRUPT, READ, RENAME}) {
    fault = failure;
    edit(HTTP_POST, post(first,second),500);
    assert(group.model == old && decodedRules(stored) == first && temporary.empty());
  }
  fault = OK;
  edit(HTTP_POST, post(first,second),200,second);
  assert(decodedRules(stored) == second);
  group.dataIn("la","5");
  expect({"lc=5"});
  DynamicJsonDocument verify(10000);
  assert(readStored(verify));
  JsonArray restored = verify["configs"].as<JsonArray>();
  group.init(restored);
  group.dataIn("la","6");
  expect({"lc=6"});
  edit(HTTP_POST, post(second,first),200,first);
  assert(decodedRules(stored) == first);
  group.dataIn("la","7");
  expect({"lb=7"});
  eight.back() = ']';
  edit(HTTP_POST, post(first,eight),200,eight);
  String atLimit = first + String(2048-first.length(),' ');
  edit(HTTP_POST, post(eight,atLimit),200,atLimit);
  assert(stored.length()>2048);
  edit(HTTP_GET, snapshot,200,atLimit);
  edit(HTTP_POST, post(atLimit,"[]"),200,"[]");
  assert(!group.model && stored == "[]");
#endif
  DynamicJsonDocument reply(8192);
  auto request = [&](Fields fields, int expected, bool addRevision=true) {
    server.verb = fields.empty() ? HTTP_GET : HTTP_POST;
    if (!fields.empty() && addRevision) fields.push_back({"rs_revision",ruleRevision(group.url)});
    server.fields = fields;
    server.status = 0;
    assert(group.config_http_root());
    if (server.status != expected)
      std::cerr << "HTTP " << server.status << " expected " << expected << std::endl;
    assert(server.status == expected);
    assert(!deserializeJson(reply, server.response));
    if (expected == 200) assert(reply["rs_revision"] == ruleRevision(group.url));
    if (expected != 200) {
      assert(reply.containsKey("err"));
      assert(!reply.containsKey("mode"));
    }
  };
  Fields rows = {{"id","rewriter-0"}, {"mode_type[]","1"}, {"mode_type[]","1"},
                 {"mode[]","la"}, {"mode[]","lb"}, {"mode_param[]",R"({"addr_out":"lx"})"},
                 {"mode_param[]",R"({"addr_out":"ly"})"}};
  stored = "[]garbage";
  request(rows,409);
  assert(stored=="[]garbage");
  stored = R"({"configs":[]})";
  request(rows,200);
  DynamicJsonDocument wrapped(4096);
  assert(readStored(wrapped) && wrapped.size()==1 && wrapped["configs"].size()==2);
  assert(reply["configs"].size()==2 && reply["mode"].size()==2);
  auto savedRows=wrapped["configs"].as<JsonArray>();
  group.init(savedRows);
  group.dataIn("lb","2");
  expect({"ly=2"});
  request(rows,200);
  {
    const auto snapshot = stored;
    auto active = group.model;
    Fields wrong = rows;
    wrong.front().second="rewriter-1";
    request(wrong,400);
    wrong=rows;
    wrong.push_back({"id","rewriter-1"});
    request(wrong,400);
    wrong=rows;
    wrong.back().second=R"({"if_v1":["lsensor"]})";
    request(wrong,400);
    wrong=rows;
    wrong.back().second=R"({"rs_revision":"test"})";
    request(wrong,400);
    request({{"id","rewriter-0"}},400);
    request(rows,409,false);
    Fields stale=rows;
    request({},200);
    stale.push_back({"rs_revision",reply["rs_revision"].as<String>()});
    Fields changed=rows;
    changed.back().second=R"({"addr_out":"lz"})";
    request(changed,200);
    String latest=stored;
    active=group.model;
    request(stale,409,false);
    assert(latest==stored && active==group.model);
    request(rows,200);
    assert(snapshot==stored);
  }
  request({{"id","rewriter-0"}},400);
  assert(!stored.empty() && group.model);
  for (String extended : {
      R"({"configs":[{"type":1,"addr":"la","param":{"addr_out":"lb","extra":7}}]})",
      R"({"configs":[{"type":1,"addr":"la","param":{"addr_out":"lb"}}],"version":12})",
      R"({"version":12,"configs":[{"type":1,"addr":"la","tag":5,"param":{"addr_out":"lb","extra":7}}]})",
      R"([{"type":1,"addr":"la","tag":5,"param":{"addr_out":"lb"}}])",
      R"([{"type":1,"addr":"la","param":{"addr_out":"lb","extra":7}}])",
      R"([{"type":1,"addr":"la","param":"{\"addr_out\":\"lb\",\"extra\":7}"}])"}) {
    DynamicJsonDocument doc(4096);
    stored = extended;
    assert(readStored(doc));
    JsonArray entries = doc.is<JsonArray>() ? doc.as<JsonArray>() : doc["configs"].as<JsonArray>();
    group.init(entries);
    auto running = group.model;
    request({},200);
    String returned = reply["mode_param"][0].as<String>();
    unsigned count = writes;
    request({{"id","rewriter-0"},{"mode_type[]","1"},{"mode[]","la"},{"mode_param[]",returned}},409);
    request(rows,409);
    request({{"id","rewriter-0"}},400);
    assert(writes == count && stored == extended && group.model == running);
    group.dataIn("la","3");
    expect({"lb=3"});
  }
  stored = "[]";
  delete group.model;
  group.model = nullptr;
  request(rows, 200);
  request({}, 200);
  assert(reply["mode"].size() == 2 && reply["mode"][1] == "lb");
  const String before = stored;
  ReSenderMod *initial = group.model;
  Fields changed = rows;
  changed.back().second = R"({"addr_out":"lnew","extra":42})";
  for (Fault failure : {OPEN, SHORT_WRITE, TRUNCATE, CORRUPT, READ, RENAME}) {
    fault = failure;
    request(changed, 500);
    assert(before == stored && temporary.empty() && group.model == initial);
    request({}, 200);
    assert(reply["mode"].size() == 2);
    group.dataIn("lb", "9");
    expect({"ly=9"});
  }
  fault = OK;
  unsigned priorWrites = writes;
  request(rows, 200);
  assert(writes == priorWrites && group.model == initial);
  Fields cycle = rows;
  cycle[5].second = R"({"addr_out":"lb","delay":25})";
  cycle[6].second = R"({"addr_out":"la"})";
  request(cycle, 400);
  assert(stored == before && writes == priorWrites && group.model == initial);
  cycle = rows;
  cycle[2].second = "16";
  cycle[5].second = R"({"addr_out":"lx"})";
  cycle[6].second = R"({"input2":"lx","addr_out":"la","operation":1})";
  request(cycle, 400);
  assert(stored == before && writes == priorWrites && group.model == initial);
  cycle = rows;
  cycle[4].second = "lrewriter-0-1:id=0";
  cycle[5].second = R"({"addr_out":"lx","publish_value":1})";
  cycle[6].second = R"({"addr_out":"la"})";
  request(cycle, 400);
  assert(stored == before && writes == priorWrites && group.model == initial);
  Fields badDelay = rows;
  badDelay.back().second = R"({"addr_out":"ly","delay":-1})";
  request(badDelay, 400);
  assert(stored == before && group.model == initial);
  initial = group.model;
  for (int i : {6,4,2}) {
    Fields bad = rows;
    bad.erase(bad.begin() + i);
    request(bad, 400);
    assert(before == stored && group.model == initial);
    group.dataIn("lb", "9");
    expect({"ly=9"});
  }
  Fields corrupt = rows;
  corrupt.back().second = "{";
  request(corrupt, 400);
  assert(before == stored && group.model == initial);
  Fields morze = rows;
  morze[2].second = "8";
  morze.back().second = R"({"codes":[1,2,3,4,5,6,7,8,9,10,11]})";
  request(morze, 400);
  assert(before == stored && group.model == initial);
  ReSenderMod invalid("lmorze", 0, 8);
  invalid.loadParams(morze.back().second);
  assert(!invalid.enabled() && invalid.getParams() == morze.back().second);
  assert(invalid.setParams(R"({"codes":[1,2,3,4,5,6,7,8,9,10]})"));
  Fields overflow = rows;
  overflow.back().second = String(3200, 'x');
  request(overflow, 400);
  assert(before == stored && group.model == initial);

  failInitTest = true;
  request(changed,500);
  assert(stored == before && group.model == initial);
  group.dataIn("lb","4");
  expect({"ly=4"});
  failInitTest = false;
  request(changed, 200);
  assert(stored.find("extra") != String::npos);
  group.dataIn("lb", "9");
  expect({"lnew=9"});
  const String extended = stored;
  request(rows,409);
  assert(stored == extended);
  stored = before;
  // After a reset, load the saved array via the same init path.
  DynamicJsonDocument disk(10000);
  assert(readStored(disk));
  JsonArray reloaded = disk.as<JsonArray>();
  ReSender restarted{nullptr};
  restarted.init(reloaded);
  group.init(reloaded);
  restarted.dataIn("lb", "9");
  expect({"ly=9"});
  delete restarted.model;
  fault = RENAME;
  request(changed, 500);
  assert(stored == before && temporary.empty());
  group.dataIn("lb", "9");
  expect({"ly=9"});
  fault = OK;
  // The table may append two complete blank rows for new rules.
  rows.push_back({"mode[]", ""});
  rows.push_back({"mode_type[]", "1"});
  rows.push_back({"mode_param[]", ""});
  request(rows, 200);
  assert(reply["mode"].size() == 2 && stored == before);
  rows.push_back({"mode[]", ""});
  rows.push_back({"mode_type[]", "1"});
  rows.push_back({"mode_param[]", ""});
  request(rows, 200);
  assert(reply["mode"].size() == 2 && stored == before);
  request({{"id","rewriter-0"},{"mode","la"},{"mode_type","1"},{"mode_param",""}}, 200);
  assert(reply["mode"].size() == 1 && reply["mode"][0] == "la");
  request({{"id","rewriter-0"}}, 400);
  assert(group.model && stored != "[]");
  delete group.model;
  group.model=nullptr;
  stored="[]";
  Fields logic = {{"id","rewriter-0"}, {"mode_type[]","16"}, {"mode[]","ma"},
                  {"mode_param[]",R"({"addr_out":"lc","input2":"mb","check":"","delay":0,"val":"","unit":"","publish_value":0,"is_or":0})"}};
  Fields pair = logic;
  pair.insert(pair.end(),{{"mode_type[]","1"},{"mode[]","md"},{"mode_param[]",""}});
  topicRequests=0;
  failIndex = 1;
  request(pair,500);
  failIndex = -1;
  assert(!topicRequests && stored == "[]" && !group.model);
  fault = RENAME;
  request(logic,500);
  fault = OK;
  assert(!topicRequests && stored == "[]" && !group.model);
  request(logic,200);
  assert(topicRequests==1);
  MqttTopicSet collected; group.model->collectMqtt(collected);
  assert((collected.sources == std::vector<String>{"ma","mb"}));
  request({},200);
  logic.back().second = reply["mode_param"][0].as<String>();
  request(logic,200);
  auto previous = group.model;
  auto persisted = stored;
  unsigned previousWrites = writes;
  topicRequests=0;
  for (String fail : {"input2","addr_out"}) {
    failPort = fail;
    request(logic,500);
#ifdef ESP32
    edit(HTTP_POST,post(decodedRules(persisted),R"([{"type":16,"addr":"ma","param":{"addr_out":"ld","input2":"me"}}])"),500);
#endif
    assert(previous == group.model && stored == persisted && writes == previousWrites && !topicRequests);
  }
  failPort = "";
  group.dataIn("ma","1");
  group.dataIn("mb","1");
  expect({"lc=255"});
  request({{"id","rewriter-0"}},400);

  Fields many = {{"id","rewriter-0"}};
  for (int i = 0; i < 10; i++) {
    many.push_back({"mode[]", "lin" + std::to_string(i)});
    many.push_back({"mode_type[]", "1"});
    many.push_back({"mode_param[]", "{\"addr_out\":\"lout" + std::to_string(i) + "\"}"});
    if (i < 7) continue;
    request(many, 200);
    assert(reply["configs"].size() == size_t(i + 1));
    assert(reply["msg"] == "Data updated.");
    assert(reply["mode"].size() == size_t(i + 1));
    request({}, 200);
    assert(reply["mode"].size() == size_t(i + 1));
    assert(reply["mode"][i] == "lin" + std::to_string(i));
  }
  const String ten_rules = stored;
  Fields lastByte = many;
  lastByte.back().second = R"({"addr_out":"loutX"})";
  fault = CORRUPT;
  request(lastByte, 500);
  assert(stored == ten_rules && temporary.empty());
  fault = OK;
  group.dataIn("lin9", "17");
  expect({"lout9=17"});
  for (const char *invalid : {"15x","-1","1.0","17","0",""}) {
    many[2].second = invalid;
    request(many, 400);
    assert(stored == ten_rules);
  }
  request({}, 200);
  assert(reply["mode_type"][0] == 1);
  many[2].second = "01";
  for (int i = 10; i < 16; i++) {
    many.push_back({"mode[]", "lin" + std::to_string(i)});
    many.push_back({"mode_type[]", "1"});
    many.push_back({"mode_param[]", "{\"addr_out\":\"lout" + std::to_string(i) + "\"}"});
  }
  request(many, 200);
  assert(reply["id"] == "rewriter-0" && reply["msg"] == "Data updated.");
  assert(reply["configs"].size() == 16 && reply["configs"][0]["type"] == 1);
  assert(!reply.containsKey("mode") && !reply.containsKey("mode_param"));
  request({}, 500);
  request({{"id","rewriter-0"}}, 400);
  delete group.model;
  group.model = new ReSenderMod("la", 0, 1);
  assert(group.model->setParams(String("{\"addr_out\":\"") + String(4200,'a') + "\"}"));
  assert(group.model->getParams() == "");
  request({}, 500);
  delete group.model;
  group.model = new ReSenderMod(String(3200,'x'), 0, 1);
  request({}, 500);
  delete group.model;
  std::cout << "ReSender group OK" << std::endl;
}
"""


if __name__ == "__main__":
    src = ROOT / "src"
    host = program(src).split("int main()")[0]
    host = host.replace("bool saveRules(", "bool config_http_root(); bool config_http_editor(); bool saveRules(")
    host = host.replace("struct String :", "bool failReserve = false; struct String :")
    host = host.replace("  bool reserve(size_t n) { std::string::reserve(n); return true; }", "")
    host = host.replace("  int toInt()", """
  bool invalid = false;
  const char* c_str() const { return invalid ? nullptr : std::string::c_str(); }
  bool reserve(size_t bytes) {
    if (failReserve) return false;
    std::string::reserve(bytes);
    return true;
  }
  int toInt()""")
    host = host.replace("struct MemoryFS {", "String backup; struct MemoryFS {")
    host = host.replace("return path == primary && !stored.empty();", """
      if (path == primary + ".tmp") return !temporary.empty();
      if (path == primary + ".bak") return !backup.empty();
      return path == primary && !stored.empty();""")
    http = HTTP.replace("struct Server {", """
enum {HTTP_GET, HTTP_POST};
struct Server {
  int verb;
  String invalidArg;
  int method() { return verb; }
  void sendHeader(const char*,const char*) {}
  String arg(String key) {
    if (key == invalidArg) {
      String failed;
      failed.invalid = true;
      return failed;
    }
    for (const auto &item:fields) if (item.first==key) return item.second;
    return "";
  }
""")
    host = host.replace("void mqttRequestTopics() {}", """
#define MQTT_CLIENT
unsigned topicRequests;
void mqttRequestTopics() { ++topicRequests; }
// Observe configuration sources before transport filtering.
struct MqttTopicSet { std::vector<String> sources; void add(const String &source) {
  if(!source.empty()) sources.push_back(source);
}};
""")
    host = host.replace("#define CaseReSenderModule res =", "using std::isfinite;\n" +
                        (src/"module/reSender/logic.h").read_text() +
                        '\n#define CaseReSenderModule if (param["type"] == 16) res = new RSLogicModel(addr, i, 16); else res =')
    host = host.replace("void ReSenderMod::applyParams", "String failPort;\nvoid ReSenderMod::applyParams")
    host = host.replace('addr_out.load(r, "addr_out");', 'addr_out.load(r, "addr_out"); if (failPort == "addr_out") addr_out.set("");')
    host = host.replace('input2.set(std::move(second));', 'input2.set(std::move(second)); if (failPort == "input2") input2.set("");')
    host = "bool failInitTest=false; int failIndex=-1;\n"+host.replace(
        "DynamicJsonDocument r(5060);","DynamicJsonDocument r(failInitTest || index == failIndex ? 0 : 5060);")
    handler = part(src / "module/resender.h", "bool ReSender::canReplaceGroup(bool& wrapped)", "void ReSender::configJson()")
    include = ROOT / ".pio/libdeps/industrial_panel_eth01/ArduinoJson/src"
    with TemporaryDirectory() as temp:
        binary = Path(temp) / "group"
        for platform in ("ESP32", "ESP8266"):
            subprocess.run(["g++", "-std=c++11", "-I", include, "-x", "c++", "-", "-o", binary],
                       input=host + "#define " + platform + " 1\n" + http + handler + TEST, text=True, check=True)
            subprocess.run([binary], check=True, timeout=10)
