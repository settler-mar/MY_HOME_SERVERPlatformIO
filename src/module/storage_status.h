#pragma once

// POST /status only. Keep the existing response when the optional array cannot fit.
static void addStorageStatus(JsonDocument& reply) {
  if (reply.capacity() - reply.memoryUsage() < JSON_OBJECT_SIZE(1) + JSON_ARRAY_SIZE(7 + StorageGroups) +
      StorageGroups * JSON_ARRAY_SIZE(7))
    return;
  uint32_t total = 0, used = 0, checkedAgo = 0;
  bool valid;
#ifdef ESP32
  // Values come from the storageInfo background task to avoid the ~170 ms
  // esp_littlefs_info() scan inside the HTTP handler.
  {
    StorageLock lock;
    valid = storageInfoValid;
    if (valid) {
      total = storageInfoTotal;
      used = storageInfoUsed;
    }
    checkedAgo = storageInfoReady ? storageSeconds() - storageInfoCheckedAt : 0;
  }
#else
  // FSInfo on ESP8266 LittleFS reads cached values and returns in microseconds.
  static uint32_t cachedTotal, cachedUsed, checkedAt;
  static bool checkedOnce, cachedValid;
  const uint32_t now = storageSeconds();
  if (!checkedOnce || now - checkedAt >= 300) {
    checkedOnce = true;
    FSInfo fs;
    cachedValid = FileFS.info(fs);
    if (cachedValid) {
      cachedTotal = fs.totalBytes;
      cachedUsed = fs.usedBytes;
      cachedValid = cachedTotal && cachedUsed <= cachedTotal;
    }
    checkedAt = now;
  }
  valid = cachedValid;
  total = cachedTotal;
  used = cachedUsed;
  checkedAgo = now - checkedAt;
#endif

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
  data.add(checkedAgo);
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
