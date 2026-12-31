#pragma once

#ifdef MY_HOME_RESOURCE_PROFILE
#ifdef ESP32
#include <mbedtls/sha256.h>
#else
#include <bearssl/bearssl_hash.h>
#endif

// Reserved updater paths. Never used for user data or served over HTTP.
static const char resourceTemp[] = "/.my-home-resource.tmp";
static const char resourcePending[] = "/.my-home-resource-pages";

static bool resourcePrivate(const String &path) {
  return path.indexOf(".my-home-resource") >= 0;
}

static bool resourcePath(const String &path, const String &category) {
  if (!path.startsWith("/") || path.length() > 127 || path.indexOf("//") >= 0 ||
      path.indexOf("..") >= 0) return false;
  for (size_t i = 0; i < path.length(); i++) {
    char c = path[i];
    if (!(c == '/' || c == '.' || c == '_' || c == '-' ||
          (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
          (c >= '0' && c <= '9'))) return false;
  }
  if (category == "template") {
    String prefix = path.startsWith("/pages_base/rw/") ? "/pages_base/rw/" : "/pages_base/";
    if (!path.startsWith(prefix) || !path.endsWith(".json")) return false;
    String name = path.substring(prefix.length());
    return name.length() > 5 && name[0] != '.' && name.indexOf('/') < 0;
  }
  if (category != "static") return false;
  String name = path.substring(1);
  if (name.length() > 12 && name[0] != '.' && name.indexOf('/') < 0 && name.endsWith(".chunk.js.gz")) return true;
  if (path.startsWith("/tpls/") || path.startsWith("/img/")) {
    name = path.substring(path.startsWith("/tpls/") ? 6 : 5);
    if (!name.length() || name[0] == '.' || name.indexOf('/') >= 0) return false;
    if (path.startsWith("/tpls/")) return name.endsWith(".js.gz");
    return name.endsWith(".jpg") || name.endsWith(".jpeg") || name.endsWith(".png") ||
           name.endsWith(".gif") || name.endsWith(".ico");
  }
  const char *paths[] = {
    "/index.html.gz", "/main.js.gz", "/style.css.gz", "/edit.htm.gz", "/favicon.ico", "/robots.txt",
    "/pages/config-ethernet.json", "/pages/config-mqtt.json", "/pages/config-user.json",
    "/pages/config-wifi.json", "/pages/login.json"
  };
  for (const char *allowed : paths) if (path == allowed) return true;
  return false;
}

static bool resourceAuthorized() {
#ifdef ESP_auth_def
  return is_authentified();
#else
  return true;
#endif
}

static void resourceError(int code, const char *error) {
  server.sendHeader("Cache-Control", "no-store");
  server.send(code, "application/json", String("{\"error\":\"") + error + "\"}");
}

struct ResourceEntry {
  String path, category, sha256;
  size_t size = 0;
};

static int resourceEntry(ResourceEntry &item) {
  if (!resourceAuthorized()) return 401;
  if (server.args() != 7 || server.arg("schema_version") != "1") return 400;
  if (server.arg("profile") != MY_HOME_RESOURCE_PROFILE || server.arg("firmware_version") != VERSION) return 409;
  item.path = server.arg("path");
  item.category = server.arg("category");
  item.sha256 = server.arg("sha256");
  if (!resourcePath(item.path, item.category) || item.sha256.length() != 64) return 400;
  for (size_t i = 0; i < item.sha256.length(); i++) {
    char c = item.sha256[i];
    if (!((c >= '0' && c <= '9') || (c >= 'a' && c <= 'f'))) return 400;
  }
  String length = server.arg("size");
  if (!length.length() || length.length() > 8) return 400;
  item.size = 0;
  for (size_t i = 0; i < length.length(); i++) {
    char c = length[i];
    if (c < '0' || c > '9') return 400;
    item.size = item.size * 10 + (c - '0');
  }
  if (!item.size) return 400;
  // Legacy gzip siblings shadow plain files. Do not delete unknown files.
  if (!item.path.endsWith(".gz") && FileFS.exists(item.path + ".gz")) return 409;
  return 200;
}

static const char *resourceErrorText(int code) {
  switch (code) {
  case 400: return "invalid_entry";
  case 401: return "not_authorized";
  case 409: return "incompatible_entry";
  case 422: return "content_mismatch";
  case 503: return "low_memory";
  case 507: return "insufficient_space";
  default: return "filesystem_error";
  }
}

// Hash the stored bytes, not the decoded HTTP response. Use a bounded buffer.
static bool resourceHash(File &file, size_t size, char *hex) {
  if (!file || file.isDirectory() || file.size() != size) return false;
  uint8_t digest[32], buffer[512];
#ifdef ESP32
  mbedtls_sha256_context ctx;
  mbedtls_sha256_init(&ctx);
#if ESP_ARDUINO_VERSION_MAJOR >= 3
  bool ok = mbedtls_sha256_starts(&ctx, 0) == 0;
#else
  bool ok = mbedtls_sha256_starts_ret(&ctx, 0) == 0;
#endif
#else
  br_sha256_context ctx;
  br_sha256_init(&ctx);
  bool ok = true;
#endif
  size_t remaining = size;
  while (ok && remaining) {
    size_t count = remaining < sizeof(buffer) ? remaining : sizeof(buffer);
    if (file.read(buffer, count) != count) { ok = false; break; }
#ifdef ESP32
#if ESP_ARDUINO_VERSION_MAJOR >= 3
    ok = mbedtls_sha256_update(&ctx, buffer, count) == 0;
#else
    ok = mbedtls_sha256_update_ret(&ctx, buffer, count) == 0;
#endif
#else
    br_sha256_update(&ctx, buffer, count);
#endif
    remaining -= count;
    yield();
  }
#ifdef ESP32
#if ESP_ARDUINO_VERSION_MAJOR >= 3
  if (ok) ok = mbedtls_sha256_finish(&ctx, digest) == 0;
#else
  if (ok) ok = mbedtls_sha256_finish_ret(&ctx, digest) == 0;
#endif
  mbedtls_sha256_free(&ctx);
#else
  if (ok) br_sha256_out(&ctx, digest);
#endif
  if (!ok) return false;
  const char *digits = "0123456789abcdef";
  for (size_t i = 0; i < sizeof(digest); i++) {
    *hex++ = digits[digest[i] >> 4];
    *hex++ = digits[digest[i] & 15];
  }
  *hex = 0;
  return true;
}

static bool resourceMatches(const String &path, const ResourceEntry &item) {
  if (!FileFS.exists(path)) return false;
  File file = FileFS.open(path, "r");
  char hex[65];
  return resourceHash(file, item.size, hex) && item.sha256 == hex;
}

static bool resourceSpace(size_t &freeBytes, size_t &blockBytes) {
#ifdef ESP32
  size_t total = 0, used = 0;
  if (esp_littlefs_info("spiffs", &total, &used) != ESP_OK || !total || used > total) return false;
  blockBytes = 4096;
  freeBytes = total - used;
#else
  FSInfo info;
  if (!FileFS.info(info) || !info.totalBytes || info.usedBytes > info.totalBytes || info.blockSize < 16) return false;
  blockBytes = info.blockSize;
  freeBytes = info.totalBytes - info.usedBytes;
#endif
  return true;
}

static size_t resourceRequired(size_t size, size_t block, bool pendingMarker) {
  // The old file stays in place. Allow for file-chain pointers and metadata COW.
  return ((size + block - 9) / (block - 8) + 2 + (pendingMarker ? 2 : 0)) * block;
}

static bool resourcePagesPending() { return FileFS.exists(resourcePending); }
static bool resourceTemplatesBooted = false;

static void resourceInfo() {
  if (!resourceAuthorized()) return resourceError(401, resourceErrorText(401));
#ifdef ESP32
  if (httpGuardRequest()) return;
#endif
  String out = String("{\"schema_version\":1,\"profile\":\"") + MY_HOME_RESOURCE_PROFILE +
      "\",\"firmware_version\":\"" VERSION "\",\"chip_id\":\"" + getChipId() +
      "\",\"templates_pending\":" + (resourcePagesPending() ? "true" : "false") +
      ",\"templates_booted\":" + (resourceTemplatesBooted ? "true" : "false") + "}";
  server.sendHeader("Cache-Control", "no-store");
  server.send(200, "application/json", out);
}

static void resourcePlan() {
#ifdef ESP32
  if (httpGuardRequest()) return;
#endif
  ResourceEntry item;
  int code = resourceEntry(item);
  if (code != 200) return resourceError(code, resourceErrorText(code));
  bool changed = !resourceMatches(item.path, item);
  size_t freeBytes, block;
  if (!resourceSpace(freeBytes, block)) return resourceError(500, resourceErrorText(500));
  size_t required = changed ? resourceRequired(item.size, block, item.category == "template" && !resourcePagesPending()) : 0;
  String out = String("{\"changed\":") + (changed ? "true" : "false") +
      ",\"free_bytes\":" + String(freeBytes) + ",\"required_bytes\":" + String(required) +
      ",\"can_fit\":" + (freeBytes >= required ? "true" : "false") +
      ",\"templates_pending\":" + (resourcePagesPending() ? "true" : "false") + "}";
  server.sendHeader("Cache-Control", "no-store");
  server.send(200, "application/json", out);
}

static ResourceEntry resourceUploadEntry;
static File resourceUploadFile;
static int resourceUploadCode = 400;
static bool resourceUploadStarted = false, resourceUploadEnded = false, resourceUploadChanged = false;
static size_t resourceUploadBytes = 0;

static void resourceUploadReset() {
  resourceUploadFile.close();
  if (FileFS.exists(resourceTemp)) FileFS.remove(resourceTemp);
  resourceUploadEntry = ResourceEntry();
  resourceUploadCode = 400;
  resourceUploadStarted = resourceUploadEnded = resourceUploadChanged = false;
  resourceUploadBytes = 0;
}

static void resourceUpload() {
  if (!resourceAuthorized()) {
    if (resourceUploadStarted) resourceUploadReset();
    return;
  }
  HTTPUpload &upload = server.upload();
  if (upload.status == UPLOAD_FILE_ABORTED) { resourceUploadReset(); return; }
  if (upload.status == UPLOAD_FILE_START) {
    if (resourceUploadStarted) { resourceUploadCode = 400; return; }
    resourceUploadReset();
    resourceUploadStarted = true;
    resourceUploadCode = resourceEntry(resourceUploadEntry);
    if (resourceUploadCode != 200) return;
    if (upload.name != "file") { resourceUploadCode = 400; return; }
#ifdef ESP32
    if (httpLowMemory()) { resourceUploadCode = 503; return; }
#endif
    resourceUploadChanged = !resourceMatches(resourceUploadEntry.path, resourceUploadEntry);
    if (!resourceUploadChanged) return;
    size_t freeBytes, block;
    if (!resourceSpace(freeBytes, block)) { resourceUploadCode = 500; return; }
    if (freeBytes < resourceRequired(resourceUploadEntry.size, block,
        resourceUploadEntry.category == "template" && !resourcePagesPending())) {
      resourceUploadCode = 507;
      return;
    }
    resourceUploadFile = FileFS.open(resourceTemp, "w");
    if (!resourceUploadFile) resourceUploadCode = 500;
  } else if (upload.status == UPLOAD_FILE_WRITE) {
    if (resourceUploadCode != 200) return;
    if (upload.currentSize > resourceUploadEntry.size - resourceUploadBytes) {
      resourceUploadCode = 422;
      return;
    }
    if (resourceUploadChanged && resourceUploadFile.write(upload.buf, upload.currentSize) != upload.currentSize) {
      resourceUploadCode = 507;
      return;
    }
    resourceUploadBytes += upload.currentSize;
  } else if (upload.status == UPLOAD_FILE_END) {
    resourceUploadFile.close();
    resourceUploadEnded = true;
    if (resourceUploadCode == 200 && (resourceUploadBytes != resourceUploadEntry.size || upload.totalSize != resourceUploadBytes))
      resourceUploadCode = 422;
  }
}

static bool resourceMakeParent(const String &path) {
  int end = path.lastIndexOf('/');
  if (end <= 0) return true;
  String parent = path.substring(0, end);
  if (FileFS.exists(parent)) return true;
  if (parent == "/pages_base/rw" && !FileFS.exists("/pages_base") && !FileFS.mkdir("/pages_base")) return false;
  return FileFS.mkdir(parent);
}

static bool resourceMarkPages() {
  resourceTemplatesBooted = false;
  if (resourcePagesPending()) return true;
  File file = FileFS.open(resourcePending, "w");
  if (!file) return false;
  bool ok = file.write((uint8_t)1) == 1;
  file.close();
  return ok;
}

static void resourceUploadFinish() {
  if (!resourceAuthorized()) {
    if (resourceUploadStarted) resourceUploadReset();
    return resourceError(401, resourceErrorText(401));
  }
  ResourceEntry item;
  int code = resourceEntry(item);
  if (code == 200) {
    code = resourceUploadCode;
    if (!resourceUploadStarted || !resourceUploadEnded || item.path != resourceUploadEntry.path ||
        item.category != resourceUploadEntry.category || item.sha256 != resourceUploadEntry.sha256 ||
        item.size != resourceUploadEntry.size) code = 400;
  }
  bool changed = resourceUploadChanged;
  if (code == 200 && changed) {
    if (!resourceMatches(resourceTemp, item)) code = 422;
    else if (!resourceMakeParent(item.path)) code = 500;
    else if (item.category == "template" && !resourceMarkPages()) code = 507;
    // LittleFS rename replaces the destination atomically. Never remove it first.
    else if (!FileFS.rename(resourceTemp, item.path.c_str())) code = 500;
  }
  resourceUploadReset();
  if (code != 200) return resourceError(code, resourceErrorText(code));
  String out = String("{\"changed\":") + (changed ? "true" : "false") +
      ",\"applied\":" + (changed ? "true" : "false") +
      ",\"templates_pending\":" + (resourcePagesPending() ? "true" : "false") + "}";
  server.sendHeader("Cache-Control", "no-store");
  server.send(200, "application/json", out);
}

// A reset before rename leaves the old file intact. Remove only the updater's temp file.
static void resourceRecover() { resourceUploadReset(); }

// Normal initialization has regenerated module forms. Never reinitialize live hardware here.
static void resourceFormsBooted() {
  resourceTemplatesBooted = resourcePagesPending();
}

// Only the host can verify the expected generated forms after normal boot.
static void resourceFormsVerified() {
  if (!resourceAuthorized()) return resourceError(401, resourceErrorText(401));
  if (server.args() != 3 || server.arg("schema_version") != "1")
    return resourceError(400, resourceErrorText(400));
  if (server.arg("profile") != MY_HOME_RESOURCE_PROFILE || server.arg("firmware_version") != VERSION ||
      (resourcePagesPending() && !resourceTemplatesBooted)) return resourceError(409, resourceErrorText(409));
  if (resourcePagesPending() && !FileFS.remove(resourcePending)) return resourceError(500, resourceErrorText(500));
  resourceTemplatesBooted = false;
  server.sendHeader("Cache-Control", "no-store");
  server.send(200, "application/json", "{\"templates_pending\":false,\"templates_booted\":false}");
}

#endif
