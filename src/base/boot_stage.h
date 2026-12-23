#ifndef MY_HOME_BOOT_STAGE_H
#define MY_HOME_BOOT_STAGE_H

#if defined(ESP32) && defined(ENABLE_BOOT_STAGE)
#include <esp_attr.h>
#include <esp_system.h>
#include <esp_app_desc.h>

// Коды POST /status. Не менять номера уже опубликованных этапов.
enum BootStage {
  BOOT_UART = 1, BOOT_I2C = 2, BOOT_FS = 3, BOOT_CONFIG = 4,
  BOOT_GLOBAL = 5, BOOT_MODELS = 6, BOOT_FIRST_LOOP = 7, BOOT_OTA = 8,
  BOOT_SUPERVISOR = 9, BOOT_TASKS = 10, BOOT_NETWORK = 11, BOOT_SERVER = 12,
  BOOT_SERVICES = 13, BOOT_DEBUG_EXIT = 14, BOOT_COMPLETE = 15
};

struct BootStageRecord {
  uint32_t format;
  uint32_t image;
  uint32_t stage;
  uint32_t checksum;
};

constexpr uint32_t bootStageFormat = 0x42530001;
RTC_NOINIT_ATTR static volatile BootStageRecord bootStageRecord;
static uint32_t bootStageImage;
static uint32_t previousBootStage;

static uint32_t bootStageChecksum(uint32_t image, uint32_t stage) {
  return ((bootStageFormat ^ image) * 16777619u) ^ stage;
}

static void bootStageInit() {
  const uint32_t format = bootStageRecord.format;
  bootStageRecord.format = 0;
  previousBootStage = 0;
  bootStageImage = 0;
  const esp_app_desc_t *app = esp_app_get_description();
  if (!app) return;
  uint32_t hash = 2166136261u;
  bool present = false;
  for (uint8_t byte : app->app_elf_sha256) {
    if (byte) present = true;
    hash = (hash ^ byte) * 16777619u;
  }
  if (!present || !hash) return;
  bootStageImage = hash;
  const auto reason = esp_reset_reason();
  if (reason != ESP_RST_SW && reason != ESP_RST_PANIC && reason != ESP_RST_INT_WDT &&
      reason != ESP_RST_TASK_WDT && reason != ESP_RST_WDT)
    return;
  const uint32_t stage = bootStageRecord.stage;
  if (format == bootStageFormat && bootStageRecord.image == bootStageImage &&
      stage >= BOOT_UART && stage <= BOOT_COMPLETE &&
      bootStageRecord.checksum == bootStageChecksum(bootStageImage, stage))
    previousBootStage = stage;
}

static void bootStageMark(uint32_t stage) {
  if (!bootStageImage) return;
  // После прерванной записи следующий запуск должен показать неизвестный этап.
  bootStageRecord.format = 0;
  __atomic_thread_fence(__ATOMIC_SEQ_CST);
  bootStageRecord.image = bootStageImage;
  bootStageRecord.stage = stage;
  bootStageRecord.checksum = bootStageChecksum(bootStageImage, stage);
  __atomic_thread_fence(__ATOMIC_SEQ_CST);
  bootStageRecord.format = bootStageFormat;
}
#else
#define bootStageMark(stage) ((void)0)
#endif

#endif
