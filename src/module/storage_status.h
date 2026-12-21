#pragma once

#ifdef ESP32
#include <esp_littlefs.h>
#endif

// POST /status only. Keep the existing response when the optional array cannot fit.
static void addStorageStatus(JsonDocument& reply) {
  if (reply.capacity() - reply.memoryUsage() < JSON_OBJECT_SIZE(1) + JSON_ARRAY_SIZE(7 + StorageGroups) +
      StorageGroups * JSON_ARRAY_SIZE(7))
    return;
  static uint32_t checked, total, used;
  static bool checkedOnce, valid;
  const uint32_t now = storageSeconds();
  if (!checkedOnce || now - checked >= 300) {
    checkedOnce = true;
#ifdef ESP32
    // FileFS.begin() mounts the default ESP32 partition named "spiffs".
    size_t capacity = 0, occupied = 0;
    valid = esp_littlefs_info("spiffs", &capacity, &occupied) == ESP_OK &&
            capacity && occupied <= capacity;
    if (valid) {
      total = capacity;
      used = occupied;
    }
#else
    FSInfo fs;
    valid = FileFS.info(fs);
    if (valid) {
      total = fs.totalBytes;
      used = fs.usedBytes;
      valid = total && used <= total;
    }
#endif
    checked = now;
  }

  StorageTotals groups[StorageGroups];
  uint32_t saved = 0, last, seconds;
  uint64_t bytes = 0;
  bool hasLast;
  {
    StorageLock lock;
    seconds = storageSeconds();
    last = storageLast;
    hasLast = storageSaved;
    memcpy(groups, storageTotals, sizeof(groups));
    for (const auto& window : storageHour) {
      if (seconds / 300 - window.slot < 12) {
        saved += window.saved;
        bytes += window.bytes;
      }
    }
  }
  JsonArray data = reply.createNestedArray("storage");
  if (valid) {
    data.add(total);
    data.add(used);
  } else {
    data.add(nullptr);
    data.add(nullptr);
  }
  data.add(saved);
  data.add(bytes);
  if (hasLast) data.add(seconds - last);
  else data.add(nullptr);
  data.add(seconds < 3600 ? seconds : 3300 + seconds % 300);
  data.add(now - checked);
  for (const auto& group : groups) {
    JsonArray row = data.createNestedArray();
    row.add(group.attempts);
    row.add(group.saved);
    row.add(group.bytes);
    row.add(group.skipped);
    row.add(group.errors);
    row.add(group.shortWrites);
    row.add(group.renames);
  }
}
