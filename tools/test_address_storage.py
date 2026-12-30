"""Проверка хранения адресов на ПК. Снимки передаются только в память дочернего процесса."""
import os
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory
from zipfile import ZipFile

ROOT = Path(__file__).resolve().parents[1]
HOST = r'''
#include <ArduinoJson.h>
#include <iostream>
#include <string>
using String = std::string;
#include "address_storage.h"

int failures = 0;
#define CHECK(c) do { if (!(c)) { std::cerr << "Ошибка в строке " << __LINE__ << ": " #c "\n"; ++failures; } } while(0)

struct MemoryFile {
  String bytes;
  size_t pos = 0;
  size_t size() const { return bytes.size(); }
  bool shortWrite = false;
  size_t write(const uint8_t *p, size_t n) {
    if (shortWrite && n) --n;
    bytes.append((const char*)p, n);
    return n;
  }
  size_t readBytes(char *p, size_t n) {
    size_t count = bytes.copy(p, n, pos);
    pos += count;
    return count;
  }
};

void cycle(const String &src, const String &expected) {
  String saved, out, again;
  CHECK(SignalStore::decode(src, out) && out == expected);
  CHECK(SignalStore::encode(src, saved));
  CHECK(SignalStore::decode(saved, out) && out == expected);
  CHECK(SignalStore::encode(saved, again) && again == saved);
  CHECK(SignalStore::encode(out, again) && again == saved);
}

void panel() {
#ifdef PANEL_SIGNAL_MIGRATION
  DynamicJsonDocument layout(4096);
  String row0 = R"({"type":3,"addr":"lads1115-48.3","param":{"addr_out":"lpanel.pressure"}})";
  String row1 = R"({"type":14,"addr":"lpanel.geiger.rate_sample","param":{"addr_out":"lpanel.geiger.radiation"}})";
  String row2 = R"({"type":3,"addr":"lads1115-48.2","param":{"addr_out":"lpanel.pressure_ch2"}})";
  String rows = "[" + row0 + "," + row1 + "," + row2 + "]";
  CHECK(!deserializeJson(layout,rows));
  CHECK(SignalStore::panelLayout(layout.as<JsonArray>()));
  CHECK(!deserializeJson(layout, "[" + row2 + "," + row1 + "," + row0 + "]"));
  CHECK(!SignalStore::panelLayout(layout.as<JsonVariantConst>()));
  String wrapped = R"({"rs_slots":[1,"rewriter-0",0,0,[2],[1],[0]],"configs":)" + rows + "}";
  CHECK(!deserializeJson(layout,wrapped));
  CHECK(!SignalStore::panelLayout(layout.as<JsonVariantConst>()));
  SignalStore::panelAliases = false;
  cycle(row0,row0);
  SignalStore::panelAliases = true;
#endif
  const char *names[][2] = {
    {"lpanel.pressure","lrewriter-0-3:id=0"},
    {"lpanel.pressure_ch2","lrewriter-0-3:id=2"},
    {"lpanel.geiger.rate_sample","lcounter-39.rate"},
    {"lpanel.geiger.radiation","lrewriter-0-14:id=1"},
    {"lpanel.water.in_ppm","lcounter-35.rate_raw"},
    {"lpanel.water.hygienic_shower_ppm","lcounter-36.rate_raw"}
  };
  for (const auto &pair : names) {
    String old = pair[0], target = old;
#ifdef PANEL_SIGNAL_MIGRATION
    target = pair[1];
#endif
    auto rule = [&](const String &value) {
      return "{\"addr\":\"" + value + "\",\"name\":\"" + old +
             "\",\"param\":{\"values_out\":[\"\",\"" + value + "\"],\"if_v1\":[0,\"0\",\"" + value + "\"]}}";
    };
    cycle(rule(old), rule(target));
    String packed = "{\"addr\":", result;
    CHECK(SignalStore::pack(packed,old));
    packed += "}";
    CHECK(SignalStore::decode(packed,result) && result == "{\"addr\":\"" + target + "\"}");
  }
}

void checks() {
  panel();
  String out, saved;
  String plain = R"({"addr":[0,1,2,255],"i2c_addr":72,"ip":[1,2,3,4],"mqtt_prefix":"panel","mqtt_pass":"dummy","name":"lpanel.pressure","val":"mgpio.1","unknown":[-701,1],"addr_out":"","values":[0,1,false,null,"0","-0.5"]})";
  CHECK(SignalStore::encode(plain,out) && out == plain);
  String fields = R"({"addr":"lgpio.0","mqtt":"mPath/A+B/µ\"A\\B","values_out":["","lpanel.Pressure","lpanel.pressure_more","nstation","eheater:go"],"param":"{\"addr_out\":\"mroom/\\\"test\\\"\",\"input2\":\"lgpio.1\"}"})";
  cycle(fields, fields);
  CHECK(SignalStore::encode(fields,saved));
  CHECK(saved.find("[-701,") != String::npos && saved.find("[-702,") != String::npos);
  CHECK(saved.find("mPath") == String::npos && saved.find("mroom") == String::npos);
  for (size_t i = 0; i < saved.size(); ++i)
    CHECK(!SignalStore::decode(saved.substr(0,i), out));
  for (String bad : {"[-701,0]", "[-701,-1]", "[-701,4294967296]", "[-701,1]",
                     "[-702,0]", "[-702,4,0]", "[-702,4,4294967296]", "[-702,114691,0]",
                     "[-702,4,1,1]", "[-702,6,4]", "[-702,8,1,x]"})
    CHECK(!SignalStore::decode("{\"addr\":" + bad + "}", out));
  String damaged;
  CHECK(SignalStore::pack(damaged, "mA/B"));
  auto last = damaged.rfind(',');
  damaged.replace(last + 1, String::npos, std::to_string(std::stoul(damaged.substr(last+1)) ^ 1u) + "]");
  CHECK(!SignalStore::decode("{\"mqtt\":" + damaged + "}", out));
  CHECK(!SignalStore::encode(String(17,'[') + String(17,']'), out));
  CHECK(!SignalStore::encode(fields,fields));
  CHECK(!SignalStore::encode(R"({"addr":"lA\u0000B"})",out));
  String escaped = R"({"addr":"lA\nB"})";
  StaticJsonDocument<256> control;
  CHECK(SignalStore::encode(escaped,saved) && SignalStore::read(control,saved));
  CHECK(control["addr"] == "lA\nB");
  CHECK(!SignalStore::read(control, String("{}{}")));
  CHECK(!SignalStore::read(control, String("{]")));
  CHECK(!SignalStore::read(control, String("{\"addr\":[-701,0]}")));
  CHECK(!SignalStore::read(control, String("{\"addr\":[-702,4,0]}")));
  CHECK(SignalStore::read(control, String("{\"addr\":0} \n")));
  CHECK(control["addr"].is<int>() && control["addr"].as<int>() == 0);
  String inner = R"({"param":"{\"addr_out\":\"lpanel.pressure\"}"})";
#ifdef PANEL_SIGNAL_MIGRATION
  cycle(inner, R"({"param":"{\"addr_out\":\"lrewriter-0-3:id=0\"}"})");
#else
  cycle(inner, inner);
#endif
  String large = "{\"addr\":\"m" + String(1024,'X') + "\"}";
  cycle(large,large);
  DynamicJsonDocument doc(4096);
  CHECK(!deserializeJson(doc,large));
  MemoryFile file;
  size_t written = SignalStore::write(doc,file);
  CHECK(written == file.bytes.size() && !file.bytes.empty());
  DynamicJsonDocument readback(4096);
  CHECK(SignalStore::read(readback,file) && readback["addr"] == doc["addr"]);
  file.pos = 1;
  CHECK(!SignalStore::read(readback,file));
  file.shortWrite = true;
  CHECK(SignalStore::write(doc,file) == 0);
  StaticJsonDocument<16> tiny;
  CHECK(!SignalStore::read(tiny,large));
  tiny["addr"] = large;
  CHECK(tiny.overflowed() && !SignalStore::prepare(tiny,out));
}

int main() {
  checks();
  String migrated;
  CHECK(SignalStore::decode(R"({"addr":["llog_send","ltac_send","lkws306l_send","m/external"]})", migrated));
  CHECK(migrated == R"({"addr":["llogs.send","ltac11xx.send","lkws306l.send","m/external"]})");
  DynamicJsonDocument old(1024);
  CHECK(SignalStore::read(old, String(R"({"addr":"lrfh.nr","out_addr":"lBOILER_TRANSPORT.enable"})")));
  CHECK(old["addr"] == "lfloor_heating.remote.normal_request");
  CHECK(old["out_addr"] == "lboiler_transport.enable");
  String source;
  size_t count = 0;
  size_t n;
  while (std::cin >> n) {
    if (!n || std::cin.get() != '\n') return 2;
    source.resize(n);
    if (!std::cin.read(&source[0], n)) return 2;
    String decoded, saved, actual, again;
    CHECK(SignalStore::decode(source,decoded));
    CHECK(SignalStore::encode(source,saved));
    CHECK(SignalStore::decode(saved,actual) && actual == decoded);
    CHECK(SignalStore::encode(actual,again) && saved == again);
    DynamicJsonDocument doc(65536);
    CHECK(SignalStore::read(doc,saved) && !doc.overflowed());
    CHECK(SignalStore::prepare(doc,again));
    CHECK(SignalStore::read(doc,again));
    String stable;
    CHECK(SignalStore::prepare(doc,stable) && again == stable);
    ++count;
  }
  std::cout << "Файлов в памяти " << count << ", ошибок " << failures << "\n";
  return failures != 0;
}
'''


def snapshots(panel):
    folder = Path.home() / 'MY_HOME-private/3101'
    archives = ['T1-28/reference/25.zip'] if panel else [
        'T1-27/reference/49.zip', 'T2/reference/222.zip', 'T2/reference/243.zip']
    for name in archives:
        path = folder / name
        if not path.is_file():
            print('Снимок отсутствует', name)
            continue
        with ZipFile(path) as archive:
            for key in archive.namelist():
                if key.startswith('config/') and key.endswith('.json'):
                    raw = archive.read(key)
                    yield str(len(raw)).encode() + b'\n' + raw


if __name__ == '__main__':
    failed = False
    with TemporaryDirectory(dir=ROOT / '.pio') as tmp:
        test = Path(tmp) / 'address_storage'
        for panel in (False, True):
            flags = ['-DPANEL_SIGNAL_MIGRATION'] if panel else []
            print('Панель' if panel else 'Общий режим', flush=True)
            subprocess.run(['g++', '-std=c++11', '-I', ROOT / 'src/base', '-I',
                            ROOT / '.pio/libdeps/industrial_panel_eth01/ArduinoJson/src',
                            *flags, '-x', 'c++', '-', '-o', test], check=True, input=HOST,
                           env=dict(os.environ, TMPDIR=tmp), text=True)
            result = subprocess.run([test], input=b''.join(snapshots(panel)), cwd=tmp, timeout=20)
            failed |= result.returncode != 0
    raise SystemExit(failed)
