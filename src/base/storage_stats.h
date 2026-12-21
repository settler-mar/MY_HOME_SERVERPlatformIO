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
    } else
      total.errors++;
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
