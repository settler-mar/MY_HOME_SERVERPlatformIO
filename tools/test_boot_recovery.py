"""Host checks for the panel recovery path. No board or network access."""
from pathlib import Path
from subprocess import run
from tempfile import TemporaryDirectory

root = Path(__file__).resolve().parents[1]
base = root / 'src/base'
fixture = (root / 'tools/test_boot_stage.py').read_text().split("source = r'''", 1)[1].split('struct Output', 1)[0]
tests = r'''
#include "boot_recovery.h"
bool boot(esp_reset_reason_t reset, unsigned stage = BOOT_MODELS) {
  reason = reset;
  bootStageInit();
  bool active = recoveryInit();
  bootStageMark(stage);
  return active;
}
int main() {
  for (auto reset : {ESP_RST_SW, ESP_RST_POWERON, ESP_RST_BROWNOUT, ESP_RST_EXT}) {
    assert(!boot(ESP_RST_POWERON));
    assert(!boot(ESP_RST_PANIC));
    assert(!boot(ESP_RST_TASK_WDT));
    assert(!boot(reset));
    assert(!boot(ESP_RST_INT_WDT));
    assert(!boot(ESP_RST_WDT));
    assert(boot(ESP_RST_PANIC));
    assert(recoveryStage == BOOT_MODELS && recoveryReason == ESP_RST_PANIC && !recoverySerialOnly);
    assert(boot(ESP_RST_TASK_WDT) && recoverySerialOnly);
    recoveryTrial();
    assert(!boot(ESP_RST_SW));
    assert(boot(ESP_RST_PANIC));
    recoveryTrial();
    assert(!boot(ESP_RST_SW));
    recoveryStable();
    assert(!boot(ESP_RST_PANIC));
    assert(!boot(ESP_RST_PANIC));
    image.app_elf_sha256[1] ^= 1;
    assert(!boot(ESP_RST_PANIC));
  }
  assert(!boot(ESP_RST_POWERON));
  assert(!boot(ESP_RST_PANIC));
  assert(!boot(ESP_RST_PANIC));
  bootStageRecord.checksum ^= 1;
  assert(!boot(ESP_RST_PANIC));
  for (unsigned n = 1; n <= 3; ++n) {
    recoverySupervisorReset();
    assert(boot(ESP_RST_SW) == (n == 3));
  }
}
'''
with TemporaryDirectory() as folder:
    tmp = Path(folder)
    for name in ('esp_system.h', 'esp_attr.h', 'esp_app_desc.h'):
        (tmp / name).touch()
    run(['g++', '-std=c++11', '-O2', '-DESP32', '-DENABLE_BOOT_STAGE', '-DENABLE_BOOT_RECOVERY',
         '-I', tmp, '-iquote', base, '-x', 'c++', '-', '-o', tmp / 'test'],
        input=fixture + tests, text=True, check=True)
    run([tmp / 'test'], cwd=tmp, check=True)
print('Boot recovery reset series, supervisor, trial, RTC and image checks passed')

panel = r'''
#include <functional>
#define MY_485_DE_PIN 33
enum { OUTPUT=1, LOW=0 };
int direction=-1;
void pinMode(int pin,int mode) { assert(pin==33 && mode==OUTPUT); direction=1; }
void digitalWrite(int pin,int value) { assert(pin==33 && direction==1); direction=value; }
struct {
  void printf(const char*, ...) {}
  int available() { return 0; }
  int read() { return 0; }
  void println(int) {}
  void println(const char*) {}
} Serial;
struct { void restart() { assert(false); } } ESP;
struct { int localIP() { return 1; } } ETH;
struct { bool eth_use_dhcp; } config;
bool watched, network, registered, ethReady;
int status;
bool supervisorInit() { watched = true; return true; }
int esp_task_wdt_status(void*) { return status; }
enum { ESP_OK, HTTP_GET };
struct {
  void init() { assert(watched && !status && config.eth_use_dhcp); network = true; }
  bool ensureInitialized() { return ethReady; }
} ethernetMulti;
uint32_t millis() { return 0; }
void delay(int) {}
struct {
  void on(const char* path, int method, void (*fn)()) {
    assert(!registered && network && !strcmp(path, "/") && method == HTTP_GET);
    registered = true;
    fn();
  }
  void sendHeader(const char*, const char*) {}
  void send(int code, const char*, const char* body) { assert(code == 200 && strstr(body, "RETRY")); }
  void begin() { assert(registered); }
  void handleClient() { assert(registered); }
} server;
#include "recovery_panel.h"
int main() {
  reason = ESP_RST_POWERON;
  bootStageInit();
  recoveryInit();
  bootStageMark(BOOT_COMPLETE);
  for (char c : std::string("xRETRY\nRETRYx\nRETR\n") + std::string(512, 'R') + "\nRETRY")
    assert(!recoveryCommand(c));
  assert(recoveryCommand('\r') && !recoveryCommand('\n'));
  recoveryStage = BOOT_NETWORK;
  recoveryBegin();
  assert(recoverySerialOnly && !network && !watched && direction==LOW);
  recoveryStage = BOOT_MODELS;
  recoverySerialOnly = false;
  status = 1;
  recoveryBegin();
  assert(watched && recoverySerialOnly && !network);
  status = 0;
  recoverySerialOnly = false;
  recoveryBegin();
  assert(network && !registered && direction==LOW && recoveryWatchdog);
  recoveryLoop();
  assert(!registered);
  ethReady = true;
  recoveryLoop();
  recoveryLoop();
  assert(registered && recoveryHttp);
  recoveryRecord.checksum ^= 1;
  reason = ESP_RST_PANIC;
  bootStageInit();
  assert(!recoveryInit() && recoveryFailures == 0);
  for (unsigned n = 1; n <= 65001; n += 100) {
    recoveryProcessing = n;
    if (n > 5000 && (n < 30000 || n > 33000)) recoveryMain = n;
    recoveryCheck(n);
    assert(recoveryRecord.format);
  }
  const uint32_t start = UINT32_MAX - 30000;
  for (uint32_t n = 0; n <= 60001; ++n) {
    const uint32_t t = start + n;
    if (t) recoveryMain = recoveryProcessing = t;
    recoveryCheck(t);
    assert(bool(recoveryRecord.format) == (n < 60000));
  }
}
'''
with TemporaryDirectory() as folder:
    tmp = Path(folder)
    for name in ('esp_system.h', 'esp_attr.h', 'esp_app_desc.h'):
        (tmp / name).touch()
    run(['g++', '-std=c++11', '-O2', '-DESP32', '-DENABLE_BOOT_STAGE', '-DENABLE_BOOT_RECOVERY',
         '-I', tmp, '-iquote', base, '-x', 'c++', '-', '-o', tmp / 'panel'],
        input=fixture + panel, text=True, check=True)
    run([tmp / 'panel'], cwd=tmp, check=True)
print('Panel WDT, DHCP, HTTP, UART, RTC checksum and stability window passed')

# Optional comparison of two isolated panel builds.
import sys
if len(sys.argv) > 1:
    def counter_slot(path):
        symbols = run(['readelf', '-sW', path], text=True, capture_output=True, check=True).stdout
        slot, = [line.split()[1:3] for line in symbols.splitlines() if line.endswith(' _ZL10counterRtc')]
        return slot
    before, after = sys.argv[1:]
    assert counter_slot(before) == counter_slot(after), 'Counter RTC address or size changed'
    print('Counter RTC address and size preserved', counter_slot(after))
