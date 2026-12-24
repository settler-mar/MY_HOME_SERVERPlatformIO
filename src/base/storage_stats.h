#pragma once

enum StorageGroup {StorageCounter, StorageHeating, StorageRules, StoragePages, StorageOther, StorageGroups};

#ifdef SYSTEM_STATUS
struct StorageTotals {
  uint32_t attempts, saved, skipped, errors, shortWrites, renames;
  uint64_t bytes;
};

struct StorageWindow {
  uint32_t slot, saved;
  uint64_t bytes;
};

static StorageTotals storageTotals[StorageGroups];
static StorageWindow storageHour[12];
static uint32_t storageLast;
static bool storageSaved;
#ifdef ESP32
static portMUX_TYPE storageMux = portMUX_INITIALIZER_UNLOCKED;
// esp_littlefs_info() scans the partition and blocks for ~170 ms. The HTTP
// handler reads the cached fields below; a dedicated task refreshes them.
static volatile bool storageInfoDirty = true;
static uint32_t storageInfoTotal, storageInfoUsed, storageInfoCheckedAt;
static bool storageInfoValid, storageInfoReady;
#endif

struct StorageLock {
  StorageLock() {
#ifdef ESP32
    portENTER_CRITICAL(&storageMux);
#endif
  }
  ~StorageLock() {
#ifdef ESP32
    portEXIT_CRITICAL(&storageMux);
#endif
  }
};

static uint32_t storageSeconds() {
#ifdef ESP32
  return esp_timer_get_time() / 1000000ULL;
#else
  return micros64() / 1000000ULL;
#endif
}
#endif

// One scope per application save. Filesystem operations run outside the lock.
class StorageWrite {
#ifdef SYSTEM_STATUS
  StorageGroup group;
  size_t count = 0;
  bool shortWrite = false, saved = false, skipped = false;
  uint8_t renames = 0;
public:
  explicit StorageWrite(StorageGroup id) : group(id) {}
  void bytes(size_t actual, size_t expected) {
    count = actual;
    shortWrite = actual < expected;
  }
  void success() { saved = true; }
  void skip() { skipped = true; }
  void renameAttempt() { renames++; }
  ~StorageWrite() {
    StorageLock lock;
    uint32_t now = storageSeconds();
    uint32_t slot = now / 300;
    StorageWindow& window = storageHour[slot % 12];
    if (window.slot != slot)
      window = {slot, 0, 0};
    StorageTotals& total = storageTotals[group];
    total.attempts++;
    total.bytes += count;
    total.shortWrites += shortWrite;
    total.renames += renames;
    window.bytes += count;
    if (skipped)
      total.skipped++;
    else if (saved && !shortWrite) {
      total.saved++;
      window.saved++;
      storageLast = now;
      storageSaved = true;
#ifdef ESP32
      storageInfoDirty = true;
#endif
    } else {
      total.errors++;
#ifdef ESP32
      storageInfoDirty = true;
#endif
    }
  }
#else
public:
  explicit StorageWrite(StorageGroup) {}
  void bytes(size_t, size_t) {}
  void success() {}
  void skip() {}
  void renameAttempt() {}
#endif
};

#if defined(SYSTEM_STATUS) && defined(ESP32)
#include <esp_littlefs.h>

static void storageInfoRefresh() {
  size_t capacity = 0, occupied = 0;
  const bool ok = esp_littlefs_info("spiffs", &capacity, &occupied) == ESP_OK &&
                  capacity && occupied <= capacity;
  const uint32_t now = storageSeconds();
  StorageLock lock;
  storageInfoCheckedAt = now;
  storageInfoValid = ok;
  if (ok) {
    storageInfoTotal = capacity;
    storageInfoUsed = occupied;
  }
  storageInfoReady = true;
}

static void storageInfoWorker(void*) {
  storageInfoRefresh();
  storageInfoDirty = false;
  for (;;) {
    vTaskDelay(pdMS_TO_TICKS(2000));
    if (storageInfoDirty) {
      storageInfoDirty = false;
      storageInfoRefresh();
    }
  }
}

static TaskHandle_t storageInfoTask = nullptr;

// Returns false when FreeRTOS cannot allocate the worker.
static bool storageInfoInit() {
  if (storageInfoTask) return true;
  return xTaskCreatePinnedToCore(storageInfoWorker, "storageInfo",
      2560, nullptr, 0, &storageInfoTask, 0) == pdPASS;
}
#endif
