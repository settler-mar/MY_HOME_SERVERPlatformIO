#ifndef MY_485_CUSTOM_RUNTIME_H
#define MY_485_CUSTOM_RUNTIME_H
#include "custom_map.h"
#if MY_485_CUSTOM_MODBUS_ENABLED
#include "custom_transport.h"
#include <new>

class CustomModbusRuntime {
public:
  struct Map {
    uint8_t id = 0, count = 0, writeCount = 0;
    ModbusMap::ParameterDescriptor* params = nullptr;
    ModbusMap::WriteDescriptor* writes = nullptr;
    Map* next = nullptr;
    ~Map() { delete[] params; delete[] writes; }
  };
  struct Value {
    double value = 0;
    bool valid = false, changed = false;
  };
  struct Device {
    uint8_t address = 0, slot = 0;
    Map* map = nullptr;
    uint32_t periodMs = 1000;
    uint16_t timeoutMs = 250;
    bool writeEnabled = false, mqttWriteEnabled = false;
    uint8_t* modes = nullptr;
    Value* values = nullptr;
    uint8_t offlineThreshold = 3;
    uint32_t retryMs = 5000, lastSeen = 0, nextCycle = 0;
    uint8_t cycle = 0, cursor = 0, misses = 0, fallbackEnd = 0;
    bool online = false, cycleActive = false;
    Device* next = nullptr;
    ~Device() { delete[] modes; delete[] values; }
  };
  enum class Task : uint8_t { None, Read, Write, Readback, Scan };
  enum class WriteResult : uint8_t { Idle, Pending, Confirmed, Exception, Uncertain, Mismatch, Cancelled };
  struct ScanResult {
    uint16_t reg = 0, value = 0;
    uint8_t address = 0, exception = 0, format = 0;
    CustomModbusRead::Result result = CustomModbusRead::Result::Idle;
    uint32_t sequence = 0, baud = 0;
  };
  struct Scan {
    bool active = false, allBauds = false, service = false;
    uint8_t format = 0, formatMode = 0;
    bool page = false;
    uint32_t baud = 9600;
    uint8_t firstAddress = 0, lastAddress = 0, address = 0, fc = 3;
    uint16_t firstReg = 0, lastReg = 0, reg = 0, timeoutMs = 250;
    uint32_t done = 0, total = 0, resultCount = 0;
    uint32_t normal = 0, exceptions = 0, timeout = 0, invalid = 0, occupied = 0;
    CustomModbusRead::Result lastResult = CustomModbusRead::Result::Idle;
    static const uint8_t capacity = 8;
    ScanResult results[capacity];
  };
  Map* maps = nullptr;
  Device* devices = nullptr;
  Scan scan;
  Task task = Task::None;
  Device* current = nullptr;
  uint8_t index = 0, batchCount = 1;
  WriteResult writeResult = WriteResult::Idle;
  uint8_t writeAddress = 0, writeChannel = 0, writeException = 0;
  bool writeFromMqtt = false;

  ~CustomModbusRuntime() {
    while (devices) { Device* d = devices; devices = d->next; delete d; }
    while (maps) { Map* m = maps; maps = m->next; delete m; }
  }
  Map* findMap(uint8_t id) const {
    for (Map* map = maps; map; map = map->next) if (map->id == id) return map;
    return nullptr;
  }
  Device* findDevice(uint8_t address) const {
    for (Device* dev = devices; dev; dev = dev->next) if (dev->address == address) return dev;
    return nullptr;
  }
  uint8_t mapCount() const {
    uint8_t count = 0;
    for (Map* map = maps; map; map = map->next) ++count;
    return count;
  }
  uint8_t deviceCount() const {
    uint8_t count = 0;
    for (Device* dev = devices; dev; dev = dev->next) ++count;
    return count;
  }
  bool mapInUse(uint8_t id) const {
    for (Device* dev = devices; dev; dev = dev->next) if (dev->map->id == id) return true;
    return false;
  }
  bool busy() const { return task != Task::None || scan.active || queueCount || manualAddress; }
  Map* createMap(uint8_t id, const ModbusMap::ParameterDescriptor* params, uint8_t count,
                 const ModbusMap::WriteDescriptor* writes, uint8_t writeCount, size_t jsonBytes,
                 uint8_t version) const {
    if (!id || mapInUse(id) || (!findMap(id) && mapCount() >= MY_485_CUSTOM_MAX_TEMPLATES) ||
        ModbusMap::validateMap(params, count, writes, writeCount, jsonBytes, version) != ModbusMap::MapError::None)
      return nullptr;
    Map* map = new (std::nothrow) Map;
    if (!map) return nullptr;
    map->id = id; map->count = count; map->writeCount = writeCount;
    if (count) map->params = new (std::nothrow) ModbusMap::ParameterDescriptor[count];
    if (writeCount) map->writes = new (std::nothrow) ModbusMap::WriteDescriptor[writeCount];
    if ((count && !map->params) || (writeCount && !map->writes)) { delete map; return nullptr; }
    for (uint8_t i = 0; i < count; ++i) map->params[i] = params[i];
    for (uint8_t i = 0; i < writeCount; ++i) map->writes[i] = writes[i];
    return map;
  }
  bool removeMap(uint8_t id) {
    if (busy() || mapInUse(id)) return false;
    Map** link = &maps;
    while (*link && (*link)->id != id) link = &(*link)->next;
    if (!*link) return false;
    Map* old = *link; *link = old->next; delete old;
    return true;
  }
  bool installMap(Map* map) {
    if (!map || busy() || mapInUse(map->id)) return false;
    if (findMap(map->id)) removeMap(map->id);
    else if (mapCount() >= MY_485_CUSTOM_MAX_TEMPLATES) return false;
    map->next = maps; maps = map;
    return true;
  }
  Device* createDevice(uint8_t address, uint8_t slot, uint8_t mapId, const uint8_t* modes,
                       uint32_t periodMs, uint16_t timeoutMs, bool writeEnabled) const {
    Map* map = findMap(mapId);
    Device* previous = findDevice(address);
    if (!map || !address || address > 247 || slot >= 16 || periodMs < 100 || periodMs > 3600000 ||
        timeoutMs < 50 || timeoutMs > 1000 || (map->count && !modes) ||
        (!previous && deviceCount() >= MY_485_CUSTOM_MAX_DEVICES)) return nullptr;
    for (Device* dev = devices; dev; dev = dev->next)
      if (dev->slot == slot && dev != previous) return nullptr;
    if (previous && previous->slot != slot) return nullptr;
    for (uint8_t i = 0; i < map->count; ++i)
      if (!ModbusMap::validPollMode(modes[i])) return nullptr;
    Device* dev = new (std::nothrow) Device;
    if (!dev) return nullptr;
    dev->address = address; dev->slot = slot; dev->map = map;
    dev->periodMs = periodMs; dev->timeoutMs = timeoutMs; dev->writeEnabled = writeEnabled;
    if (map->count) {
      dev->modes = new (std::nothrow) uint8_t[map->count];
      dev->values = new (std::nothrow) Value[map->count];
      if (!dev->modes || !dev->values) { delete dev; return nullptr; }
      for (uint8_t i = 0; i < map->count; ++i) dev->modes[i] = modes[i];
    }
    return dev;
  }
  bool removeDevice(uint8_t address) {
    if (busy()) return false;
    Device** link = &devices;
    while (*link && (*link)->address != address) link = &(*link)->next;
    if (!*link) return false;
    Device* old = *link; *link = old->next;
    if (nextDevice == old) nextDevice = nullptr;
    delete old;
    return true;
  }
  bool installDevice(Device* dev) {
    if (!dev || busy() || findMap(dev->map->id) != dev->map) return false;
    Device* previous = findDevice(dev->address);
    for (Device* other = devices; other; other = other->next)
      if (other->slot == dev->slot && other != previous) return false;
    if (previous) {
      if (previous->slot != dev->slot || !removeDevice(dev->address)) return false;
    } else if (deviceCount() >= MY_485_CUSTOM_MAX_DEVICES) return false;
    dev->next = devices; devices = dev;
    return true;
  }
  static int paramIndex(const Device* dev, uint8_t channel) {
    if (dev) for (uint8_t i = 0; i < dev->map->count; ++i)
      if (dev->map->params[i].channel == channel) return i;
    return -1;
  }
  bool requestRead(uint8_t address, uint8_t channel) {
    Device* dev = findDevice(address);
    const int i = paramIndex(dev, channel);
    if ((scan.active && scan.service) || manualAddress || i < 0 || !dev->modes[i] || !ModbusMap::canRead(dev->map->params[i].access)) return false;
    manualAddress = address; manualIndex = i;
    return true;
  }
  bool requestWrite(uint8_t address, uint8_t channel, double value, uint32_t now = 0, bool mqtt = false) {
    Device* dev = findDevice(address);
    const int i = paramIndex(dev, channel);
    if ((scan.active && scan.service) || queueCount >= MY_485_CUSTOM_QUEUE_DEPTH || i < 0 || !dev->writeEnabled || (mqtt && !dev->mqttWriteEnabled) || !dev->modes[i]) return false;
    const auto* write = ModbusMap::findWrite(dev->map->writes, dev->map->writeCount, channel);
    ModbusMap::WritePlan plan;
    if (!write || !ModbusMap::planWrite(dev->map->params[i], *write, address, value, plan)) return false;
    if ((task == Task::Write || task == Task::Readback) && current == dev && index == i) return false;
    for (uint8_t j = 0; j < queueCount; ++j)
      if (queue[j].address == address && queue[j].index == i) return false;
    queue[queueCount++] = {address, uint8_t(i), mqtt, now, value};
    return true;
  }
  static uint32_t scanBaud(uint8_t index) {
    static const uint32_t bauds[] = {9600,19200,38400,57600,115200};
    return index < 5 ? bauds[index] : 0;
  }
  static bool validBaud(uint32_t baud) {
    for (uint8_t i = 0; i < 5; ++i) if (baud == scanBaud(i)) return true;
    return false;
  }
  static const uint8_t allFormats = 6;
  static const char* formatName(uint8_t format) {
    static const char* const names[] = {"8N1","8N2","8E1","8E2","8O1","8O2"};
    return format < allFormats ? names[format] : "All";
  }
  static uint8_t formatBits(uint8_t format) {
    return 10 + (format & 1) + (format >= 2);
  }
  void scanPosition() {
    uint32_t offset = scan.done;
    const uint32_t registers = uint32_t(scan.lastReg) - scan.firstReg + 1;
    const uint32_t addresses = uint32_t(scan.lastAddress) - scan.firstAddress + 1;
    scan.reg = scan.firstReg + offset % registers;
    offset /= registers;
    scan.address = scan.firstAddress + offset % addresses;
    offset /= addresses;
    const uint8_t formats = scan.formatMode == allFormats ? allFormats : 1;
    scan.format = scan.formatMode == allFormats ? offset % formats : scan.formatMode;
    if (scan.allBauds) scan.baud = scanBaud(offset / formats);
  }
  bool startScan(uint8_t firstAddress, uint8_t lastAddress, uint8_t fc,
                 uint16_t firstReg, uint16_t lastReg, uint16_t timeoutMs,
                 uint32_t baud = 9600, bool allBauds = false, bool service = false,
                 uint8_t formatMode = 0, bool page = false, uint32_t offset = 0) {
    if (!validBaud(baud) || formatMode > allFormats || ((allBauds || formatMode) && !service) ||
        (service && busy()) || scan.active || task == Task::Scan || !firstAddress || lastAddress > 247 ||
        firstAddress > lastAddress || firstReg > lastReg || fc < 1 || fc > 4 ||
        timeoutMs < 50 || timeoutMs > 1000 ||
        (firstAddress != lastAddress && firstReg != lastReg)) return false;
    const uint32_t total = uint32_t(lastAddress - firstAddress + 1) * (uint32_t(lastReg) - firstReg + 1) *
      (allBauds ? 5 : 1) * (formatMode == allFormats ? allFormats : 1);
    if (offset >= total) return false;
    scan = Scan();
    scan.active = true;
    scan.service = service; scan.allBauds = allBauds; scan.baud = baud;
    scan.firstAddress = firstAddress; scan.lastAddress = lastAddress; scan.fc = fc;
    scan.firstReg = firstReg; scan.lastReg = lastReg; scan.timeoutMs = timeoutMs;
    scan.formatMode = formatMode; scan.page = page;
    scan.total = total; scan.done = offset;
    scanPosition();
    return true;
  }
  void cancelScan() { scan.active = false; }
  ModbusRtu::Request scanRequest() const { return {scan.address, scan.fc, scan.reg, 1, 0}; }
  void scanResult(CustomModbusRead::Result result, uint8_t exception = 0, uint16_t value = 0) {
    using Result = CustomModbusRead::Result;
    scan.lastResult = result;
    if (result == Result::Cancelled || result == Result::Unsupported) { scan.active = false; return; }
    ++scan.done;
    if (result == Result::Normal || result == Result::Exception) {
      if (result == Result::Normal) ++scan.normal;
      else ++scan.exceptions;
      ScanResult& item = scan.results[scan.resultCount++ % Scan::capacity];
      item.address = scan.address; item.reg = scan.reg; item.result = result;
      item.exception = exception; item.value = value; item.sequence = scan.done; item.baud = scan.baud; item.format = scan.format;
    } else if (result == Result::Timeout) ++scan.timeout;
    else if (result == Result::Occupied) ++scan.occupied;
    else ++scan.invalid;
    if (!scan.active) return;
    if (scan.done < scan.total && (!scan.page || scan.resultCount < Scan::capacity)) scanPosition();
    else scan.active = false;
  }
  static bool dueMode(uint8_t mode, uint8_t cycle) {
    return mode != 0 && mode != 3 &&
           (mode != 4 || cycle % 20 == 0) && (mode != 5 || cycle % 60 == 0);
  }
  bool prepareRead(uint32_t now, ModbusRtu::Request& req, uint16_t& timeout, uint32_t baud = 9600) {
    if (task != Task::None) return false;
    batchCount = 1;
    if (manualAddress) {
      current = findDevice(manualAddress); index = manualIndex; manualAddress = 0;
      if (current && ModbusMap::planRead(current->map->params[index], current->address, req)) {
        task = Task::Read; timeout = current->timeoutMs; return true;
      }
      current = nullptr;
    }
    const uint8_t count = deviceCount();
    for (uint8_t d = 0; d < count; ++d) {
      Device* dev = nextDevice ? nextDevice : devices;
      nextDevice = dev->next;
      if (!dev->cycleActive) {
        if (dev->nextCycle && int32_t(now - dev->nextCycle) < 0) continue;
        dev->cycleActive = true; dev->cursor = 0; dev->fallbackEnd = 0;
      }
      while (dev->cursor < dev->map->count) {
        uint8_t i = dev->cursor++;
        const uint8_t mode = dev->modes[i];
        if (!dueMode(mode, dev->cycle)) continue;
        if (!ModbusMap::planRead(dev->map->params[i], dev->address, req)) continue;
        // Do not read gaps or disabled parameters just to form a block.
        if (i >= dev->fallbackEnd) {
          while (dev->cursor < dev->map->count) {
            const uint8_t next = dev->cursor;
            ModbusRtu::Request adjacent;
            if (dev->modes[next] != mode ||
                !ModbusMap::planRead(dev->map->params[next], dev->address, adjacent) ||
                adjacent.function != req.function ||
                uint32_t(req.reg) + req.count != adjacent.reg) break;
            ModbusRtu::Request joined = req;
            joined.count += adjacent.count;
            if (!ModbusRtu::validRequest(joined)) break;
            const uint16_t bytes = joined.function <= 2 ? (joined.count + 7) / 8 + 5 : joined.count * 2 + 5;
            // Keep a block within one RX pass and the configured deadline,
            // allowing margin for quiet detection and processing task cadence.
            if (!baud || bytes > 64 || (uint32_t(bytes) * 10000UL + baud - 1) / baud + 25 > dev->timeoutMs) break;
            req = joined;
            ++dev->cursor;
            ++batchCount;
          }
        }
        current = dev; index = i; timeout = dev->timeoutMs; task = Task::Read;
        return true;
      }
      dev->cycleActive = false;
      dev->cycle = (dev->cycle + 1) % 60;
      dev->nextCycle = now + (dev->misses >= dev->offlineThreshold ? dev->retryMs : dev->periodMs);
    }
    return false;
  }
  bool prepareWrite(ModbusMap::WritePlan& plan, uint16_t& timeout, uint32_t now = 0) {
    if (task != Task::None || !queueCount) return false;
    Command command = queue[0];
    for (uint8_t i = 1; i < queueCount; ++i) queue[i - 1] = queue[i];
    --queueCount;
    if (uint32_t(now - command.queuedAt) >= 5000) {
      writeAddress = command.address; writeResult = WriteResult::Cancelled;
      return false;
    }
    current = findDevice(command.address); index = command.index;
    if (!current || !current->writeEnabled || (command.mqtt && !current->mqttWriteEnabled) || !current->modes[index]) {
      writeAddress = command.address;
      writeResult = WriteResult::Cancelled;
      current = nullptr;
      return false;
    }
    const auto& param = current->map->params[index];
    const auto* write = ModbusMap::findWrite(current->map->writes, current->map->writeCount, param.channel);
    if (!write || !ModbusMap::planWrite(param, *write, current->address, command.value, plan)) {
      current = nullptr; return false;
    }
    expected[0] = plan.words[0]; expected[1] = plan.words[1];
    writeAddress = current->address; writeChannel = param.channel; writeException = 0;
    batchCount = 1;
    writeFromMqtt = command.mqtt;
    writeResult = WriteResult::Pending; task = Task::Write; timeout = current->timeoutMs;
    return true;
  }
  bool mayTransmitWrite() const {
    return task == Task::Write && current && current->writeEnabled && current->modes[index] &&
           (!writeFromMqtt || current->mqttWriteEnabled);
  }
  bool prepareReadback(ModbusRtu::Request& req) const {
    return task == Task::Readback && current &&
      ModbusMap::planRead(current->map->params[index], current->address, req);
  }
  // Return true if any value changed. The caller publishes batchCount entries.
  bool finishRead(const CustomModbusRead& transport, uint32_t now) {
    if (!current || (task != Task::Read && task != Task::Readback)) return false;
    using Result = CustomModbusRead::Result;
    const bool normal = transport.result == Result::Normal;
    const bool readback = task == Task::Readback;
    for (uint8_t i = 0; i < batchCount; ++i) current->values[index + i].changed = false;
    if (batchCount > 1 && !normal) {
      // A failed block does not prove that its individual registers are invalid.
      // Retry each member as a separate read and keep round-robin order.
      current->cursor = index;
      current->fallbackEnd = index + batchCount;
      task = Task::None;
      return false;
    }
    const bool replied = normal || transport.result == Result::Exception;
    const bool recovered = !current->online;
    if (replied) {
      current->lastSeen = now;
      current->misses = 0;
      current->online = true;
    } else if (transport.result != Result::Cancelled) {
      if (current->misses < 255) ++current->misses;
      if (current->misses >= current->offlineThreshold) current->online = false;
    }
    bool changed = false;
    uint16_t offset = 0;
    for (uint8_t i = 0; i < batchCount; ++i) {
      auto& stored = current->values[index + i];
      const auto& param = current->map->params[index + i];
      const uint8_t width = ModbusRtu::wordCount(param.type);
      uint16_t words[2] = {};
      double value = 0;
      bool valid = normal;
      if (valid) {
        if (transport.request.function <= 2)
          words[0] = (transport.frame[3 + offset / 8] >> (offset % 8)) & 1;
        else for (uint8_t w = 0; w < width; ++w)
          words[w] = ModbusRtu::getWord(transport.frame + 3 + 2 * (offset + w));
        valid = ModbusMap::decodeValue(param, words, width, value);
      }
      if (valid) {
        stored.changed = !stored.valid || stored.value != value || recovered;
        stored.value = value;
        stored.valid = true;
      } else if (transport.result != Result::Cancelled) {
        stored.changed = stored.valid;
        stored.valid = false;
      }
      if (readback)
        writeResult = !valid ? WriteResult::Uncertain :
          ((words[0] == expected[0] && words[1] == expected[1]) ? WriteResult::Confirmed : WriteResult::Mismatch);
      changed |= stored.changed;
      offset += width;
    }
    if (!current->online && current->misses >= current->offlineThreshold)
      for (uint8_t i = 0; i < current->map->count; ++i) current->values[i].valid = false;
    task = Task::None;
    return changed;
  }
  void finishWrite(const CustomModbusRead& transport) {
    if (task != Task::Write || !current) return;
    const auto* write = ModbusMap::findWrite(current->map->writes, current->map->writeCount, writeChannel);
    using Result = CustomModbusRead::Result;
    if (transport.result == Result::Normal && write && write->confirmation == ModbusMap::Confirmation::Readback) {
      task = Task::Readback;
      return;
    }
    writeException = transport.exception;
    writeResult = transport.result == Result::Normal ? WriteResult::Confirmed :
      transport.result == Result::Exception ? WriteResult::Exception :
      transport.transmitted ? WriteResult::Uncertain : WriteResult::Cancelled;
    task = Task::None;
  }
  void clearTask() { task = Task::None; current = nullptr; }
  void cancelMqttCommands() {
    for (uint8_t i = 0; i < queueCount;) {
      if (!queue[i].mqtt) { ++i; continue; }
      for (uint8_t j = i + 1; j < queueCount; ++j) queue[j - 1] = queue[j];
      --queueCount;
    }
  }
  void cancelPending() { queueCount = 0; manualAddress = 0; cancelScan(); }
private:
  struct Command { uint8_t address, index; bool mqtt; uint32_t queuedAt; double value; };
  Command queue[MY_485_CUSTOM_QUEUE_DEPTH];
  uint8_t queueCount = 0, manualAddress = 0, manualIndex = 0;
  Device* nextDevice = nullptr;
  uint16_t expected[2] = {};
};
#endif
#endif
