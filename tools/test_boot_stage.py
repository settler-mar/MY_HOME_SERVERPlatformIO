"""Check ESP32 boot markers with simulated resets. This does not test RTC retention."""
import re
from pathlib import Path
from subprocess import run
from tempfile import TemporaryDirectory

root = Path(__file__).resolve().parents[1]
source = r'''
#include <cassert>
#include <cstdio>
#include <string>
#include <cstdint>
#include <cstring>
#include <initializer_list>
#define RTC_NOINIT_ATTR
enum esp_reset_reason_t {
  ESP_RST_UNKNOWN, ESP_RST_POWERON, ESP_RST_EXT, ESP_RST_SW, ESP_RST_PANIC,
  ESP_RST_INT_WDT, ESP_RST_TASK_WDT, ESP_RST_WDT, ESP_RST_DEEPSLEEP,
  ESP_RST_BROWNOUT, ESP_RST_SDIO
};
static esp_reset_reason_t reason;
esp_reset_reason_t esp_reset_reason() { return reason; }
struct esp_app_desc_t { uint8_t app_elf_sha256[32]; };
static esp_app_desc_t image = {{0x41, 0x38, 0x27, 0x16}};
static const esp_app_desc_t* description = &image;
const esp_app_desc_t* esp_app_get_description() { return description; }
#include "boot_stage.h"

struct Output {
  std::string text;
  bool available;
  bool concat(const char* field, size_t size) {
    if (!available) return false;
    text.append(field, size);
    return true;
  }
  void setCharAt(size_t index, char value) { text.at(index) = value; }
};

void verifyStatus(unsigned stage) {
  const std::string base = R"({"reset_reason":"4","storage":[4096,1024]})";
  const size_t length = base.size();
  for (bool available : {true, false}) {
    Output out = {base, available};
    STATUS_EXTENSION
    const auto extended = base.substr(0, length - 1) + ",\"boot_stage\":" + std::to_string(stage) + "}";
    assert(out.text == (available ? extended : base));
  }
}

int main() {
  static_assert(sizeof(bootStageRecord) == 16, "Unexpected RTC record size");
  reason = ESP_RST_SW;
  bootStageInit();
  assert(previousBootStage == 0);

  verifyStatus(0);
  for (auto reset : {ESP_RST_SW, ESP_RST_PANIC, ESP_RST_INT_WDT, ESP_RST_TASK_WDT, ESP_RST_WDT}) {
    reason = reset;
    for (unsigned stage = 1; stage <= 15; ++stage) {
      bootStageMark(stage);
      bootStageInit();
      assert(previousBootStage == stage);
      assert(bootStageRecord.format == 0);
      verifyStatus(stage);
      bootStageMark(1);
      bootStageMark(15);
      assert(previousBootStage == stage);
    }
  }

  for (auto reset : {ESP_RST_UNKNOWN, ESP_RST_POWERON, ESP_RST_EXT, ESP_RST_DEEPSLEEP,
                     ESP_RST_BROWNOUT, ESP_RST_SDIO}) {
    bootStageMark(11);
    reason = reset;
    bootStageInit();
    assert(previousBootStage == 0);
  }

  reason = ESP_RST_TASK_WDT;
  bootStageMark(11);
  image.app_elf_sha256[0] ^= 1;
  bootStageInit();
  assert(previousBootStage == 0);

  bootStageMark(9);
  description = nullptr;
  bootStageInit();
  assert(previousBootStage == 0);
  description = &image;

  memset(image.app_elf_sha256, 0, sizeof(image.app_elf_sha256));
  bootStageInit();
  bootStageMark(7);
  bootStageInit();
  assert(previousBootStage == 0);
  image.app_elf_sha256[0] = 1;
  bootStageInit();

  bootStageMark(1);
  bootStageInit();
  assert(previousBootStage == 1);
  volatile unsigned char* bytes = reinterpret_cast<volatile unsigned char*>(&bootStageRecord);
  for (unsigned i = 0; i < sizeof(bootStageRecord); ++i) {
    for (unsigned bit = 0; bit < 8; ++bit) {
      bootStageMark(12);
      bytes[i] ^= 1u << bit;
      bootStageInit();
      assert(previousBootStage == 0);
    }
  }
  for (uint32_t invalid : {0u, 16u, 0xffffffffu}) {
    bootStageMark(invalid);
    bootStageInit();
    assert(previousBootStage == 0);
  }
  // The writer clears the format word before it updates the remaining data.
  bootStageMark(11);
  bootStageRecord.format = 0;
  bootStageInit();
  assert(previousBootStage == 0);
}
'''

status = (root / 'src/module/system_status.h').read_text()
extension = status.split('serializeJson(reply, out)', 1)[1].split(
    '#if defined(ESP32) && defined(ENABLE_BOOT_STAGE)', 1)[1].split('#endif', 1)[0]
source = source.replace('STATUS_EXTENSION', extension)

with TemporaryDirectory() as tmp:
    folder = Path(tmp)
    build = ['g++', '-std=c++11', '-O2', '-I', folder, '-iquote', root / 'src/base',
             '-x', 'c++', '-', '-o', folder / 'test']
    for flags in (['-DESP32'], ['-DESP8266', '-DENABLE_BOOT_STAGE']):
        run(build + flags, input='#include "boot_stage.h"\nint main() { bootStageMark(BOOT_UART); }', text=True, check=True)
    for name in ('esp_system.h', 'esp_attr.h', 'esp_app_desc.h'):
        (folder / name).touch()
    run(build + ['-DESP32', '-DENABLE_BOOT_STAGE'], input=source, text=True, check=True)
    run([folder / 'test'], check=True, cwd=folder)

main = (root / 'src/main.cpp').read_text()
setup = main.split('void setup()\n{', 1)[1].split('\n}', 1)[0]
pos = setup.index('bootStageInit()')
for stage, operation in [
    ('BOOT_UART', 'Serial.begin('), ('BOOT_I2C', 'Wire.begin('), ('BOOT_FS', 'FileFS.begin('),
    ('BOOT_CONFIG', 'loadConfig()'), ('BOOT_GLOBAL', 'init_global()'), ('BOOT_MODELS', 'initModel()'),
    ('BOOT_FIRST_LOOP', 'loopModel(_firstModel)'), ('BOOT_OTA', 'OTA_init()'), ('BOOT_SUPERVISOR', 'supervisorInit()'),
    ('BOOT_TASKS', 'xTaskCreatePinnedToCore('), ('BOOT_NETWORK', 'networkManager_init()'),
    ('BOOT_DEBUG_EXIT', 'return;'), ('BOOT_SERVER', 'server_init()'), ('BOOT_SERVICES', 'mDNS_init()'),
]:
    pos = setup.index(f'bootStageMark({stage})', pos)
    pos = setup.index(operation, pos)
assert setup.index('bootStageMark(BOOT_COMPLETE)', pos) > setup.index('"setup finish"')

for supervisor in (False, True):
    flags = ['-DESP32', '-DENABLE_BOOT_STAGE']
    if supervisor:
        flags += ['-DSYSTEM_SUPERVISOR', '-DI2C_SDA_PIN=4', '-DI2C_SCL_PIN=5']
    active = run(['g++', '-E', '-P', '-x', 'c++', *flags, '-'], input=setup,
                 text=True, check=True, capture_output=True).stdout
    assert active.index('Serial.begin(') < active.index('Serial.println(previousBootStage)') < active.index('Wire.begin(')
    assert active.count('bootStageMark(BOOT_SUPERVISOR)') == int(supervisor)
    if supervisor:
        assert active.index('bootStageMark(BOOT_SUPERVISOR)') < active.index('supervisorInit()')

header = (root / 'src/base/boot_stage.h').read_text()
ui = (root / 'web_app/src/randers/system.js').read_text()
codes = dict(re.findall(r'(BOOT_\w+)\s*=\s*(\d+)', header))
labels = re.findall(r"'([^']+)'", ui.split('const bootStages = [', 1)[1].split('];', 1)[0])
expected = [
    ('BOOT_UART', 'Запуск UART'),
    ('BOOT_I2C', 'Инициализация I²C'),
    ('BOOT_FS', 'Подключение файловой системы'),
    ('BOOT_CONFIG', 'Загрузка настроек'),
    ('BOOT_GLOBAL', 'Инициализация общих данных'),
    ('BOOT_MODELS', 'Инициализация модулей'),
    ('BOOT_FIRST_LOOP', 'Первый обход модулей'),
    ('BOOT_OTA', 'Инициализация OTA'),
    ('BOOT_SUPERVISOR', 'Запуск контроля задач'),
    ('BOOT_TASKS', 'Создание задач'),
    ('BOOT_NETWORK', 'Инициализация сети'),
    ('BOOT_SERVER', 'Запуск веб-сервера'),
    ('BOOT_SERVICES', 'Запуск сетевых служб'),
    ('BOOT_DEBUG_EXIT', 'Выход в режиме отладки'),
    ('BOOT_COMPLETE', 'Загрузка завершена'),
]
assert len(codes) == len(expected) == len(labels) - 1
assert labels[0] == 'Этап неизвестен'
for number, (name, label) in enumerate(expected, 1):
    assert int(codes[name]) == number and labels[number] == label, name
print('Boot stage resets, RTC corruption, image change, JSON fallback, UART, supervisor and 15 UI codes passed')
