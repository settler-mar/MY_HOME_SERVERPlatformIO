#ifndef WEB_SERVER
#define WEB_SERVER

#include <base/i2c_detector.h>

#ifdef ESP32
#include <WebServer.h>
#include <esp_heap_caps.h>
#ifdef TWO_CORE
extern TaskHandle_t loop_core0_handle;
extern TaskHandle_t loop_core1_handle;
#endif
#ifdef WEB_COREDUMP
#include <esp_core_dump.h>
#include <esp_partition.h>
void supervisorFeedTask();
#endif
#if ESP_ARDUINO_VERSION_MAJOR >= 3
// Chrome может открыть TCP-соединение заранее и оставить его без запроса.
// Пока ждём первый байт, даём другим клиентам доступ к WebServer.
class MyHomeWebServer : public WebServer {
  struct WaitingClient {
    NetworkClient client;
    unsigned long since = 0;
    bool used = false;
  };
  WaitingClient waiting[2];

public:
  using WebServer::WebServer;

  void handleClient() override {
    if (_currentStatus == HC_WAIT_CLOSE) {
      WebServer::handleClient();
      return;
    }

    for (auto& slot : waiting) {
      if (!slot.used) continue;
      if (!slot.client.connected() || millis() - slot.since > HTTP_MAX_DATA_WAIT) {
        slot.client.stop();
        slot.used = false;
        continue;
      }
      if (!slot.client.available()) continue;
      // Даже при заполненных слотах обслуживаем готовый запрос.
      slot.used = _currentStatus == HC_WAIT_READ;
      std::swap(_currentClient, slot.client);
      std::swap(_statusChange, slot.since);
      _currentStatus = HC_WAIT_READ;
      break;
    }

    WebServer::handleClient();
    // После возврата HC_WAIT_READ означает, что разбор запроса ещё не начался.
    if (_currentStatus != HC_WAIT_READ) return;
    for (auto& slot : waiting) {
      if (slot.used) continue;
      slot.client = _currentClient;
      slot.since = _statusChange;
      slot.used = true;
      _currentClient = NetworkClient();
      _currentStatus = HC_NONE;
      return;
    }
  }
};
MyHomeWebServer server(HTTP_PORT);
#else
WebServer server(HTTP_PORT);
#endif
#include "MyRequestMidleware.h"
#else
#include <ESP8266WebServer.h>
ESP8266WebServer server(HTTP_PORT);
#endif

void returnFail(String msg)
{
  server.send(500, "text/plain", msg + "\r\n");
}

File fsUploadFile;

String getContentType(String filename)
{
  if (server.hasArg("download"))
    return "application/octet-stream";
  elif (filename.endsWith(".htm")) return "text/html; charset=utf-8";
  elif (filename.endsWith(".html")) return "text/html; charset=utf-8";
  elif (filename.endsWith(".css")) return "text/css; charset=utf-8";
  elif (filename.endsWith(".js")) return "application/javascript; charset=utf-8";
  elif (filename.endsWith(".json")) return "application/json; charset=utf-8";
  elif (filename.endsWith(".png")) return "image/png";
  elif (filename.endsWith(".gif")) return "image/gif";
  elif (filename.endsWith(".jpg")) return "image/jpeg";
  elif (filename.endsWith(".ico")) return "image/x-icon";
  elif (filename.endsWith(".xml")) return "text/xml";
  elif (filename.endsWith(".pdf")) return "application/x-pdf";
  elif (filename.endsWith(".zip")) return "application/x-zip";
  elif (filename.endsWith(".gz")) return "application/x-gzip";
  return "text/plain";
}

bool handleFileRead(String path)
{
  to_debug(3, "handleFileRead: ", path);
  if (path.endsWith("/"))
    path += "index.html";
  // Short-circuit well-known noisy probes we don't serve, to avoid vfs E-logs.
  if (path == "/description.xml" || path == "/apple-touch-icon.png" ||
      path == "/apple-touch-icon-precomposed.png" || path == "/robots.txt")
  {
    server.send(404, "text/plain", "");
    return true;
  }
  String contentType = getContentType(path);

  // JS/CSS filenames are stable between releases, so revalidate them to avoid
  // keeping an old UI after an OTA update. Images remain safely cacheable.
  bool is_code_bundle = path.endsWith(".js") || path.endsWith(".css");
  bool is_bundle = path.endsWith(".jpg") || path.endsWith(".png") ||
                   path.endsWith(".ico") || path.endsWith(".gif") ||
                   path.startsWith("/tpls/");
  if (is_code_bundle)
    server.sendHeader("Cache-Control", "no-cache");
  else if (is_bundle)
    server.sendHeader("Cache-Control", "public, max-age=3600");

  // Pre-gzipped sibling (foo.js.gz) is preferred — ~3-4× smaller over the wire.
  String gzPath = path + ".gz";
  if (FileFS.exists(gzPath))
  {
    File file = FileFS.open(gzPath, "r");
    // streamFile() already appends Content-Encoding: gzip when the on-disk
    // name ends in .gz — do not add it again or Chrome double-decodes and
    // fails with ERR_CONTENT_DECODING_FAILED.
    server.streamFile(file, contentType);
    return true;
  }
  if (FileFS.exists(path))
  {
    File file = FileFS.open(path, "r");
    server.streamFile(file, contentType);
    return true;
  }
  return false;
}

boolean isStatic(String filename)
{
  if (filename.endsWith(".css"))
    return true;
  elif (filename.endsWith(".js")) return true;
  elif (filename.endsWith(".png")) return true;
  elif (filename.endsWith(".gif")) return true;
  elif (filename.endsWith(".jpg")) return true;
  elif (filename.endsWith(".jpeg")) return true;
  elif (filename.endsWith(".ico")) return true;
  elif (filename.endsWith(".html")) return true;
  elif (filename.endsWith(".json")) return true;
  elif (filename.endsWith(".txt")) return true;
  elif (filename.endsWith(".htm")) return true;
  elif (filename.endsWith(".csv")) return true;
  return false;
}

void handleNotFound()
{
  String message = "File Not Found\n\n";
  message += "URI: ";
  message += server.uri();
  message += "\nMethod: ";
  message += (server.method() == HTTP_GET) ? "GET" : "POST";
  message += "\nArguments: ";
  message += server.args();
  message += "\n";

  for (uint8_t i = 0; i < server.args(); i++)
  {
    message += " " + server.argName(i) + ": " + server.arg(i) + "\n";
  }
  message += "=================";

  server.send(404, "text/plain", message);
}

#ifdef ESP32
static bool http_upload_rejected = false;

bool httpLowMemory()
{
  static bool limited = false;
  const uint32_t caps = MALLOC_CAP_INTERNAL | MALLOC_CAP_DMA;
  const size_t free_bytes = heap_caps_get_free_size(caps);
  const size_t largest = heap_caps_get_largest_free_block(caps);
  if (limited)
    limited = free_bytes < 24000 || largest < 12000;
  else
    limited = free_bytes < 16000 || largest < 8000;
  return limited;
}

void httpLowMemoryReply(const char* header, const char* body)
{
  auto client = server.client();
  client.write(reinterpret_cast<const uint8_t*>(header), strlen(header));
  client.write(reinterpret_cast<const uint8_t*>(body), strlen(body));
  client.stop();
}

bool httpGuardRequest()
{
  if (!httpLowMemory())
    return false;

#ifdef ESP_auth_def
  const bool authorized = is_authentified();
#else
  const bool authorized = true;
#endif
  if (authorized && server.method() == HTTP_GET && server.uri() == "/info")
  {
    const uint32_t caps = MALLOC_CAP_INTERNAL | MALLOC_CAP_DMA;
    char body[384];
    snprintf(body, sizeof(body),
             "{\"version\":\"%s\",\"config_name\":\"%s\",\"run_time\":%lu,"
             "\"http_low_memory\":true,\"dma_heap_free\":%u,"
             "\"dma_heap_min\":%u,\"dma_heap_largest\":%u}",
             VERSION, CONFIG_FILE, millis(), (unsigned)heap_caps_get_free_size(caps),
             (unsigned)heap_caps_get_minimum_free_size(caps),
             (unsigned)heap_caps_get_largest_free_block(caps));
    httpLowMemoryReply("HTTP/1.1 200 OK\r\nContent-Type: application/json\r\n"
                       "Cache-Control: no-store\r\nConnection: close\r\n\r\n", body);
    return true;
  }
#ifdef wifi_ota
  if (authorized && server.method() == HTTP_GET && server.uri() == "/wifi_ota" &&
      heap_caps_get_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT) >= 4096 &&
      heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT) >= 2048)
  {
    wifi_ota_start();
    httpLowMemoryReply("HTTP/1.1 200 OK\r\nContent-Type: text/plain\r\nConnection: close\r\n\r\n",
                       "OTA start");
    return true;
  }
#endif
  httpLowMemoryReply("HTTP/1.1 503 Service Unavailable\r\nContent-Type: application/json\r\n"
                     "Retry-After: 15\r\nCache-Control: no-store\r\nConnection: close\r\n\r\n",
                     "{\"error\":\"low_memory\"}");
  return true;
}
#endif

#ifdef COUNTER_PINS
static void counterInvalidateArchive(const String &path);
#endif

void handleFileUpload()
{
#ifdef ESP_auth_def
  if (!is_authentified())
    return;
#endif

  if (server.uri() != "/edit")
    return;
  HTTPUpload &upload = server.upload();
  if (upload.status == UPLOAD_FILE_START)
  {
#ifdef ESP32
    http_upload_rejected = httpLowMemory();
    if (http_upload_rejected)
      return;
#endif
    String filename = upload.filename;
    if (!filename.startsWith("/"))
      filename = "/" + filename;
    Serial.print("handleFileUpload Name: ");
    Serial.println(filename);
    fsUploadFile = FileFS.open(filename, "w");
#ifdef COUNTER_PINS
    if (fsUploadFile)
      counterInvalidateArchive(filename);
#endif
    filename = String();
  }
  elif (upload.status == UPLOAD_FILE_WRITE)
  {
    // DBG_OUTPUT_PORT.print("handleFileUpload Data: "); DBG_OUTPUT_PORT.println(upload.currentSize);
    if (fsUploadFile)
      fsUploadFile.write(upload.buf, upload.currentSize);
  }
  elif (upload.status == UPLOAD_FILE_END)
  {
    if (fsUploadFile)
      fsUploadFile.close();
    Serial.print("handleFileUpload Size: ");
    Serial.println(upload.totalSize);
    Serial.print("handleFileUpload to: ");
    Serial.println(upload.filename);
  }
}

void handleFileDelete()
{
  if (server.args() == 0)
    return server.send(500, "text/plain", "BAD ARGS");
  String path = server.arg(0);
  Serial.println("handleFileDelete: " + path);
  if (path == "/")
    return server.send(500, "text/plain", "BAD PATH");
  if (!FileFS.exists(path))
    return server.send(404, "text/plain", "FileNotFound");
#ifdef COUNTER_PINS
  if (FileFS.remove(path))
    counterInvalidateArchive(path);
#else
  FileFS.remove(path);
#endif
  server.send(200, "text/plain", "");
  path = String();
}

void handleFileCreate()
{
  if (server.args() == 0)
    return server.send(500, "text/plain", "BAD ARGS");
  String path = server.arg(0);
  Serial.println("handleFileCreate: " + path);
  if (path == "/")
    return server.send(500, "text/plain", "BAD PATH");
  if (FileFS.exists(path))
    return server.send(500, "text/plain", "FILE EXISTS");
  File file = FileFS.open(path, "w");
  if (file)
    file.close();
  else
    return server.send(500, "text/plain", "CREATE FAILED");
#ifdef COUNTER_PINS
  counterInvalidateArchive(path);
#endif
  server.send(200, "text/plain", "");
  path = String();
}

void handleStatus()
{
  String json;
  json = "{\"type\":\"";
  json += (String)FS_Name;
  json += "\", \"isOk\":";

#ifdef ESP32
  json += F("\"true\", \"totalBytes\":\"");
  json += FileFS.totalBytes();
  json += F("\", \"usedBytes\":\"");
  json += FileFS.usedBytes();
  json += "\"}";
#else
  FSInfo fs_info;
  json.reserve(128);

  FileFS.info(fs_info);

  json += F("\"true\", \"totalBytes\":\"");
  json += fs_info.totalBytes;
  json += F("\", \"usedBytes\":\"");
  json += fs_info.usedBytes;
  json += "\"}";
#endif
  server.send(200, "application/json", json);
}

void handleFileList()
{
  if (!server.hasArg("dir"))
  {
    server.send(500, "text/plain", "BAD ARGS");
    return;
  }

  String path = server.arg("dir");
  Serial.println("handleFileList: " + path);
#ifdef ESP32
  File dir = FileFS.open(path);
#else
  Dir dir = FileFS.openDir(path);
#endif
  path = String();

  String output = "[";
  while_dir()
  {
    getEntry;
    if (output != "[")
      output += ',';

    output += "{\"type\":\"";
    output += (isDir(entry)) ? "dir" : "file";
    if (!isDir(entry))
    {
      output += "\",\"size\":\"";
      output += formatBytes(dir_size);
    }
    output += "\",\"name\":\"";
    output += String(dir_name());

    output += "\"}";
#ifdef ESP32
    file = dir.openNextFile();
#endif
  }

  output += "]";
  server.send(200, "text/json", output);
}

void main_values()
{
  ValueCodeBuffer knownCodes;
#ifdef WEB_VALUES_STATIC_BUFFER
  JsonDocument &root = webValuesBuffer;
#else
  DynamicJsonDocument root(WEB_VALUES_PAGE_CAPACITY);
#endif
  if (!knownCodes.data() || root.capacity() == 0)
  {
    server.send(503, "text/plain", "Values temporarily unavailable");
    return;
  }
  bool hasArg = server.args() > 0;
#if defined(ESP32) && defined(HEAP_FAILURE_DIAGNOSTICS)
  const uint32_t started_ms = millis();
  const uint32_t caps = MALLOC_CAP_INTERNAL | MALLOC_CAP_DMA;
  const unsigned free_before = heap_caps_get_free_size(caps);
  const unsigned min_before = heap_caps_get_minimum_free_size(caps);
  const IPAddress peer = server.client().remoteIP();
#endif
  server.setContentLength(CONTENT_LENGTH_UNKNOWN);
  server.send(200, "text/json", "");
  server.sendContent("[");
  bool hasValue = false;
  bool hasSystemValue = false;
  String systemGroup = "{\"title\":\"System\",\"data\":[";
  // DynamicJsonDocument root(25240);
  // JsonArray root = doc.createArray();
  if (not hasArg or server.hasArg("lan"))
  {
    /*DynamicJsonDocument data(256);
    data["title"] = "ssid";
    data["href"] = "";
    data["code"] = "wifi";
    data["type"] = "in.text";
    data["val"] = config.ssid;
    // root.add(data);
    String out_blk;
    serializeJson(data, out_blk);
    out += out_blk;*/
#if !defined(ETHERNET_ONLY) && !defined(NETWORK_ETHERNET_ONLY)
    systemGroup += "{\"code\":\"wifi\",\"type\":\"in.text\",\"val\":\"" + config.ssid + "\"}";
    hasSystemValue = true;
#endif
  }
  if (not hasArg or server.hasArg("lan"))
  {
    /*DynamicJsonDocument data(256);
    data["title"] = "rssi";
    data["href"] = "";
    data["code"] = "rssi";
    data["type"] = "in.text";
    data["val"] = config.rssi;
    // root.add(data);
    String out_blk;
    serializeJson(data, out_blk);
    out += out_blk;*/
#if !defined(ETHERNET_ONLY) && !defined(NETWORK_ETHERNET_ONLY)
    // Hide RSSI when the user picked ETH_ONLY at runtime — WiFi is off and the
    // cached value is stale (typically -100), which misleads diagnostics.
#ifdef ETH_PHY_TYPE
    if (config.network_priority != NETWORK_PRIORITY_ETH_ONLY) {
#endif
    if (hasSystemValue) systemGroup += ",";
    systemGroup += "{\"code\":\"rssi\",\"type\":\"in.text\",\"val\":\"" + config.rssi + "\"}";
    hasSystemValue = true;
#ifdef ETH_PHY_TYPE
    }
#endif
#endif
  }
  if (not hasArg or server.hasArg("millis"))
  {
    /*DynamicJsonDocument data(256);
    data["title"] = "run time";
    data["href"] = "";
    data["code"] = "millis";
    data["type"] = "in.text";
    data["val"] = millis();
    // root.add(data);
    String out_blk;
    serializeJson(data, out_blk);*/
    if (hasSystemValue) systemGroup += ",";
    systemGroup += "{\"code\":\"millis\",\"type\":\"in.text\",\"val\":\"" + String(millis()) + "\"}";
    hasSystemValue = true;
  }
#ifdef ESP32
#ifdef ETH_PHY_TYPE
  if (not hasArg or server.hasArg("network_priority"))
  {
    if (hasSystemValue) systemGroup += ",";
    systemGroup += "{\"code\":\"network_priority\",\"type\":\"in.text\",\"val\":\"" + networkPriorityToString(config.network_priority) + "\"}";
    hasSystemValue = true;
  }
#endif
#endif

  if (hasSystemValue) {
    systemGroup += "]}";
    server.sendContent(systemGroup);
    hasValue = true;
  }
  if (sendValModelResponse(_firstModel, hasArg, hasValue, root, knownCodes.data())) {
    server.sendContent("]");
    server.sendContent("");
  }
#if defined(ESP32) && defined(HEAP_FAILURE_DIAGNOSTICS)
  const unsigned free_after = heap_caps_get_free_size(caps);
  const unsigned min_after = heap_caps_get_minimum_free_size(caps);
  static uint32_t last_report_ms = 0;
  if (!last_report_ms || millis() - last_report_ms >= 30000UL ||
      (min_after < min_before && min_after < 8000)) {
    last_report_ms = millis();
    char report[155];
    snprintf(report, sizeof(report),
             "HTTP /values peer=%u.%u.%u.%u args=%u ms=%lu dma=%u->%u min=%u->%u",
             peer[0], peer[1], peer[2], peer[3], (unsigned)hasArg,
             (unsigned long)(last_report_ms - started_ms), free_before, free_after,
             min_before, min_after);
    Serial.println(report);
  }
#endif
}

#ifdef WEB_REBOOT
void softRestart()
{
  server.send(200, "text/html", "reset....");
  delay(100);
#ifdef ESP32
  // WiFi.forceSleepBegin();
  ESP.restart();
#else
  // ESP.restart();
  // ESP.reset();
  // delay(100);
  WiFi.forceSleepBegin();
  // wdt_reset();
  ESP.restart();
  // while (1)
  // wdt_reset();
#endif
}
#endif

void main_info()
{
  String out = "{\n\"fr_name\":\"" + (String)FR_NAME + "\",\n";
  out += "\"version\":\"" + (String)VERSION + "\",\n";
  out += "\"name\":\"" + config.name + "\",\n";
  out += "\"chip_id\":\"" + getChipId() + "\",\n";
  out += "\"flesh_size\":\"" + (String)getFlashSize() + "\",\n";
  out += "\"flash_chip_speed\":\"" + (String)ESP.getFlashChipSpeed() + "\",\n";
  out += "\"flash_chip_revision\":\"" + (String)getChipRevision() + "\",\n";
#if defined(MQTT_CLIENT) && !defined(SYSTEM_STATUS)
  out += "\"mqtt_attempts\":" + String(__atomic_load_n(&mqttAttempts, __ATOMIC_RELAXED)) + ",\n";
  appendMqttStats(out);
#endif
#if defined(ESP8266) && defined(UMM_INFO) && !defined(SYSTEM_STATUS)
  out += "\"internal_heap_largest\":" + String(ESP.getMaxFreeBlockSize()) + ",\n";
#endif
#ifdef ETHERNET_ONLY
  out += "\"ssid\":\"\",\n";
  out += "\"rssi\":\"-100\",\n";
#else
  out += "\"ssid\":\"" + (String)WiFi.SSID() + "\",\n";
  out += "\"rssi\":\"" + (String)WiFi.RSSI() + "\",\n";
#endif
  out += "\"mac\":\"" + GetMacAddress() + "\",\n";

  out += "\"flash_counter\":\"" + (String)__COUNTER__ + "\",\n";
  out += "\"flash_date\":\"" + (String)__DATE__ + "\",\n";
  out += "\"flash_timestamp\":\"" + (String)__TIMESTAMP__ + "\",\n";
  out += "\"flash_heap\":\"" + getHeap + "\",\n";
#ifdef ESP32
  const uint32_t dma_caps = MALLOC_CAP_INTERNAL | MALLOC_CAP_DMA;
  out += "\"dma_heap_total\":" + (String)heap_caps_get_total_size(dma_caps) + ",\n";
  out += "\"dma_heap_free\":" + (String)heap_caps_get_free_size(dma_caps) + ",\n";
  out += "\"dma_heap_min\":" + (String)heap_caps_get_minimum_free_size(dma_caps) + ",\n";
  out += "\"dma_heap_largest\":" + (String)heap_caps_get_largest_free_block(dma_caps) + ",\n";
#ifdef TWO_CORE
  if (loop_core0_handle && loop_core1_handle) {
    out += "\"loop_core0_stack_min\":" + (String)uxTaskGetStackHighWaterMark(loop_core0_handle) + ",\n";
    out += "\"loop_core1_stack_min\":" + (String)uxTaskGetStackHighWaterMark(loop_core1_handle) + ",\n";
  }
#endif
#endif
  out += "\"fs_name\":\"" + (String)FS_Name + "\",\n";
  out += "\"config_name\":\"" + (String)CONFIG_FILE + "\",\n";
  out += "\"run_time\":" + (String)millis() + "\n";
  // out+=PLATFORMIO_CORE_DIR+"\n";
  out += "}";
  server.send(200, "text/html", out);
}

void firmware_config()
{
  String out = config.name + "\n";
#ifdef ESP32
  File dir = FileFS.open("/config");
#else
  Dir dir = FileFS.openDir("/config");
#endif
  while_dir()
  {
    out += "\n";
    out += (String)dir_name() + "   ";

    dir_open_file;
    if (!f)
    {
      out = "Read error\n\n";
      continue;
    }

    out += String(f.size());
    out += "\n---\n";

    while (f.available())
    {
      out += f.readStringUntil('\n');
      out += "\n";
    }
#ifdef ESP32
    file = dir.openNextFile();
#endif
  }
  server.send(200, "text/html", out);
}

void main_i2c()
{
  to_debug(2, "main_i2c");
  byte error, address;
  int nDevices;
  nDevices = 0;

  String out = "[";

  for (address = 1; address < 127; address++)
  {
    // The i2c_scanner uses the return value of
    // the Write.endTransmisstion to see if
    // a device did acknowledge to the address.
    Wire.beginTransmission(address);
    error = Wire.endTransmission();
    delay(1);

    if (error == 0)
    {
      if (nDevices > 0)
      {
        out += ",";
      }
      out += "{\"addr\":";
      out += "\"0x" + PrintBytes(address) + "\",";
      out += "\"status\":\"OK\",";
      byte devId = I2CDiscoverDevice(&Wire, address);
      yield();
      out += "\"dev_id\":" + String(devId) + ",";
      out += "\"dev_name\":\"" + I2CDeviceName(devId) + "\"";
      out += "}";

      nDevices++;
    }
    elif (error == 4)
    {
      if (nDevices > 0)
      {
        out += ",";
      }
      out += "{\"addr\":\"";
      out += "0x" + PrintBytes(address);
      out += "\",\"status\":\"err\"}";
      nDevices++;
    }
  }

  out += "]";
  server.send(200, "text/html", out);
  to_debug(2, "i2c scan done: ", out);
}

void base_types()
{
  DynamicJsonDocument root(2048);
  {
    JsonArray resurce = root.createNestedArray("addr_all");
    {
      JsonObject data = resurce.createNestedObject();
      data["type"] = "select";
      data["name"] = "mode";
      JsonObject variant = data.createNestedObject("variant");
      variant["l"] = "Local";
#ifdef MQTT_CLIENT
      variant["m"] = "MQTT";
#endif
#ifdef NARODMON_CLIENT
      variant["n"] = "narodmon (only out)";
#endif
#ifdef MODULE2MODULE
      variant["e"] = "module2module(only out)";
#endif
    }
    {
      JsonObject data = resurce.createNestedObject();
      data["type"] = "parent";
    }
  }
  {
    JsonArray resurce = root.createNestedArray("addr_out");
    {
      JsonObject data = resurce.createNestedObject();
      data["type"] = "select";
      data["name"] = "mode";
      JsonObject variant = data.createNestedObject("variant");
      variant["l"] = "Local";
#ifdef MQTT_CLIENT
      variant["m"] = "MQTT";
#endif
#ifdef NARODMON_CLIENT
      variant["n"] = "narodmon";
#endif
#ifdef MODULE2MODULE
      variant["e"] = "module2module";
#endif
    }
    {
      JsonObject data = resurce.createNestedObject();
      data["type"] = "parent";
    }
  }
  {
    JsonArray resurce = root.createNestedArray("addr_in");
    {
      JsonObject data = resurce.createNestedObject();
      data["type"] = "select";
      data["name"] = "mode";
      JsonObject variant = data.createNestedObject("variant");
      variant["l"] = "Local";
#ifdef MQTT_CLIENT
      variant["m"] = "MQTT";
#endif
    }
    {
      JsonObject data = resurce.createNestedObject();
      data["type"] = "parent";
    }
  }
  {
    JsonArray resurce = root.createNestedArray("if_input");
    {
      JsonObject data = resurce.createNestedObject();
      data["name"] = "v1";
      data["type"] = "addr_in";
    }
    {
      JsonObject data = resurce.createNestedObject();
      data["type"] = "select";
      data["name"] = "mode";
      JsonObject variant = data.createNestedObject("variant");
      variant["="] = " = ";
      variant["!="] = " != ";
      variant[">"] = " > ";
      variant[">="] = " >= ";
      variant["<="] = " <= ";
      variant["<"] = " < ";
    }
    {
      JsonObject data = resurce.createNestedObject();
      data["name"] = "v2";
      data["type"] = "input";
    }
  }

  String out;
  serializeJson(root, out);
  server.send(200, "text/html", out);
}

void replyOK()
{
  server.send(200, "text/html", "");
}

#ifdef WEB_COREDUMP
const esp_partition_t *coredumpPartition()
{
  return esp_partition_find_first(ESP_PARTITION_TYPE_DATA,
                                  ESP_PARTITION_SUBTYPE_DATA_COREDUMP, NULL);
}

void handleCoredumpInfo()
{
  DynamicJsonDocument reply(768);
  size_t address = 0;
  size_t size = 0;
  esp_err_t image_result = esp_core_dump_image_get(&address, &size);
  esp_err_t check_result = esp_core_dump_image_check();
  reply["available"] = image_result == ESP_OK && check_result == ESP_OK;
  reply["image_error"] = esp_err_to_name(image_result);
  reply["check_error"] = esp_err_to_name(check_result);
  reply["address"] = address;
  reply["size"] = size;

  char panic_reason[256] = {};
  if (esp_core_dump_get_panic_reason(panic_reason, sizeof(panic_reason)) == ESP_OK)
    reply["panic_reason"] = panic_reason;

  esp_core_dump_summary_t summary = {};
  if (esp_core_dump_get_summary(&summary) == ESP_OK)
  {
    reply["exception_task"] = summary.exc_task;
    reply["exception_pc"] = summary.exc_pc;
    reply["core_dump_version"] = summary.core_dump_version;
  }

  String out;
  serializeJson(reply, out);
  server.send(200, "application/json", out);
}

void handleCoredumpDownload()
{
  size_t address = 0;
  size_t size = 0;
  const esp_partition_t *partition = coredumpPartition();
  if (!partition || esp_core_dump_image_get(&address, &size) != ESP_OK ||
      esp_core_dump_image_check() != ESP_OK || address < partition->address ||
      address - partition->address > partition->size ||
      size > partition->size - (address - partition->address))
  {
    server.send(404, "text/plain", "No valid core dump");
    return;
  }

  server.sendHeader("Content-Disposition", "attachment; filename=coredump.elf");
  server.setContentLength(size);
  server.send(200, "application/octet-stream", "");

  uint8_t buffer[1024];
  size_t offset = address - partition->address;
  size_t remaining = size;
  while (remaining)
  {
    size_t chunk = remaining > sizeof(buffer) ? sizeof(buffer) : remaining;
    if (esp_partition_read(partition, offset, buffer, chunk) != ESP_OK)
      return;
    server.sendContent((const char *)buffer, chunk);
    offset += chunk;
    remaining -= chunk;
    supervisorFeedTask();
  }
}
#endif

#ifdef SYSTEM_STATUS
static uint32_t httpLastUs, httpPeakUs, httpRequests;
struct HttpRouteTimer {
  uint32_t started = micros();
  ~HttpRouteTimer() {
    httpLastUs = micros() - started;
    if (httpLastUs > httpPeakUs) httpPeakUs = httpLastUs;
    ++httpRequests;
  }
};
#endif

void HTTP_route()
{
#ifdef SYSTEM_STATUS
  HttpRouteTimer timer;
#endif
#ifdef ESP32
  if (httpGuardRequest()) return;
#endif
  String uri = server.uri();
  int method = server.method();

#ifdef ESP_auth_def
  if (!is_authentified())
  {
#endif
    if (uri == "/wifi.json")
      return handle_wifi_scan();
    if (uri == "/config_fl.json")
      return firmware_config();
#ifdef ESP_auth_def
  }
#endif

#ifndef COSTUM_INDEX
  if (uri == "/pages/index.json")
    uri = "/pages/main.json";
#endif

  if (isStatic(uri))
  {
    if (handleFileRead(server.uri()))
      return;
    // Запрос /pages/<x>.json — отдаём шаблон из /pages_base/, если конкретная
    // страница ещё не сгенерирована модулем (например, модуль отключён или
    // FS-образ устарел). Избавляет интерфейс от 404 при переходе по меню.
    if (uri.startsWith("/pages/") && uri.endsWith(".json"))
    {
      String fallback = "/pages_base/" + uri.substring(7);
      if (handleFileRead(fallback))
        return;
    }
    if (uri.endsWith(".json") && jsonModel(_firstModel, uri))
      return;
    handleNotFound();
    return;
  }

#ifdef ESP_auth_def
  if (!is_authentified())
  {
    loginRoute();
    return;
  }
#endif

  if (uri == "/base_types")
    return base_types();
  if (uri == "/i2c")
    return main_i2c();
  if (uri == "/config")
    return main_config();
  if (uri == "/values")
    return main_values();
  if (uri == "/info")
    return main_info();
#ifdef WEB_COREDUMP
  if (uri == "/coredump/info" && method == HTTP_GET)
    return handleCoredumpInfo();
  if (uri == "/coredump" && method == HTTP_GET)
    return handleCoredumpDownload();
#endif
  /// if(uri == "/firmware_config")return firmware_config ();//данные для congih.h
  if (uri == "/networks")
    return listNetworks();

#ifdef wifi_ota
  if (uri == "/wifi_ota")
    return wifi_ota_init();
#endif

#ifdef wifi_update
  if (uri == "/auto_update")
    return auto_update_init();
  if (uri == "/auto_update_spiffs")
    return auto_update_spiffs_init();
#endif

#ifdef WEB_REBOOT
  if (uri == "/restart")
    return softRestart();
#endif

#ifdef FILE_EDIT
  if (uri == "/status" && method == HTTP_GET)
    return handleStatus();
  // list directory
  if (uri == "/list" && method == HTTP_GET)
    return handleFileList();
  // load editor
  if (uri == "/edit" && method == HTTP_GET)
  {
    if (!handleFileRead("/edit.htm"))
      server.send(404, "text/plain", "FileNotFound");
    return;
  };
  // create file
  if (uri == "/edit" && method == HTTP_PUT)
    return handleFileCreate();
  // delete file
  if (uri == "/edit" && method == HTTP_DELETE)
    return handleFileDelete();

  // Upload file
  // - first callback is called after the request has ended with all parsed arguments
  // - second callback handles file upload at that location
  if (uri == "/edit" && method == HTTP_POST, replyOK, handleFileUpload)
    ;
    // first callback is called after the request has ended with all parsed arguments
    // second callback handles file uploads at that location
    // if(uri == "/edit" && method==HTTP_POST){
    //   handleFileUpload();
    //   server.send(200, "text/plain", "");
    //   return;
    // }
#endif

  // Serial.print("httpModel  ");
  // Serial.println(uri);
  if (httpModel(_firstModel, uri))
    return;
  if (handleFileRead(server.uri()))
    return;
  handleNotFound();
}

void indexPage()
{
#ifdef ESP32
  if (httpGuardRequest()) return;
#endif
  to_debug(2, "HTTP", "index");
  handleFileRead("/index.html");
}

void nav_menu_config()
{
  DynamicJsonDocument root(1024);
  {
    DynamicJsonDocument data(128);
    data["title"] = "Base";
    data["url"] = "/#config";
    root.add(data);
  }
  {
    DynamicJsonDocument data(128);
    data["title"] = "WI-FI";
    data["url"] = "/#config-wifi";
    root.add(data);
  }
#ifdef ESP32
#ifdef ETH_PHY_TYPE
  {
    DynamicJsonDocument data(128);
    data["title"] = "Ethernet";
    data["url"] = "/#config-ethernet";
    root.add(data);
  }
#endif
#endif
#ifdef MQTT_CLIENT
  {
    DynamicJsonDocument data(128);
    data["title"] = "Mqtt";
    data["url"] = "/#config-mqtt";
    root.add(data);
  }
#endif

#ifdef ESP_auth_def
  {
    DynamicJsonDocument data(128);
    data["title"] = "User";
    data["url"] = "/#config-user";
    root.add(data);
  }
#endif

  File configFile = FileFS.open("/nav_config.json", "w");
  if (!configFile)
  {
    to_debug(3, "Failed to open config file for writing");
    return;
  }

  serializeJson(root, configFile);
  to_debug(3, "Create new menu (nav_config.json)");
}

void nav_menu()
{
  DynamicJsonDocument root(2048);
#ifndef COSTUM_INDEX
  {
    DynamicJsonDocument data(128);
    data["title"] = "Home";
    data["url"] = "/";
    root.add(data);
  }
#else
  {
    DynamicJsonDocument data(128);
    data["title"] = "Status";
    data["url"] = "/#main";
    root.add(data);
  }
#endif
  {
    DynamicJsonDocument data(128);
    data["title"] = "Configuration";
    data["url"] = "/#config";
    root.add(data);
  }

  navModel(_firstModel, root);

#ifdef FILE_EDIT
  {
    DynamicJsonDocument data(128);
    data["title"] = "File manager";
    data["url"] = "/edit";
    root.add(data);
  }
#endif

#ifdef wifi_ota
  {
    DynamicJsonDocument data(128);
    data["title"] = "ON OTA";
    data["url"] = "/wifi_ota";
    root.add(data);
  }
#endif

#ifdef wifi_update
  {
    DynamicJsonDocument data(128);
    data["title"] = "UPDATE FROM NET";
    data["url"] = "/auto_update";
    root.add(data);
  }
  {
    DynamicJsonDocument data(128);
    data["title"] = "UPDATE spiffs";
    data["url"] = "/auto_update_spiffs";
    root.add(data);
  }
#endif

#ifdef WEB_REBOOT
  {
    DynamicJsonDocument data(128);
    data["title"] = "restart";
    data["url"] = "/restart";
    root.add(data);
  }
#endif

  File configFile = FileFS.open("/nav.json", "w");
  if (!configFile)
  {
    to_debug(3, "Failed to open config file for writing");
    return;
  }

  int bytesWritten = serializeJson(root, configFile);

  if (bytesWritten > 0)
  {
    to_debug(3, "File was written", bytesWritten);
  }
  else
  {
    to_debug(3, "File write failed");
  }

  to_debug(3, "Create new menu (nav.json)");
}

void server_init()
{
  nav_menu();
  nav_menu_config();

  to_debug(3, "WEB SERVER on port 80");
  server.on("/", indexPage);

#ifdef FILE_EDIT
  // first callback is called after the request has ended with all parsed arguments
  // second callback handles file uploads at that location
  server.on(
      "/edit", HTTP_POST, []()
      {
#ifdef ESP32
        if (http_upload_rejected) {
          http_upload_rejected = false;
          httpLowMemoryReply("HTTP/1.1 503 Service Unavailable\r\nRetry-After: 15\r\n"
                             "Connection: close\r\n\r\n", "low_memory");
          return;
        }
        if (httpLowMemory()) {
          httpLowMemoryReply("HTTP/1.1 200 OK\r\nContent-Length: 0\r\n"
                             "Connection: close\r\n\r\n", "");
          return;
        }
#endif
        server.send(200, "text/plain", "");
      },
      handleFileUpload);
#endif

#ifdef ESP32
  server.addHandler(new RequestMidleware(HTTP_route));
#else
  server.onNotFound(HTTP_route);
#endif
  server.begin();

  to_debug(3);
  to_debug(3, "webSocket init");
  webSocket.begin();
  webSocket.onEvent(webSocketEvent);
}
#endif
