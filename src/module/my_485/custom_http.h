#ifndef MY_485_CUSTOM_HTTP_H
#define MY_485_CUSTOM_HTTP_H
#if MY_485_CUSTOM_MODBUS_ENABLED

namespace CustomModbusHttp {
using Runtime = CustomModbusRuntime;
using namespace ModbusMap;
static const size_t mapCapacity = MY_485_CUSTOM_MAX_MAP_BYTES +
  JSON_ARRAY_SIZE(MY_485_CUSTOM_MAX_PARAMS) + MY_485_CUSTOM_MAX_PARAMS * JSON_OBJECT_SIZE(19) + JSON_OBJECT_SIZE(7);
static const size_t deviceCapacity = 1024 + JSON_ARRAY_SIZE(MY_485_CUSTOM_MAX_PARAMS) + JSON_ARRAY_SIZE(63);
static const char* const valueTypes[] = {"BOOL","BIT","U16","S16","U32","S32","FLOAT32"};
static const char* const orders[] = {"ABCD","BADC","CDAB","DCBA"};
static const char* const modeNames[] = {"Off","Every cycle","Local only","On command","Every 20 cycles","Every 60 cycles"};

static String path(bool map, unsigned id) {
  return String(map ? "/config/cm_map_" : "/config/cm_dev_") + id + ".json";
}
static bool read(bool map, unsigned id, JsonDocument& doc, JsonDocument* filter = nullptr) {
  const String fileName = path(map,id);
  for (unsigned i = 0; i < 2; ++i) {
    const String candidate = i ? fileName + ".bak" : fileName;
    if (!FileFS.exists(candidate)) continue;
    File file = FileFS.open(candidate, "r");
    if (!file) continue;
    doc.clear();
    const size_t limit = map ? MY_485_CUSTOM_MAX_MAP_BYTES : deviceCapacity;
    if (file.size() > limit) continue;
    DeserializationError error = filter ? deserializeJson(doc,file,DeserializationOption::Filter(*filter)) : deserializeJson(doc,file);
    if (!error && doc.is<JsonObject>()) return true;
  }
  return false;
}
static bool label(JsonVariantConst value, size_t max, bool empty = false) {
  if (!value.is<const char*>()) return false;
  const char* str = value.as<const char*>();
  if ((!empty && !*str) || strlen(str) > max) return false;
  for (; *str; ++str) if ((unsigned char)*str < 32) return false;
  return true;
}
static String escape(const char* str) {
  String out;
  if (!str) return out;
  for (; *str; ++str) {
    switch (*str) {
      case '<': out += "&lt;"; break;
      case '>': out += "&gt;"; break;
      case '&': out += "&amp;"; break;
      case '"': out += "&quot;"; break;
      case '\'': out += "&#39;"; break;
      default: out += *str;
    }
  }
  return out;
}
static bool uintText(const String& text, unsigned low, unsigned high, unsigned& value, bool hex = false) {
  unsigned base = 10, start = 0, current = 0;
  if (hex && text.length() > 2 && text[0] == '0' && (text[1] == 'x' || text[1] == 'X')) {
    base = 16; start = 2;
  }
  if (start == text.length()) return false;
  for (unsigned i = start; i < text.length(); ++i) {
    char c = text[i];
    unsigned digit = c >= '0' && c <= '9' ? c - '0' :
      c >= 'a' && c <= 'f' ? c - 'a' + 10 : c >= 'A' && c <= 'F' ? c - 'A' + 10 : 16;
    if (digit >= base || digit > high || current > (high - digit) / base) return false;
    current = current * base + digit;
  }
  if (current < low) return false;
  value = current;
  return true;
}
// Keep only record IDs, not directory entries or JSON payloads.
struct RecordIds {
  uint8_t bits[32] = {};
  bool any = false;
  void add(unsigned id) { bits[id >> 3] |= uint8_t(1U << (id & 7)); any = true; }
  bool has(unsigned id) const { return bits[id >> 3] & uint8_t(1U << (id & 7)); }
};
static void addRecordName(String name, RecordIds& maps, RecordIds& devices) {
  int slash = name.lastIndexOf('/');
  if (slash >= 0) name = name.substring(slash + 1);
  bool map = name.startsWith("cm_map_");
  if (!map && !name.startsWith("cm_dev_")) return;
  unsigned end;
  if (name.endsWith(".json.bak")) end = name.length() - 9;
  else if (name.endsWith(".json")) end = name.length() - 5;
  else return; // Ignore temporary files.
  unsigned id;
  if (end <= 7 || !uintText(name.substring(7,end),1,map ? 255 : 247,id)) return;
  if (name.substring(7,end) != String(id)) return;
  (map ? maps : devices).add(id);
}
static void recordIds(RecordIds& maps, RecordIds& devices) {
#ifdef ESP32
  File dir = FileFS.open("/config","r");
  if (!dir || !dir.isDirectory()) return;
  for (File file = dir.openNextFile(); file; file = dir.openNextFile()) {
    if (!file.isDirectory()) addRecordName(String(file.name()),maps,devices);
    file.close();
  }
#else
  Dir dir = FileFS.openDir("/config");
  while (dir.next()) {
    if (!dir.isDirectory()) addRecordName(String(dir.fileName()),maps,devices);
    wdtFeed();
  }
#endif
}

static bool arg(const char* key, unsigned low, unsigned high, unsigned& value, bool hex = false) {
  return uintText(server.arg(key),low,high,value,hex);
}
static bool realArg(const char* key, double& value) {
  String text = server.arg(key);
  char* end;
  value = strtod(text.c_str(), &end);
  return end != text.c_str() && !*end && std::isfinite(value);
}
static bool jsonUInt(JsonVariantConst v, unsigned low, unsigned high) {
  return v.is<unsigned>() && v.as<unsigned>() >= low && v.as<unsigned>() <= high;
}
static uint8_t scanTemplateId = 0;
static bool scanAddressMode = true, scanAllAddresses = false;
static uint8_t scanRangeFirst = 1, scanRangeLast = 16, scanRegisterAddress = 1;
static bool readControl(unsigned id, unsigned& fc, unsigned& reg) {
  DynamicJsonDocument doc(256), filter(256);
  filter["id"] = true; filter["version"] = true; filter["controlFc"] = true; filter["controlReg"] = true;
  if (!read(true,id,doc,&filter) || !jsonUInt(doc["id"],id,id) || !jsonUInt(doc["version"],1,1) ||
      !jsonUInt(doc["controlFc"],1,4) || !jsonUInt(doc["controlReg"],0,65535)) return false;
  fc = doc["controlFc"].as<unsigned>(); reg = doc["controlReg"].as<unsigned>();
  return true;
}
static int option(JsonVariantConst v, const char* const* options, size_t count) {
  if (!v.is<const char*>()) return -1;
  for (size_t i = 0; i < count; ++i)
    if (!strcmp(options[i],v.as<const char*>())) return i;
  return -1;
}
static Runtime::Map* parseMap(Runtime& runtime, JsonDocument& doc, unsigned id) {
  JsonVariantConst v = doc.as<JsonVariantConst>();
  JsonArrayConst rows = v["parameters"].as<JsonArrayConst>();
  if (!jsonUInt(v["id"],id,id) || !jsonUInt(v["version"],1,1) || !label(v["name"],64) ||
      !jsonUInt(v["controlFc"],1,4) || !jsonUInt(v["controlReg"],0,65535) ||
      rows.isNull() || rows.size() > MY_485_CUSTOM_MAX_PARAMS || doc.overflowed()) return nullptr;
  size_t count = rows.size(), wc = 0;
  std::unique_ptr<ParameterDescriptor[]> params(count ? new (std::nothrow) ParameterDescriptor[count] : nullptr);
  std::unique_ptr<WriteDescriptor[]> writes(count ? new (std::nothrow) WriteDescriptor[count] : nullptr);
  if (count && (!params || !writes)) return nullptr;
  size_t i = 0;
  for (JsonVariantConst row : rows) {
    if (!jsonUInt(row["channel"],1,63) || !label(row["name"],64) || !label(row["unit"],16,true)) return nullptr;
    int type = option(row["type"],valueTypes,7), order = option(row["order"],orders,4);
    String access = row["access"] | "";
    Access a = access == "R" ? Access::R : access == "RW" ? Access::RW : Access::W;
    if (type < 0 || order < 0 || (access != "R" && access != "RW" && access != "W") ||
        !row["scale"].is<double>() || !row["offset"].is<double>() || !jsonUInt(row["bit"],0,15)) return nullptr;
    if (canRead(a) && (!jsonUInt(row["readFc"],1,4) || !jsonUInt(row["readReg"],0,65535))) return nullptr;
    ParameterDescriptor& p = params[i++];
    p = {row["scale"].as<double>(),row["offset"].as<double>(),
         uint16_t(canRead(a) ? row["readReg"].as<unsigned>() : 0),row["channel"].as<uint8_t>(),a,
         ModbusRtu::ValueType(type),ModbusRtu::ByteOrder(order),row["bit"].as<uint8_t>(),
         uint8_t(canRead(a) ? row["readFc"].as<unsigned>() : 0)};
    if (canWrite(a)) {
      String confirm = row["confirmation"] | "";
      if (!jsonUInt(row["writeFc"],5,16) || !jsonUInt(row["writeReg"],0,65535) ||
          !row["minimum"].is<double>() || !row["maximum"].is<double>() || !row["step"].is<double>() ||
          (confirm != "Protocol" && confirm != "Readback")) return nullptr;
      writes[wc++] = {row["minimum"].as<double>(),row["maximum"].as<double>(),row["step"].as<double>(),
        row["writeReg"].as<uint16_t>(),p.channel,row["writeFc"].as<uint8_t>(),
        confirm == "Protocol" ? Confirmation::Protocol : Confirmation::Readback};
    }
  }
  return runtime.createMap(id,params.get(),count,writes.get(),wc,measureJson(doc),MAP_VERSION);
}

static Runtime::Device* parseDevice(Runtime& runtime, JsonDocument& doc, unsigned id, bool boot) {
  JsonVariantConst v = doc.as<JsonVariantConst>();
  if (!jsonUInt(v["address"],id,id) || !jsonUInt(v["slot"],0,15) || !jsonUInt(v["mapId"],1,255) ||
      !label(v["name"],64) || !jsonUInt(v["periodMs"],100,3600000) || !jsonUInt(v["timeoutMs"],50,1000) ||
      !v["modes"].is<JsonArrayConst>() || !v["writeEnabled"].is<bool>() ||
      (v.containsKey("offlineThreshold") && !jsonUInt(v["offlineThreshold"],1,255)) ||
      (v.containsKey("retryMs") && !jsonUInt(v["retryMs"],100,3600000))) return nullptr;
  auto* map = runtime.findMap(v["mapId"].as<uint8_t>());
  JsonArrayConst modes = v["modes"];
  if (!map || modes.size() != map->count) return nullptr;
  uint8_t mode[MY_485_CUSTOM_MAX_PARAMS] = {};
  unsigned i = 0;
  for (JsonVariantConst m : modes) {
    if (!jsonUInt(m,0,5)) return nullptr;
    mode[i++] = m.as<uint8_t>();
  }
  auto* dev = runtime.createDevice(id,v["slot"],map->id,mode,v["periodMs"],v["timeoutMs"],!boot && v["writeEnabled"].as<bool>());
  if (dev) {
    dev->offlineThreshold = v["offlineThreshold"] | 3;
    dev->retryMs = v["retryMs"] | 5000;
  }
  return dev;
}
static unsigned dependentCount(Runtime& runtime, unsigned id) {
  unsigned count = 0;
  for (unsigned a = 1; a <= 247; ++a) {
    auto* dev = runtime.findDevice(a);
    if (dev && dev->map->id == id) ++count;
  }
  return count;
}
static uint64_t mqttReadMask(const Runtime::Device* dev) {
  uint64_t mask = 0;
  if (dev) for (unsigned i = 0; i < dev->map->count; ++i) {
    const auto& param = dev->map->params[i];
    unsigned mode = dev->modes[i];
    if ((mode == 1 || mode == 4 || mode == 5) && canRead(param.access))
      mask |= uint64_t(1) << param.channel;
  }
  return mask;
}
static bool readRetired(JsonDocument& doc, uint64_t& mask) {
  mask = 0;
  if (!doc.containsKey("retired")) return true;
  JsonArrayConst rows = doc["retired"].as<JsonArrayConst>();
  if (rows.isNull() || rows.size() > 63) return false;
  for (JsonVariantConst row : rows) {
    if (!jsonUInt(row,1,63)) return false;
    mask |= uint64_t(1) << row.as<unsigned>();
  }
  return true;
}
static void writeRetired(JsonDocument& doc, uint64_t mask) {
  JsonArray rows = doc["retired"].to<JsonArray>();
  for (unsigned channel = 1; channel <= 63; ++channel)
    if (mask & (uint64_t(1) << channel)) rows.add(channel);
}
static unsigned stableNumber(unsigned slot, unsigned address) {
#ifdef LOCAL_ADDRESS_ID
  return LocalAddress::busSlots.names[slot];
#else
  (void)slot;
  return address;
#endif
}
static const char* const operatingPath = "/config/cm_bus.json";
static bool loadOperatingBaud(unsigned& baud) {
  baud = 0;
  if (!FileFS.exists(operatingPath) && !FileFS.exists(String(operatingPath) + ".bak")) return true;
  DynamicJsonDocument doc(256);
  if (!loadJsonFile(operatingPath,doc) || !jsonUInt(doc["baud"],0,115200)) return false;
  baud = doc["baud"].as<unsigned>();
  return !baud || Runtime::validBaud(baud);
}
static bool deleted(JsonDocument& doc) { return doc["deleted"] == true; }
static bool store(bool isMap, unsigned id, JsonDocument& doc) {
  return !doc.overflowed() && measureJson(doc) <= (isMap ? MY_485_CUSTOM_MAX_MAP_BYTES : deviceCapacity) &&
    saveJsonFileAtomic(path(isMap,id),doc);
}
static const char* resultName(CustomModbusRead::Result result) {
  using R = CustomModbusRead::Result;
  switch(result) {
    case R::Pending: return "Pending";
    case R::Normal: return "OK";
    case R::Exception: return "Exception";
    case R::Timeout: return "Timeout / no verified response";
    case R::Invalid: return "Invalid frame / CRC";
    case R::Cancelled: return "Cancelled";
    case R::Noise: return "Noise";
    case R::Unsupported: return "Unsupported";
    case R::Occupied: return "Occupied";
    default: return "Idle";
  }
}
} // namespace CustomModbusHttp

void MY_485_Model::customRuntimeLoad() {
  using namespace CustomModbusHttp;
  unsigned configuredBaud;
  if (!loadOperatingBaud(configuredBaud) || (configuredBaud && !customSetOperatingBaud(configuredBaud,true)))
    to_debug(3,"Custom Modbus","Saved operating baud not applied");
  RecordIds maps, devices;
  recordIds(maps,devices);
  if (maps.any) {
    DynamicJsonDocument doc(mapCapacity);
    for (unsigned id = 1; id <= 255 && custom_runtime.mapCount() < MY_485_CUSTOM_MAX_TEMPLATES; ++id) {
      if (!maps.has(id) || !read(true,id,doc) || deleted(doc)) continue;
      auto* map = parseMap(custom_runtime,doc,id);
      if (map && !custom_runtime.installMap(map)) delete map;
    }
  }
  if (!devices.any) return;
  DynamicJsonDocument doc(deviceCapacity);
#ifdef LOCAL_ADDRESS_ID
  if (!slotsValid) {
    to_debug(3,"Custom Modbus","Shared slot registry invalid; devices not loaded");
    return;
  }
  // Recover missing reservations in stable slot order, including tombstones.
  // A gap cannot be saved because the shared slot list stores consecutive IDs.
  LocalAddress::BusSlots before = LocalAddress::busSlots;
  uint8_t missing[16] = {};
  uint16_t conflicts = 0;
  for (unsigned id = 1; id <= 247; ++id) {
    if (!devices.has(id) || !read(false,id,doc) || !jsonUInt(doc["address"],id,id) || !jsonUInt(doc["slot"],0,15)) continue;
    unsigned slot = doc["slot"];
    if (!customDeviceAvailable(id,slot)) {
      to_debug(3,"Custom Modbus slot conflict",String(id));
      continue;
    }
    if (before.names[slot] == id) continue;
    if (missing[slot] && missing[slot] != id) conflicts |= uint16_t(1U << slot);
    else missing[slot] = id;
  }
  bool recovered = false;
  for (unsigned slot = 0; slot < 16; ++slot) {
    if (!missing[slot] || (conflicts & (1U << slot))) continue;
    int assigned = LocalAddress::busSlots.add(missing[slot]);
    if (assigned != int(slot)) {
      if (assigned >= 0) LocalAddress::busSlots.names[assigned] = 0;
      to_debug(3,"Custom Modbus slot gap",String(missing[slot]));
      continue;
    }
    recovered = true;
  }
  if (recovered && !save()) {
    LocalAddress::busSlots = before;
    to_debug(3,"Custom Modbus","Shared slot recovery not saved; new devices not loaded");
  }
#endif
  for (unsigned id = 1; id <= 247; ++id) {
    if (!devices.has(id) || !read(false,id,doc) ||
        !jsonUInt(doc["address"],id,id) || !jsonUInt(doc["slot"],0,15)) continue;
    unsigned slot = doc["slot"];
    if (!customDeviceAvailable(id,slot)) continue;
#ifdef LOCAL_ADDRESS_ID
    if (LocalAddress::busSlots.find(id) != int(slot)) {
      to_debug(3,"Custom Modbus slot not reserved",String(id));
      continue;
    }
#endif
    uint64_t retired;
    if (!readRetired(doc,retired)) {
      to_debug(3,"Custom Modbus invalid retired channels",String(id));
      continue;
    }
    if (deleted(doc)) {
      customRuntimeRetire(slot,stableNumber(slot,id),retired);
      continue;
    }
    if (custom_runtime.deviceCount() >= MY_485_CUSTOM_MAX_DEVICES) continue;
    std::unique_ptr<Runtime::Device> dev(parseDevice(custom_runtime,doc,id,true));
    if (!dev || !custom_runtime.installDevice(dev.get())) {
      to_debug(3,"Custom Modbus device not loaded",String(id));
      continue;
    }
    customRuntimeRetire(slot,stableNumber(slot,id),retired & ~mqttReadMask(dev.get()));
    dev.release();
  }
}

bool MY_485_Model::config_http_custom(const String& requestPath) {
  using namespace CustomModbusHttp;
  const String base = "/" + url + "_custom";
  if (requestPath != base && requestPath != base + "_scan" && requestPath != base + "_templates" &&
      requestPath != base + "_template" && requestPath != base + "_device") return false;
  const bool library = requestPath.endsWith("_templates"), templatePage = requestPath.endsWith("_template");
  const bool devicePage = requestPath.endsWith("_device"), scanner = requestPath.endsWith("_scan");
  DynamicJsonDocument root(1536);
  const String command = server.arg("command");
  const bool post = server.method() == HTTP_POST;
  if (command.length() && !post) return my485SendErr(root,"Use POST for commands");
  if (post && !command.length()) return my485SendErr(root,"Missing command");
  if (post && command != "refresh" && server.arg("bus_revision") != String(bus_revision)) return my485RevisionConflict();
  unsigned id = 0;
  if ((templatePage || devicePage) && server.hasArg("id") &&
      !arg("id",1,templatePage ? 255 : 247,id)) return my485SendErr(root,"Invalid ID");
  if (post && command == "refresh") {
    root["refresh"] = true;
    return my485SendJson(root);
  }

  if (post && requestPath == base && command == "save_operating_baud") {
    unsigned baud, confirmed;
    if (!arg("operatingBaud",0,115200,baud) || !arg("operatingConfirmed",0,1,confirmed) ||
        (baud && !Runtime::validBaud(baud))) return my485SendErr(root,"Unsupported operating baud");
    if (baud == MY_485_BAUDRATE) baud = 0;
    const uint32_t previous = customOperatingTarget();
    if (!customSetOperatingBaud(baud,confirmed)) return my485SendErr(root,"Bus busy or alternate speed unavailable");
    DynamicJsonDocument doc(256);
    doc["baud"] = baud;
    if (!saveJsonFileAtomic(operatingPath,doc)) {
      if (!customSetOperatingBaud(previous,true))
        to_debug(3,"Custom Modbus","Failed to restore pending operating baud");
      return my485SendErr(root,"Operating baud save failed");
    }
    ++bus_revision; root["bus_revision"] = bus_revision; root["refresh"] = true;
    root["msg"] = "Operating baud saved; verify actual speed after refresh";
    return my485SendJson(root);
  }
  if (post && scanner) {
    if (command == "scan_cancel") customScanCancel();
    else if (command == "scan_devices" || command == "scan_registers" ||
             command == "next_devices" || command == "next_registers") {
      unsigned firstAddress,lastAddress,fc,firstReg,lastReg,timeout,baud,page,confirmed,templateId;
      unsigned format = 0, addressMode = 0;
      uint32_t offset = 0;
      const bool byAddress = command == "scan_devices" || command == "next_devices";
      const bool next = command == "next_devices" || command == "next_registers";
      const auto& scan = custom_runtime.scan;
      if (!arg("serviceConfirmed",0,1,confirmed)) return my485SendErr(root,"Check service confirmation");
      if (next) {
        if (scan.active || !scan.total || scan.done >= scan.total || byAddress != scanAddressMode)
          return my485SendErr(root,"No remaining probes in this scan");
        firstAddress = scan.firstAddress; lastAddress = scan.lastAddress;
        firstReg = scan.firstReg; lastReg = scan.lastReg; fc = scan.fc;
        timeout = scan.timeoutMs; baud = scan.allBauds ? 1 : scan.baud;
        format = scan.formatMode; page = scan.page; templateId = scanTemplateId;
        offset = scan.done;
      } else {
        if ((server.hasArg("addressMode") && !arg("addressMode",0,1,addressMode)) ||
            (server.hasArg("scanFormat") && !arg("scanFormat",0,Runtime::allFormats,format)) ||
            !arg("timeoutMs",50,1000,timeout) || !arg("scanBaud",0,115200,baud) ||
            !arg("scanPage",0,1,page) || !arg("scanTemplateId",0,255,templateId))
          return my485SendErr(root,"Check scan range, UART settings and timeout");
        if (byAddress && addressMode) { firstAddress = 1; lastAddress = 247; }
        else if (!arg(!byAddress && server.hasArg("registerAddress") ? "registerAddress" : "firstAddress",1,247,firstAddress) ||
                 (byAddress && !arg("lastAddress",firstAddress,247,lastAddress)))
          return my485SendErr(root,"Check address range");
        if (templateId && !custom_runtime.findMap(templateId)) return my485SendErr(root,"Template not found");
        if (byAddress && templateId) {
          if (!readControl(templateId,fc,firstReg))
            return my485SendErr(root,"Template control register unavailable");
        } else if (!arg("fc",1,4,fc) || !arg("firstReg",0,65535,firstReg,true) ||
                   (!byAddress && !arg("lastReg",firstReg,65535,lastReg,true)))
          return my485SendErr(root,"Check read function and offsets");
        if (byAddress) lastReg = firstReg;
        else lastAddress = firstAddress;
      }
      if (baud != 0 && baud != 1 && !Runtime::validBaud(baud))
        return my485SendErr(root,"Unsupported UART speed");
      const bool allBauds = baud == 1;
      if ((format || allBauds || (baud && baud != customOperatingBaud())) && (!confirmed || !customServiceAvailable()))
        return my485SendErr(root,"Different UART settings require an exclusive service window and confirmation");
      if (!customScanStart(firstAddress,lastAddress,fc,firstReg,lastReg,timeout,allBauds ? 0 : baud,
                           allBauds,confirmed,format,page,offset))
        return my485SendErr(root,"Scanner or bus is busy or unsupported");
      if (!next) {
        if (byAddress) {
          scanAllAddresses = addressMode;
          if (!addressMode) {
            scanRangeFirst = firstAddress; scanRangeLast = lastAddress;
          } else {
            unsigned low, high;
            if (arg("firstAddress",1,247,low) && arg("lastAddress",low,247,high)) {
              scanRangeFirst = low; scanRangeLast = high;
            }
          }
        } else scanRegisterAddress = firstAddress;
      }
      scanTemplateId = templateId;
      scanAddressMode = byAddress;
    } else return my485SendErr(root,"Unknown scanner command");
    root["refresh"] = true;
    return my485SendJson(root);
  }
  if (post && devicePage && (command == "read_parameter" || command == "write_parameter")) {
    unsigned channel;
    if (command == "read_parameter") {
      if (!arg("readChannel",1,63,channel) || !custom_runtime.requestRead(id,channel))
        return my485SendErr(root,"Read not queued; check channel, mode and access");
      root["msg"] = "Read queued";
    } else {
      double value;
      if (server.arg("confirmWrite") != "1" || !arg("writeChannel",1,63,channel) ||
          !realArg("writeValue",value) || !customWrite(id,channel,value))
        return my485SendErr(root,"Write not queued; check authorization, channel, value and queue");
      root["msg"] = "Write queued; wait for result";
    }
    root["refresh"] = true;
    return my485SendJson(root);
  }
  if (post && devicePage && (command == "authorize_write" || command == "authorize_mqtt_write")) {
    const bool mqtt = command == "authorize_mqtt_write";
    unsigned allow;
    auto* dev = custom_runtime.findDevice(id);
    if (!dev || !arg(mqtt ? "mqttWriteEnabled" : "writeEnabled",0,1,allow))
      return my485SendErr(root,"Invalid device or write authorization");
    if (allow && ((mqtt && !dev->writeEnabled) || !dev->map->writeCount || customRuntimeBusy() || assigningAddress()))
      return my485SendErr(root,"Enable device writes if required and wait for the bus to become idle");
    // Disable immediately, even if a request is pending. The scheduler rechecks permissions.
    if (mqtt) dev->mqttWriteEnabled = bool(allow);
    else {
      dev->writeEnabled = bool(allow);
      dev->mqttWriteEnabled = false;
    }
    ++bus_revision;
    root["bus_revision"] = bus_revision;
    mqttRequestTopics();
    customRuntimeMqttTick();
    root["refresh"] = true;
    root["msg"] = allow ? "Writes authorized for this session" : "Write authorization disabled";
    return my485SendJson(root);
  }
  if (post && (customRuntimeBusy() || assigningAddress()))
    return my485SendErr(root,"RS-485 busy; try again");
  if (post && (library || templatePage)) {
    DynamicJsonDocument doc(mapCapacity);
    if (library) {
      if (command == "import_template") {
        String data = server.arg("templateJson");
        if (!data.length() || data.length() > MY_485_CUSTOM_MAX_MAP_BYTES || deserializeJson(doc,data) ||
            !jsonUInt(doc["id"],1,255)) return my485SendErr(root,"Invalid template JSON");
        id = doc["id"].as<unsigned>();
      } else if (command == "create_template" || command == "copy_template") {
        unsigned source;
        if (!arg("newId",1,255,id)) return my485SendErr(root,"Invalid template ID");
        if (command == "copy_template" &&
            (!arg("sourceId",1,255,source) || !custom_runtime.findMap(source) || !read(true,source,doc)))
          return my485SendErr(root,"Source template not found");
        if (command == "create_template") {
          doc["version"] = 1; doc["controlFc"] = 3; doc["controlReg"] = 0;
          doc.createNestedArray("parameters");
        }
        doc["id"] = id; doc["name"] = server.arg("newName");
      } else return my485SendErr(root,"Unknown template command");
      if (custom_runtime.findMap(id)) return my485SendErr(root,"Template ID already in use");
    } else {
      if (!custom_runtime.findMap(id) || !read(true,id,doc)) return my485SendErr(root,"Template not found");
      if (custom_runtime.mapInUse(id)) return my485SendErr(root,"Template is used by devices; copy it to edit");
      if (command == "delete_template") {
        doc.clear(); doc["deleted"] = true;
        if (!store(true,id,doc) || !custom_runtime.removeMap(id)) return my485SendErr(root,"Template delete failed");
        ++bus_revision; root["bus_revision"] = bus_revision;
        root["msg"] = "Template deleted; return to Templates";
        return my485SendJson(root);
      } else if (command == "save_definition") {
        unsigned fc, reg;
        if (!arg("controlFc",1,4,fc) || !arg("controlReg",0,65535,reg,true))
          return my485SendErr(root,"Invalid control register");
        doc["name"] = server.arg("name"); doc["controlFc"] = fc; doc["controlReg"] = reg;
      } else if (command == "save_parameter" || command == "delete_parameter") {
        unsigned channel;
        if (!arg("paramChannel",1,63,channel)) return my485SendErr(root,"Invalid channel ID");
        JsonArray rows = doc["parameters"].as<JsonArray>();
        unsigned n = 0;
        for (; n < rows.size(); ++n) if (rows[n]["channel"] == channel) break;
        if (command == "delete_parameter") {
          if (n == rows.size()) return my485SendErr(root,"Parameter not found");
          rows.remove(n);
        } else {
          JsonObject row = n == rows.size() ? rows.createNestedObject() : rows[n].as<JsonObject>();
          row["channel"] = channel; row["name"] = server.arg("paramName"); row["unit"] = server.arg("unit");
          row["type"] = server.arg("type"); row["order"] = server.arg("order"); row["access"] = server.arg("access");
          unsigned bit, rf, rr, wf, wr;
          double scale, offset, minimum, maximum, step;
          if (!arg("bit",0,15,bit) || !realArg("scale",scale) || !realArg("offset",offset))
            return my485SendErr(root,"Check scaling and bit number");
          row["bit"] = bit; row["scale"] = scale; row["offset"] = offset;
          if (row["access"] != "W") {
            if (!arg("readFc",1,4,rf) || !arg("readReg",0,65535,rr,true))
              return my485SendErr(root,"Check read function and offset");
            row["readFc"] = rf; row["readReg"] = rr;
          } else { row.remove("readFc"); row.remove("readReg"); }
          if (row["access"] != "R") {
            if (!arg("writeFc",5,16,wf) || !arg("writeReg",0,65535,wr,true) ||
                !realArg("minimum",minimum) || !realArg("maximum",maximum) || !realArg("step",step))
              return my485SendErr(root,"Check write function, offset and limits");
            row["writeFc"] = wf; row["writeReg"] = wr; row["minimum"] = minimum;
            row["maximum"] = maximum; row["step"] = step; row["confirmation"] = server.arg("confirmation");
          } else {
            row.remove("writeFc"); row.remove("writeReg"); row.remove("minimum");
            row.remove("maximum"); row.remove("step"); row.remove("confirmation");
          }
        }
      } else return my485SendErr(root,"Unknown template command");
    }
    std::unique_ptr<Runtime::Map> candidate(parseMap(custom_runtime,doc,id));
    if (!candidate) return my485SendErr(root,"Invalid template, template limit or insufficient memory");
    if (!store(true,id,doc) || !custom_runtime.installMap(candidate.get())) return my485SendErr(root,"Template save failed");
    candidate.release();
    ++bus_revision; root["bus_revision"] = bus_revision; root["refresh"] = true;
    root["msg"] = "Template saved";
    return my485SendJson(root);
  }

  if (post && devicePage) {
    DynamicJsonDocument doc(deviceCapacity);
    auto* previous = custom_runtime.findDevice(id);
    uint64_t retired = 0;
    if (previous && (!read(false,id,doc) || !readRetired(doc,retired)))
      return my485SendErr(root,"Device configuration not found or invalid");
    retired |= mqttReadMask(previous);
    if (command == "delete_device") {
      if (!previous) return my485SendErr(root,"Device not found");
      unsigned slot = previous->slot;
      doc.clear(); doc["deleted"] = true; doc["slot"] = slot; doc["address"] = id;
      writeRetired(doc,retired);
      if (!store(false,id,doc)) return my485SendErr(root,"Device delete failed");
      if (!custom_runtime.removeDevice(id)) return my485SendErr(root,"Device delete failed");
      customRuntimeRetire(slot,stableNumber(slot,id),retired);
      customRuntimeDiscovery(false);
      ++bus_revision; root["bus_revision"] = bus_revision;
      mqttRequestTopics();
      customRuntimeMqttTick();
      root["msg"] = "Device deleted; return to Devices";
      return my485SendJson(root);
    }
    if (command == "save_device") {
      unsigned address,mapId,period,timeout;
      unsigned offline = previous ? previous->offlineThreshold : 3;
      unsigned retry = previous ? previous->retryMs : 5000;
      if (!arg("address",1,247,address) || !arg("mapId",1,255,mapId) ||
          !arg("periodMs",100,3600000,period) || !arg("timeoutMs",50,1000,timeout) ||
          (server.hasArg("offlineThreshold") && !arg("offlineThreshold",1,255,offline)) ||
          (server.hasArg("retryMs") && !arg("retryMs",100,3600000,retry)) ||
          (previous && address != id) || (!previous && custom_runtime.findDevice(address)))
        return my485SendErr(root,"Invalid device settings or address already used");
      id = address;
      int tombstoneSlot = -1;
      if (!previous && read(false,id,doc)) {
        if (!deleted(doc) || !readRetired(doc,retired) ||
            !jsonUInt(doc["address"],id,id) || !jsonUInt(doc["slot"],0,15))
          return my485SendErr(root,"Persisted device unavailable; review the registry");
        tombstoneSlot = doc["slot"].as<int>();
      }
      auto* map = custom_runtime.findMap(mapId);
      if (!map || !map->count) return my485SendErr(root,"Choose a template with parameters");
      int slot = -1;
#ifdef LOCAL_ADDRESS_ID
      slot = LocalAddress::busSlots.find(address);
#endif
      if (previous) slot = previous->slot;
      else if (slot < 0) {
        for (int i = 0; i < 16; ++i)
          if (customDeviceAvailable(address,i)) { slot = i; break; }
      }
      if (slot < 0 || !customDeviceAvailable(address,slot) || (tombstoneSlot >= 0 && tombstoneSlot != slot))
        return my485SendErr(root,"Address or shared slots unavailable");
      if (!previous || previous->map->id != mapId) {
        doc.clear();
        JsonArray modes = doc.createNestedArray("modes");
        for (unsigned i = 0; i < map->count; ++i) modes.add(0);
      }
      doc["address"] = address; doc["slot"] = slot; doc["mapId"] = mapId; doc["name"] = server.arg("name");
      doc["periodMs"] = period; doc["timeoutMs"] = timeout;
      doc["offlineThreshold"] = offline; doc["retryMs"] = retry;
      doc["writeEnabled"] = false;
    } else {
      if (!previous) return my485SendErr(root,"Device not found");
      if (command == "set_poll_mode") {
        unsigned channel,mode;
        if (!arg("channel",1,63,channel) || !arg("pollMode",0,5,mode))
          return my485SendErr(root,"Invalid channel or mode");
        int index = Runtime::paramIndex(previous,channel);
        if (index < 0) return my485SendErr(root,"Unknown channel");
        doc["modes"][index] = mode;
        doc["writeEnabled"] = false;
      } else return my485SendErr(root,"Unknown device command");
    }
    std::unique_ptr<Runtime::Device> candidate(parseDevice(custom_runtime,doc,id,false));
    if (!candidate || !customDeviceAvailable(id,candidate->slot))
      return my485SendErr(root,"Invalid device or slot, limit or insufficient memory");
    candidate->mqttWriteEnabled = false;
    retired &= ~mqttReadMask(candidate.get());
    writeRetired(doc,retired);
#ifdef LOCAL_ADDRESS_ID
    // Persist the shared identity first. A failed device save leaves its address reserved.
    if (LocalAddress::busSlots.find(id) != candidate->slot) {
      int reserved = LocalAddress::busSlots.add(id);
      if (reserved != candidate->slot) {
        if (reserved >= 0) LocalAddress::busSlots.names[reserved] = 0;
        return my485SendErr(root,"Shared slot unavailable");
      }
      if (!save()) {
        LocalAddress::busSlots.names[reserved] = 0;
        return my485SendErr(root,"Shared slot save failed; refresh settings");
      }
    }
#endif
    if (!store(false,id,doc)) return my485SendErr(root,"Device save failed; slot reserved, refresh and retry same address");
    if (!custom_runtime.installDevice(candidate.get())) return my485SendErr(root,"Device install failed");
    customRuntimeRetire(candidate->slot,stableNumber(candidate->slot,id),retired);
    candidate.release();
    customRuntimeDiscovery(false);
    ++bus_revision; root["bus_revision"] = bus_revision;
    mqttRequestTopics();
    customRuntimeMqttTick();
    root["refresh"] = bool(previous);
    root["msg"] = "Device saved; open from Devices";
    return my485SendJson(root);
  }
  if (post) return my485SendErr(root,"Unknown command");

  // Configuration values are separate from the static JSON forms.
  const auto* responseMap = templatePage ? custom_runtime.findMap(id) : nullptr;
  const auto* responseDevice = devicePage ? custom_runtime.findDevice(id) : nullptr;
  const size_t rowsCapacity = responseMap ? responseMap->count * 400UL :
    responseDevice ? responseDevice->map->count * 400UL : 0;
  size_t exportCapacity = 0;
  if (responseMap) {
    File file = FileFS.open(path(true,id),"r");
    exportCapacity = file ? file.size() : MY_485_CUSTOM_MAX_MAP_BYTES;
    if (exportCapacity > MY_485_CUSTOM_MAX_MAP_BYTES) exportCapacity = MY_485_CUSTOM_MAX_MAP_BYTES;
  }
  DynamicJsonDocument response(templatePage || devicePage ? 3072 + rowsCapacity + exportCapacity : 8192);
  response["bus_revision"] = bus_revision;
  response["bus"] = String(custom_service_active ? custom_service_baud : customOperatingBaud()) +
    " baud, " + Runtime::formatName(custom_service_active ? custom_service_format : 0) +
    "; polling: " + customOperatingBaud() + " baud, 8N1";
  if (scanner) {
    const auto& scan = custom_runtime.scan;
    response["firstAddress"] = scanRangeFirst;
    response["lastAddress"] = scanRangeLast;
    response["registerAddress"] = scanRegisterAddress;
    response["addressMode"] = scanAllAddresses ? 1 : 0;
    response["fc"] = scan.fc; response["firstReg"] = scan.firstReg; response["lastReg"] = scan.lastReg;
    response["scanTemplateId"] = scanTemplateId;
    response["scanControl"] = (scanAddressMode && scanTemplateId ? String("Template ") + scanTemplateId : String("Manual")) +
      "; read FC " + scan.fc + ", offset " + scan.firstReg;
    response["timeoutMs"] = scan.timeoutMs;
    response["scanBaud"] = scan.allBauds ? 1 : scan.total ? scan.baud : 0;
    response["scanFormat"] = scan.formatMode;
    response["scanPage"] = !scan.total || scan.page ? 1 : 0;
    response["serviceConfirmed"] = 0; // Never carry confirmation to a new scan.
    response["serviceStatus"] = custom_service_active ? "Exclusive service in progress (180 s maximum)" :
      customServiceAvailable() ? "Exclusive service available (180 s maximum)" : "Unavailable: requires an exclusive supported UART";
    response["scanSpeed"] = scan.total ? String(scan.baud) + " baud, " + Runtime::formatName(scan.format) : "No scan yet";
    response["pageHelp"] = "Page mode pauses at 8 responses without losing results. Next page continues the original search. Range mode retains the last 8 responses; continue after a service timeout.";

    response["progress"] = String(scan.done) + " / " + scan.total;
    response["summary"] = scan.active ? "Scanning" : scan.done == scan.total && scan.total ? "Completed" :
      scan.page && scan.resultCount == Runtime::Scan::capacity ? "Page completed — next page available" : "Idle / stopped";
    response["counts"] = String("OK: ") + scan.normal + ", exceptions: " + scan.exceptions +
      ", timeouts: " + scan.timeout + ", invalid: " + scan.invalid + ", occupied: " + scan.occupied +
      ". Last " + min(uint32_t(Runtime::Scan::capacity),scan.resultCount) + " of " + scan.resultCount +
      " responders; timeout does not prove absence.";
    response["summary"] = String(response["summary"].as<const char*>()) + " · " + resultName(scan.lastResult);
    JsonArray rows = response.createNestedArray("results");
    for (uint32_t offset = 0; offset < scan.resultCount && offset < Runtime::Scan::capacity; ++offset) {
      const auto& item = scan.results[(scan.resultCount - offset - 1) % Runtime::Scan::capacity];
      JsonObject row = rows.createNestedObject();
      row["address"] = item.address; row["baud"] = item.baud; row["format"] = Runtime::formatName(item.format); row["register"] = item.reg; row["raw"] = item.result == CustomModbusRead::Result::Normal ? String(item.value) + " / 0x" + String(item.value,HEX) : "—";
      row["status"] = String(resultName(item.result)) + (item.exception ? String(" ") + item.exception : "");
      if (item.result == CustomModbusRead::Result::Normal || item.result == CustomModbusRead::Result::Exception) {
        row["href"] = "#" + url + "_custom_device:id=" + item.address; row["action"] = "Configure";
      }
      const auto* templateMap = custom_runtime.findMap(scanTemplateId);
      if (!scanAddressMode && templateMap && templateMap->count < MY_485_CUSTOM_MAX_PARAMS &&
          !custom_runtime.mapInUse(scanTemplateId) && item.result == CustomModbusRead::Result::Normal) {
        row["addParameter"] = "#" + url + "_custom_template:id=" + scanTemplateId +
          "&prefillFc=" + scan.fc + "&prefillReg=" + item.reg;
        row["addText"] = "Add parameter";
      }
    }
  } else if (library || requestPath == base) {
    DynamicJsonDocument doc(library ? mapCapacity : deviceCapacity);
    if (library) {
      JsonArray rows = response.createNestedArray("templates");
      for (auto* map = custom_runtime.maps; map; map = map->next) {
        if (!read(true,map->id,doc)) continue;
        JsonObject row = rows.createNestedObject();
        row["id"] = map->id; row["name"] = escape(doc["name"] | "");
        row["parameters"] = map->count; row["devices"] = dependentCount(custom_runtime,map->id);
        row["href"] = "#" + url + "_custom_template:id=" + map->id; row["action"] = "Edit";
      }
      response["newId"] = 1; response["newName"] = "New template"; response["sourceId"] = 1;
    } else {
      JsonArray rows = response.createNestedArray("devices");
      for (auto* dev = custom_runtime.devices; dev; dev = dev->next) {
        if (!read(false,dev->address,doc)) continue;
        JsonObject row = rows.createNestedObject();
        row["address"] = dev->address; row["name"] = escape(doc["name"] | "");
        row["map"] = dev->map->id; row["slot"] = dev->slot; row["periodMs"] = dev->periodMs;
        row["write"] = dev->writeEnabled ? "Enabled" : "Disabled";
        row["href"] = "#" + url + "_custom_device:id=" + dev->address; row["action"] = "Edit";
      }
      unsigned configuredBaud;
      bool validBaudConfig = loadOperatingBaud(configuredBaud);
      response["operatingBaud"] = validBaudConfig ? configuredBaud : 0;
      response["operatingConfirmed"] = 0;
      response["operatingActual"] = customOperatingBaud();
      response["operatingTarget"] = customOperatingTarget();
      response["operatingAvailable"] = customOperatingAvailable() ? "Exclusive UART available" : "Alternate speed unavailable on this shared or occupied bus";
      unsigned wanted = configuredBaud ? configuredBaud : MY_485_BAUDRATE;
      response["operatingStatus"] = !validBaudConfig ? "Saved speed invalid" :
        wanted == customOperatingBaud() ? "Active" :
        wanted == customOperatingTarget() ? "Pending; refresh to verify" :
        "Not applied; select board default or resolve bus conflict";
      response["operatingMessage"] = escape(status_message.c_str());
      response["status"] = customReadSupported() ? "Ready" : "Current bus mode unsupported";
      response["inputDrops"] = customInputDropCount();
      response["limits"] = String(custom_runtime.deviceCount()) + " / " + MY_485_CUSTOM_MAX_DEVICES + " custom devices, shared slots 16";
      response["create_device"] = "#" + url + "_custom_device";
      response["create_device_text"] = "Configure";
    }
  } else if (templatePage) {
    DynamicJsonDocument doc(mapCapacity);
    auto* map = custom_runtime.findMap(id);
    if (!map || !read(true,id,doc)) return my485SendErr(root,"Template not found");
    response["templateId"] = id; response["name"] = doc["name"]; response["controlFc"] = doc["controlFc"];
    response["controlReg"] = doc["controlReg"]; response["dependents"] = dependentCount(custom_runtime,id);
    unsigned selected = 0;
    if (server.hasArg("param") && !arg("param",1,63,selected)) return my485SendErr(root,"Invalid parameter ID");
    unsigned available = 1;
    if (!selected) {
      while (available < 63 && ModbusMap::findParameter(map->params,map->count,available)) ++available;
    }
    response["paramChannel"] = selected ? selected : available;
    response["paramName"] = "New parameter"; response["unit"] = "";
    response["access"] = "R"; response["readFc"] = 3; response["readReg"] = 0;
    response["type"] = "U16"; response["order"] = "ABCD"; response["bit"] = 0;
    response["scale"] = 1; response["offset"] = 0; response["writeFc"] = 6; response["writeReg"] = 0;
    response["minimum"] = 0; response["maximum"] = 65535; response["step"] = 1; response["confirmation"] = "Protocol";
    if (!selected && (server.hasArg("prefillFc") || server.hasArg("prefillReg"))) {
      if (map->count >= MY_485_CUSTOM_MAX_PARAMS || custom_runtime.mapInUse(id))
        return my485SendErr(root,"Template full or in use; copy it before adding parameters");
      unsigned fc, reg;
      if (!arg("prefillFc",1,4,fc) || !arg("prefillReg",0,65535,reg))
        return my485SendErr(root,"Invalid register prefill");
      response["readFc"] = fc; response["readReg"] = reg;
      response["paramName"] = String("Register ") + reg;
      if (fc <= 2) response["type"] = "BOOL";
    }
    JsonArray rows = response.createNestedArray("parameters");
    for (JsonObjectConst p : doc["parameters"].as<JsonArrayConst>()) {
      unsigned channel = p["channel"];
      JsonObject row = rows.createNestedObject();
      row["channel"] = channel; row["name"] = escape(p["name"] | ""); row["type"] = p["type"]; row["access"] = p["access"];
      if (p.containsKey("readFc")) row["read"] = String(p["readFc"].as<unsigned>()) + " / " + p["readReg"].as<unsigned>();
      if (p.containsKey("writeFc")) row["write"] = String(p["writeFc"].as<unsigned>()) + " / " + p["writeReg"].as<unsigned>();
      row["href"] = "#" + url + "_custom_template:id=" + id + "&param=" + channel;
      row["action"] = "Edit";
      if (selected == channel) {
        response["paramName"] = p["name"];
        for (const char* key : {"unit","type","order","access","bit","scale","offset","readFc","readReg","writeFc","writeReg","minimum","maximum","step","confirmation"})
          if (p.containsKey(key)) response[key] = p[key];
      }
    }
    String exported;
    if (serializeJson(doc,exported) != measureJson(doc)) return my485SendErr(root,"Template export failed");
    response["templateJson"] = exported;
  } else if (devicePage) {
    auto* dev = custom_runtime.findDevice(id);
    DynamicJsonDocument doc(deviceCapacity);
    DynamicJsonDocument mapDoc(mapCapacity);
    if (dev && (!read(false,id,doc) || !read(true,dev->map->id,mapDoc))) return my485SendErr(root,"Device configuration unavailable");
    response["address"] = id ? id : 1; response["name"] = dev ? doc["name"] | "" : "New device";
    response["mapId"] = dev ? dev->map->id : custom_runtime.maps ? custom_runtime.maps->id : 1;
    response["mapName"] = dev ? escape(mapDoc["name"] | "") : "Select template ID from Templates";
    response["slot"] = dev ? String(dev->slot) : "Automatic";
    response["periodMs"] = dev ? dev->periodMs : 1000; response["timeoutMs"] = dev ? dev->timeoutMs : 250;
    response["offlineThreshold"] = dev ? dev->offlineThreshold : 3;
    response["retryMs"] = dev ? dev->retryMs : 5000;
    response["writeEnabled"] = dev && dev->writeEnabled ? 1 : 0;
    response["mqttWriteEnabled"] = dev && dev->mqttWriteEnabled ? 1 : 0;
    response["mqttToken"] = dev && dev->mqttWriteEnabled ? customMqttWriteToken() : "Disabled";
    response["mqttWriteTopic"] = "my_home/" + getChipId() + "/rs485/write";
    response["mqttTokenTopic"] = "my_home/" + getChipId() + "/rs485/write_token";
    unsigned deviceNumber = dev ? dev->address : 0;
#ifdef LOCAL_ADDRESS_ID
    if (dev) deviceNumber = LocalAddress::busSlots.names[dev->slot];
#endif
    response["mqttCommandFormat"] = dev ? String("token:") + deviceNumber + ":channel:value" : "token:devNumber:channel:value";

    response["confirmWrite"] = 0;
    unsigned selected = 1;
    if (server.hasArg("param") && !arg("param",1,63,selected)) return my485SendErr(root,"Invalid channel ID");
    response["channel"] = selected; response["readChannel"] = selected; response["writeChannel"] = selected;
    response["writeValue"] = 0; response["pollMode"] = 0;
    response["operation"] = dev && dev->online ? "Online" : "Offline / no confirmed reading";
    auto result = custom_runtime.writeResult;
    const char* resultNames[] = {"Idle","Pending","Confirmed","Exception","Uncertain: do not repeat blindly","Readback mismatch","Cancelled"};
    response["writeResult"] = custom_runtime.writeAddress == id ? resultNames[uint8_t(result)] : "No write for this device";
    JsonArray rows = response.createNestedArray("parameters");
    if (dev) {
      JsonArrayConst metadata = mapDoc["parameters"].as<JsonArrayConst>();
      if (metadata.size() != dev->map->count) return my485SendErr(root,"Template metadata differs from active map");
      for (unsigned i = 0; i < dev->map->count; ++i) {
        const auto& param = dev->map->params[i];
        unsigned channel = param.channel, matches = 0;
        JsonObjectConst p;
        for (JsonObjectConst item : metadata)
          if (jsonUInt(item["channel"],channel,channel)) { p = item; ++matches; }
        if (matches != 1) return my485SendErr(root,"Template metadata differs from active map");
        JsonObject row = rows.createNestedObject();
        row["channel"] = channel; row["name"] = escape(p["name"] | ""); row["unit"] = escape(p["unit"] | "");
        row["access"] = param.access == Access::R ? "R" : param.access == Access::RW ? "RW" : "W";
        row["mode"] = modeNames[dev->modes[i]];
        if (dev->values[i].valid) row["value"] = String(dev->values[i].value,6);
        row["status"] = dev->values[i].valid ? "Valid" : "No confirmed value";
        row["href"] = "#" + url + "_custom_device:id=" + id + "&param=" + channel; row["action"] = "Select";
        if (selected == channel) response["pollMode"] = dev->modes[i];
      }
    }
  }
  return my485SendJson(response);
}
#endif
#endif
