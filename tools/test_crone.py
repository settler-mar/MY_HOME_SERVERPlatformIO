"""Host regression of CRONE with the actual module and atomic RAM storage."""
import json
from pathlib import Path
from tempfile import TemporaryDirectory
import subprocess

from test_settings_storage import ROOT, base, host, fixture, part

page = ROOT / 'data/pages_base/crone.json'
module = ROOT / 'src/module/crone.h'
lib = ROOT / '.pio/libdeps/didgi_clock'

# Arduino String API used by CRONE. Preserve the stored length, including NUL.
string = r'''
struct String : std::string {
  using std::string::string;
  using std::string::operator=;
  String(const std::string &s) : std::string(s) {}
  int indexOf(char c, size_t start=0) const {
    auto i=find(c,start); return i==npos ? -1 : int(i);
  }
  int indexOf(const char *s) const {
    auto i=find(s); return i==npos ? -1 : int(i);
  }
  String substring(size_t a, size_t b) const {
    return a>=size() ? String() : String(substr(a,b-a));
  }
  long toInt() const { return atol(c_str()); }
  void replace(const char *from,const char *to) {
    for(size_t i=0;(i=find(from,i))!=npos;i+=strlen(to))
      std::string::replace(i,strlen(from),to);
  }
};
void convertFromJson(JsonVariantConst value, String &out) { out=value.as<std::string>(); }
'''
support = r'''
#include <algorithm>
#define maxLineCount 30
struct BaseModule { String name, url; };
struct { void println(const char*) {} } Serial;
void to_debug(int,const char*,const String&) {}
std::vector<std::pair<String,String>> commands;
void pub_value_t(String addr,String val) { commands.emplace_back(addr,val); }
void addModel(BaseModule *p) { delete p; }
#define CRONE_NAME "test"
#define WS_DIDGI_PINS 2
'''
checks = r'''
int main() {
  const String path = "/config/crone.json";
  disk["/pages_base/crone.json"] = R"PAGE(%s)PAGE";
  const String legacy = R"JSON({"time_addr":"lclock.timestamp","tasks":[{"pattern":"1,3,8 * * * * *","addr":"lgpio-0","val":0}]})JSON";
  disk[path] = legacy;
  CRONE d("test");
  DynamicJsonDocument response(8192);
  auto run = [&](CRONE &obj, int code) {
    server.status = 0;
    assert(obj.config_http("/crone") && server.status == code);
    assert(!deserializeJson(response,server.body));
  };
  auto check = [&](CRONE &obj,const char *time,int count,const char *value) {
    commands.clear();
    obj.dataIn("lclock.timestamp",time);
    assert(commands.size()==size_t(count));
    if(count) assert(commands.front().first=="lgpio-0" && commands.front().second==value);
  };
  auto get = [&] { server.verb=HTTP_GET; server.fields.clear(); };
  auto post = [&](const String &pattern="*/2 * * * * *",const String &value="0") {
    server.verb=HTTP_POST;
    server.fields={{"id","crone"},{"time_addr","lclock.timestamp"},
                   {"mode[]",pattern},{"mode_addr_to[]","lgpio-0"},{"mode_val[]",value}};
  };
  get();
  run(d,200);
  assert(response["time_addr"]=="lclock.timestamp" && response["mode_val"][0]=="0");
  assert(response["mode"].size()==1);
  assert(!deserializeJson(response,disk["/pages/crone.json"]));
  assert(response["ports"]==true && response["data"][2]["maxLine"]==30 && response["url"]=="/crone");
  check(d,"01-01-2027 12:00:08",1,"0"); // Last list item.
  check(d,"01-01-2027 12:00:07",0,"");
  check(d,"01-01-2027 12:00:03",1,"0");
  const auto old=disk;
  post();
  server.verb=HTTP_GET;
  run(d,200); // GET with id must not write.
  assert(disk==old);
  check(d,"01-01-2027 12:00:08",1,"0");

  for (String pattern : {"*/0 * * * * *","0-8/0 * * * * *","60 * * * * *",
                         "* * 24 * * *","* * * 0 * *","* * * * 13 *",
                         "* * * * * 7","0, * * * * *","9-1 * * * * *",
                         "1x * * * * *","* * * * *","* * * * * * *",
                         "  * * * * * *","*  * * * * *","*/256 * * * * *"}) {
    post(pattern,"9");
    run(d,400);
    assert(disk==old);
    check(d,"01-01-2027 12:00:08",1,"0");
  }
  post(); server.fields.pop_back();
  run(d,400);
  post(); server.fields.push_back({"time_addr","lother"});
  run(d,400);
  post(); server.fields[2].second=String("* * * * * *\0x",13);
  run(d,400);
  post(); server.fields[1].second=String("lclock.timestamp\0x",18);
  run(d,400);
  post("*/2 * * * * *",String(12000,'x')); // JSON allocator exhausted.
  run(d,400);
  assert(disk==old);
  check(d,"01-01-2027 12:00:08",1,"0");

  post("*/2 * * * * *","9");
  failOpen=true;
  run(d,500);
  failOpen=false;
  assert(disk==old);
  check(d,"01-01-2027 12:00:08",1,"0");
  full=true;
  run(d,500);
  full=false;
  assert(disk==old);
  check(d,"01-01-2027 12:00:08",1,"0");
  run(d,200);
  check(d,"01-01-2027 12:00:02",1,"9");
  check(d,"01-01-2027 12:00:03",0,"");
  unsigned count=writes;
  run(d,200);
  assert(writes==count);
  std::reverse(server.fields.begin(),server.fields.end());
  run(d,200);
  assert(writes==count); // Canonical keys despite permuted POST columns.
  assert(disk[path].find("[-70")!=String::npos);
  auto savedPage = disk["/pages/crone.json"];
  CRONE packed("test");
  assert(writes==count && disk["/pages/crone.json"]==savedPage);
  full=true;
  CRONE failedPage("new title");
  full=false;
  assert(disk["/pages/crone.json"]==savedPage);
  get();
  run(packed,200);
  assert(response["mode_val"][0]=="9");
  check(packed,"01-01-2027 12:00:04",1,"9");

  // Preserve valid expressions, and reject both 0 periods and bad fields.
  post("1/1 * * * * *");
  run(d,200);
  check(d,"01-01-2027 12:00:01",1,"0");
  check(d,"01-01-2027 12:00:02",0,"");
  post("1-10/2 * * * * *");
  run(d,200);
  check(d,"01-01-2027 12:00:09",1,"0");
  check(d,"01-01-2027 12:00:10",0,"");
  check(d,"01-01-2027 12:00:11",0,"");
  post("1,8 * * * * *");
  run(d,200);
  check(d,"01-01-2027 12:00:08",1,"0");

  // All six fields use the same time-field order after merging the loops.
  post("8 0 12 1 1 5");
  run(d,200);
  check(d,"01-01-2027 12:00:08",1,"0"); // Friday.
  check(d,"01-01-2027 12:01:08",0,"");
  check(d,"01-01-2027 13:00:08",0,"");
  check(d,"02-01-2027 12:00:08",0,"");
  check(d,"01-02-2027 12:00:08",0,"");
  check(d,"01-01-2028 12:00:08",0,"");

  // Thirty complete rows must survive GET, persistence and restart.
  server.fields={{"id","crone"},{"time_addr","lclock.timestamp"}};
  for(int i=0;i<30;i++) {
    server.fields.emplace_back("mode[]","* * * * * *");
    server.fields.emplace_back("mode_addr_to[]","lgpio-0");
    server.fields.emplace_back("mode_val[]",std::to_string(i));
  }
  run(d,200);
  assert(response["mode"].size()==30 && response["mode_addr_to"].size()==30 &&
         response["mode_val"].size()==30 && response["mode_val"][29]=="29");
  auto saved=disk;
  unsigned savedWrites=writes;
  auto originalFields=server.fields;
  server.fields.clear();
  for (const char *key : {"mode_val[]","mode_addr_to[]","mode[]","time_addr","id"})
    for (const auto &field : originalFields)
      if (field.first==key) server.fields.push_back(field);
  run(d,200);
  assert(writes==savedWrites && disk==saved && response["mode_val"][29]=="29");
  server.fields.emplace_back("mode[]","* * * * * *");
  server.fields.emplace_back("mode_addr_to[]","lgpio-0");
  server.fields.emplace_back("mode_val[]","31");
  run(d,400);
  assert(disk==saved);
  CRONE maximum("test");
  get();
  run(maximum,200);
  assert(response["mode"].size()==30 && response["mode_val"][29]=="29");
  check(maximum,"01-01-2027 12:00:00",30,"0");

  // Empty config clears prior tasks. One fully blank trailing row also clears.
  server.verb=HTTP_POST;
  server.fields={{"id","crone"},{"time_addr","lclock.timestamp"}};
  run(d,200);
  assert(response["mode"].size()==0);
  check(d,"01-01-2027 12:00:00",0,"");
  server.fields.insert(server.fields.end(),{{"mode",""},{"mode_addr_to",""},{"mode_val",""}});
  run(d,200);
  assert(response["mode"].size()==0);
  server.fields.back().second="1";
  run(d,400);

  // Invalid existing settings cannot be overwritten by ordinary GET or Save.
  auto verifyBlocked = [&](CRONE &obj) {
    auto stored = disk;
    unsigned previousWrites = writes;
    get();
    run(obj,409);
    assert(response["err"].is<const char*>());
    post();
    run(obj,409);
    assert(disk==stored && writes==previousWrites);
    check(obj,"01-01-2027 12:00:00",0,"");
  };

  // Malformed files cannot activate a partial schedule.
  for (String file : {R"({"time_addr":"lclock.timestamp","tasks":[{"pattern":"* * * * * *","addr":"lgpio-0","val":"4"},{"pattern":"*/0 * * * * *","addr":"lgpio-0","val":"0"}]})",
                      R"({"tasks":[{"pattern":"* * * * * *","addr":"lgpio-0\u0000x","val":"0"}]})",
                      R"({"tasks":[{"pattern":"* * * * * *","addr":"lgpio-0","val":"0\u0000x"}]})",
                      R"({"tasks":{}})"}) {
    disk[path]=file;
    disk.erase(path+".bak");
    CRONE invalid("test");
    verifyBlocked(invalid);
  }
  String repeated=R"({"tasks":[)";
  for(int i=0;i<31;i++) {
    if(i) repeated+=",";
    repeated+=R"({"pattern":"* * * * * *","addr":"lgpio-0","val":"0"})";
  }
  repeated+="]}";
  disk[path]=repeated;
  CRONE over("test");
  verifyBlocked(over);

  // Semantic failure must not activate the older backup schedule.
  disk[path+".bak"]=legacy;
  disk[path]=R"({"tasks":[{"pattern":"*/0 * * * * *","addr":"lgpio-0","val":"0"}]})";
  CRONE invalidPrimary("test");
  verifyBlocked(invalidPrimary);
  check(invalidPrimary,"01-01-2027 12:00:08",0,"");
  assert(disk[path+".bak"]==legacy);

  // Neither a corrupt primary nor a corrupt backup may be lost on Save.
  disk[path]="!";
  disk[path+".bak"]="{";
  CRONE corruptBoth("test");
  verifyBlocked(corruptBoth);
  disk.erase(path);
  CRONE corruptBackup("test");
  verifyBlocked(corruptBackup);

  // No file is a new configuration, not a recovery error.
  disk.erase(path+".bak");
  CRONE fresh("test");
  get(); run(fresh,200);
  assert(response["mode"].size()==0 && response["time_addr"]=="lclock.timestamp");
  post(); run(fresh,200);
  assert(disk.count(path)==1 && response["mode"].size()==1);

  // Missing time_addr retains default; syntax corruption recovers .bak.
  disk[path]=R"({"tasks":[{"pattern":"* * * * * *","addr":"lgpio-0","val":"0"}]})";
  CRONE defaults("test");
  check(defaults,"01-01-2027 12:00:00",1,"0");
  disk[path+".bak"]=legacy;
  disk[path]="!";
  CRONE recovery("test");
  check(recovery,"01-01-2027 12:00:08",1,"0");
  post();
  run(recovery,200);
  assert(disk[path+".bak"]==legacy);
  disk[path] = R"({"time_addr":"lclock.datetime","tasks":[{"pattern":"* * * * * *","addr":"lws-didgi.color_","val":"0|60|120|180|220"}]})";
  CRONE migrated("test");
  get(); run(migrated,200);
  assert(response["mode_addr_to"][0]=="lws-didgi.color");
  assert(response["time_addr"]=="lclock.datetime" && response["mode_val"][0]=="0|60|120|180|220");
  commands.clear(); migrated.dataIn("lclock.datetime","01-01-2027 12:00:00");
  assert(commands.size()==1 && commands[0].first=="lws-didgi.color" && commands[0].second=="0|60|120|180|220");
  auto migratedWrites = writes;
  CRONE migratedReload("test"); get(); run(migratedReload,200);
  assert(writes == migratedWrites && response["mode_addr_to"][0] == "lws-didgi.color");
  disk[path] = R"({"time_addr":"lclock.datetime","tasks":[{"pattern":"* * * * * *","addr":"lws-didgi.color_","val":"1|2"}]})";
  failOpen=true; auto beforeMigration=disk; CRONE failedMigration("test");
  get(); run(failedMigration,200);
  assert(response["mode_addr_to"][0]=="lws-didgi.color" && response["err"]=="CRONE migration not saved.");
  commands.clear(); failedMigration.dataIn("lclock.datetime","01-01-2027 12:00:00");
  assert(commands.size()==1 && commands[0].first=="lws-didgi.color");
  assert(disk[path]==beforeMigration[path]);
  failOpen=false; CRONE retriedMigration("test"); get(); run(retriedMigration,200);
  assert(!response.containsKey("err") && response["mode_addr_to"][0]=="lws-didgi.color");
  std::cout<<"PASS: CRONE grammar, 0/30/31 rows, atomic save, legacy/packed, 409 protection, backup and form\n";
}
'''


if __name__ == '__main__':
    schema = json.loads(page.read_text())
    assert schema['ports'] is True
    assert schema['types']['mode'][1]['name'] == 'addr_to'
    assert schema['types']['mode'][1]['type'] == 'signal'
    assert schema['types']['mode'][1]['direction'] == 'out'
    assert 'kinds' not in schema['types']['mode'][1]
    assert schema['types']['mode'][1]['empty'] == 'Not selected'
    assert schema['data'][1]['name'] == 'time_addr'
    assert schema['data'][1]['type'] == 'signal'
    assert schema['data'][1]['empty'] == 'Not selected'
    source = host.split('#include "storage_status.h"')[0].replace('using String = std::string;', string)
    source = source.replace('int(disk[path][pos++])', 'int((unsigned char)disk[path][pos++])')
    source += part(base / 'config_f.h', 'inline bool loadJsonFile', '\n#endif')
    source += fixture.split('struct WS_DIDGI')[0]
    source += support
    source += part(base / 'helpers.h', 'void setMaxListLen', 'void setParamToInput')
    source += part(base / 'helpers.h', 'unsigned int f_div', 'boolean comparison')
    source += part(base / 'convert.h', 'long StringToInt', 'byte isTrue')
    source += module.read_text()
    with TemporaryDirectory() as tmp:
        binary = Path(tmp) / 'test'
        subprocess.run(['g++', '-std=c++11', '-I', base,
                        '-I', lib / 'ArduinoJson/src',
                        '-I', lib / 'time.ccronexpr/src',
                        '-x', 'c++', '-', '-o', binary],
                       input=source + checks.replace('%s', page.read_text(), 1),
                       text=True, check=True)
        subprocess.run([binary], cwd=tmp, check=True)
