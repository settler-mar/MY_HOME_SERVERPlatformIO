"""Exercise ESP32 LittleFS status with the real cache and a failing info call."""
from pathlib import Path
from subprocess import run
from tempfile import TemporaryDirectory

root = Path(__file__).resolve().parents[1]
with TemporaryDirectory() as tmp:
    folder = Path(tmp)
    (folder / 'esp_littlefs.h').write_text(r'''
#define ESP_OK 0
unsigned queries;
int esp_littlefs_info(const char* label, size_t* total, size_t* used) {
  assert(!strcmp(label,"spiffs"));
  ++queries;
  *total = 4096;
  *used = queries == 3 ? 4097 : 0;
  return queries == 1 ? -1 : ESP_OK;
}
''')
    source = r'''
#include <ArduinoJson.h>
#include <cassert>
#include <cstring>
#define ESP32
#define SYSTEM_STATUS
#define portMUX_TYPE int
#define portMUX_INITIALIZER_UNLOCKED 0
#define portENTER_CRITICAL(x) ((void)(x))
#define portEXIT_CRITICAL(x) ((void)(x))
uint64_t clockUs;
uint64_t esp_timer_get_time() { return clockUs; }
#include "storage_stats.h"
#include "storage_status.h"
int main() {
  DynamicJsonDocument reply(2048);
  auto read = [&](unsigned seconds, unsigned expected, bool valid) {
    clockUs = seconds * 1000000ULL;
    reply.clear();
    addStorageStatus(reply);
    JsonArray data = reply["storage"];
    assert(data.size()==12 && queries==expected);
    if (valid) assert(data[0]==4096 && data[1].is<unsigned>() && data[1]==0);
    else assert(data[0].isNull() && data[1].isNull());
    assert(data[2]==0 && data[3]==0);
  };
  read(0,1,false);
  read(299,1,false);
  read(300,2,true);
  read(599,2,true);
  read(600,3,false);
  read(900,4,true);
}
'''
    binary = folder / 'status'
    run(['g++','-std=c++11','-I',folder,'-iquote',root / 'src/base','-iquote',root / 'src/module',
         '-I',root / '.pio/libdeps/industrial_panel_eth01/ArduinoJson/src',
         '-x','c++','-','-o',binary],input=source,text=True,check=True)
    run([binary],check=True)
    print('ESP32 LittleFS error, zero usage, invalid size and cache recovery passed')
