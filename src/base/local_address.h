#pragma once

#include "bus_slots.h"
#include <stdint.h>
#include <stdio.h>
#include <string.h>

// Номера закреплены в g02/owners.csv и g02/kinds.csv. Ноль означает точный текст.
namespace LocalAddress {

inline const char *canonicalAlias(const char *address) {
  static const struct { const char *old; const char *current; } names[] = {
    {"llog_send", "llogs.send"},
    {"ltac_send", "ltac11xx.send"},
    {"lkws306l_send", "lkws306l.send"},
    {"lBOILER_TRANSPORT.cmd_enable", "lboiler_transport.cmd_enable"},
    {"lBOILER_TRANSPORT.cmd_temperature", "lboiler_transport.cmd_temperature"},
    {"lBOILER_TRANSPORT.enable", "lboiler_transport.enable"},
    {"lBOILER_TRANSPORT.relative", "lboiler_transport.relative"},
    {"lBOILER_TRANSPORT.state_enable", "lboiler_transport.state_enable"},
    {"lBOILER_TRANSPORT.state_temperature", "lboiler_transport.state_temperature"},
    {"lBOILER_TRANSPORT.temperature", "lboiler_transport.temperature"},
    {"lrfh.be", "lfloor_heating.remote.enable"},
    {"lrfh.bt", "lfloor_heating.remote.supply"},
    {"lrfh.dp", "lfloor_heating.remote.demand_percent"},
    {"lrfh.hl", "lfloor_heating.remote.heat_load"},
    {"lrfh.nr", "lfloor_heating.remote.normal_request"},
    {"lrfh.q", "lfloor_heating.remote.quality"},
    {"lrfh.relay", "lfloor_heating.remote.relay"},
    {"lrfh.room", "lfloor_heating.remote.room_temperature"},
    {"lrfh.target", "lfloor_heating.remote.setpoint"},
    {"lrfh.tu", "lfloor_heating.remote.turbo"},
  };
  for (const auto &name : names)
    if (!strcmp(address, name.old)) return name.current;
  return address;
}

inline uint32_t makeAddress(unsigned module, unsigned instance, unsigned slot, unsigned channel, unsigned kind) {
  // 0xE0000000…0xEFFFFFFF (56…59) зарезервированы для коротких имён OneWire.
  if (module >= 56 && module <= 59) return 0;
  if (!module || module > 63 || instance > 15 || slot > 255 || channel > 63 || !kind || kind > 254)
    return 0;
  return (uint32_t(module) << 26) | (instance << 22) | (slot << 14) | (channel << 8) | kind;
}

// Разметка ID совпадает с makeAddress. Для OneWire поля имеют другую семантику.
inline bool isOneWire(uint32_t id) { return (id >> 28) == 14; }
inline uint8_t moduleOf(uint32_t id) { return id >> 26; }
inline uint8_t instanceOf(uint32_t id) { return (id >> 22) & 15; }
inline uint8_t slotOf(uint32_t id) { return (id >> 14) & 255; }
inline uint8_t channelOf(uint32_t id) { return (id >> 8) & 63; }
inline uint8_t kindOf(uint32_t id) { return id & 255; }
inline bool validEncoding(uint32_t id) {
  return isOneWire(id) ? ((id >> 24) & 15) != 3 : moduleOf(id) && kindOf(id) && kindOf(id) != 255;
}

inline int adsInstance(unsigned bus, unsigned address) {
  if (!address) address = 0x48;
  if (bus > 3 || address < 0x48 || address > 0x4b) return -1;
  return bus * 4 + address % 4;
}

inline unsigned adsName(unsigned instance) {
#ifdef ADS1115_ADDR
  static constexpr uint8_t addresses[] = ADS1115_ADDR;
  for (uint8_t address : addresses)
    if (adsInstance(0, address) == int(instance)) return address;
#endif
  return 0x48 + instance;
}

// Короткое имя означает напряжение только в режиме 1.
inline unsigned adsKind(unsigned instance) {
#if defined(ADS1115_ADDR) && defined(ADS1115_MODE)
  static constexpr uint8_t addresses[] = ADS1115_ADDR;
  static constexpr uint8_t modes[] = ADS1115_MODE;
  static_assert(sizeof(addresses) == sizeof(modes), "ADS1115 mode count");
  for (unsigned i = 0; i < sizeof(addresses); ++i)
    if (adsInstance(0, addresses[i]) == int(instance))
      return modes[i] == 1 ? 2 : modes[i] == 2 || modes[i] == 3 ? 8 : 0;
#endif
  return 0;
}

inline uint32_t meter(unsigned module, unsigned slot, unsigned param) {
  static const uint8_t tac[] = {2,3,4,13,14,5,23,24,25,26,27,28,15,16,6,17,18,19,7,20,8,21,22};
  static const uint8_t kws[] = {2,2,2,3,3,3,4,4,4,4,13,13,13,13,14,14,14,14,20,20,20,20,
                                5,6,6,6,6,8,21,22,7,29,30,31,32,33,34,35,36,37,38,39,40};
  if (module == 47 && param < sizeof(tac))
    return makeAddress(module, 0, slot, 0, tac[param]);
  if (module != 48 || param >= sizeof(kws)) return 0;
  unsigned phase = param < 6 ? param % 3 + 1 : param < 22 ? (param - 6) % 4 :
                   param >= 23 && param <= 26 ? param - 23 : 0;
  return makeAddress(module, 0, slot, phase, kws[param]);
}

inline bool number(const char *&p, unsigned &value) {
  if (*p < '0' || *p > '9') return false;
  value = *p++ - '0';
  while (*p >= '0' && *p <= '9') {
    if (!value) return false;
    value = value * 10 + (*p++ - '0');
    if (value > 255) return false;
  }
  return true;
}

struct Field {
  const char *name;
  uint8_t kind;
};
static const Field systemFields[] = {{"millis",56}, {"rssi",55}, {"wifi",72}, {"network_priority",71}};
static const Field counters[] = {{".counter",45}, {".rate",46}, {".rate_raw",47}, {".reacalc",82}};
static const Field analogFields[] = {{"",2}, {".adc",83}};
static const Field spikes[] = {{".spike_mv",41}, {".spike_count",42}};
static const Field voltage[] = { {".min_1m",43}, {".max_1m",44}};

static const Field busFields[] = {{".online",1}, {".temperature",8}, {".humidity",58}, {".angle",60},
                                  {".valve_angle",61}, {".valve_state",62}, {".position",10},
                                  {".open",51}, {".close",52}, {".stop",53}};
static const Field channels[] = {{".input",50}, {".output",7}, {".temperature",8},
                                 {".param",161}, {".cmd",162}};

inline unsigned busChannelLimit(unsigned kind) {
  if (kind == 161 || kind == 162) return 63;
  return kind == 8 ? 7U : 8U;
}

// Only exact fixed names enter this table. Optional instance numbers use the slot.
enum PortIndex : uint8_t { Fixed, Decimal, HexByte };
struct PortFamily {
  const char *prefix;
  const Field *fields;
  uint8_t owner, count;
  PortIndex index;
};

template<size_t N>
constexpr PortFamily ports(const char *prefix, const Field (&fields)[N], uint8_t owner, PortIndex index = Fixed) {
  return {prefix, fields, owner, N, index};
}

static const Field clockFields[] = {{".time",84}, {".time_sh",85}, {".date",86}, {".datetime",87},
                                    {".timestamp",88}, {".temp",8}};
static const Field logFields[] = {{".send",143}};
static const Field pidFields[] = {{".temp_sr",8}, {".temp_z",9}, {".temp_out",12}, {".relay",7}};
static const Field thermoFields[] = {{".relay",7}};
static const Field airFields[] = {{".temp",8}, {".hum",58}};
static const Field bmeFields[] = {{".temp",8}, {".hum",58}, {".pre",89}};
static const Field bmpFields[] = {{".temp",8}, {".pre",89}};
static const Field gasFields[] = {{".eco2",90}, {".tvoc",91}};
static const Field ensFields[] = {{".eco2",90}, {".tvoc",91}, {".aqi",92}};
static const Field dustFields[] = {{".measured",83}, {".voltage",2}, {".density",93}};
static const Field lightFields[] = {{"",59}};
static const Field valueFields[] = {{"",12}};
static const Field servoFields[] = {{".d",7}, {".analog",60}};
static const Field encoderFields[] = {{".left",94}, {".right",95}};
static const Field rollerFields[] = {{".pos",10}};
static const Field motorStepFields[] = {{".status",108}, {".gcode",109}, {".axel",110}, {".speed",111},
                                        {".stop",53}, {".brake",112}, {".setpos",113}, {".pos",114},
                                        {".move_to",115}, {".move",116}, {".up",117}, {".down",118}};
static const Field radioFields[] = {{".f",119}, {".v",120}, {".i",121}, {".rds",122}, {".c",123}};
static const Field jbdFields[] = {{".voltage",2}, {".current",3}, {".power",4}, {".capacity",124},
                                  {".max_capacity",125}, {".cycles",126}, {".date",86}, {".balancer",127},
                                  {".balancing",128}, {".error",22}, {".version",129}, {".on_charge",130},
                                  {".mosfets",131}, {".os_bit",132}, {".charg_bin_sensor",133}, {".charg",134},
                                  {".d_bin_sensor",135}, {".d_switch",136}, {".cells",137}, {".t_cnt",138},
                                  {".changer_state",139}, {".changer",140}, {".power_state",50}};
static const Field modeFields[] = {{".mode",49}};
static const Field inaFields[] = {{".changer_state",139}, {".changer",140}, {".fan",142}, {".power",50}};
static const Field inaChannels[] = {{".current",3}, {".voltage",2}, {".shunt",141}};
static const Field inaOutputs[] = {{".current",3}, {".power",4}, {".voltage",2}, {".level",130}, {".balance",128}};
static const Field sensorFields[] = {{".temperature",8}, {".hall",96}, {".brownout.last_reset",97}};
static const Field fpmFields[] = {{".val",12}, {".conf",48}, {".err",98}, {".mode",49}};
static const Field statusFields[] = {{".chip_temperature",8}, {".heap",54}, {".uptime",57}, {".online",1},
                                     {".error_code",73}, {".brownout_reset",97}};
static const Field digits[] = {{".color",99}, {".br",100}, {".dot_st",7}, {".txt",101}, {".msg",102}, {".dot",103}};
static const Field colorFields[] = {{"",106}};
static const Field floorFields[] = {{".online",1}, {".uptime",57}, {".heat_load",63}, {".quality",48},
                                    {".pump_state",64}, {".pump_cmd",65}, {".summer_mode",104}, {".error_code",73}};
static const Field zoneFields[] = {{".air_temperature",75}, {".floor_temperature",76}, {".setpoint_c",9},
                                   {".floor_target",105}, {".enabled",80}, {".valve_state",62}};
static const Field boilerFields[] = {{".online",1}, {".uptime",57}, {".heat_load",63}, {".error_code",73},
                                     {".summer_mode",104}, {".target_temperature",9}, {".supply",77},
                                     {".relative_load",69}, {".mode",49}, {".command_status",67},
                                     {".command_error",68}, {".boiler_on",7}, {".enable",80}};
static const Field otFields[] = {{".connected",79}, {".flame",78}, {".modulation",70}, {".errors",98},
                                 {".diagnostic_code",74}, {".supply",8}, {".pressure",89},
                                 {".supply_set",77}, {".fault",22}, {".status",7}};
static const Field remoteFloorFields[] = {
  {".enable", 144},
  {".supply", 145},
  {".demand_percent", 146},
  {".heat_load", 147},
  {".normal_request", 148},
  {".quality", 149},
  {".relay", 150},
  {".room_temperature", 151},
  {".setpoint", 152},
  {".turbo", 153},
};
static const Field boilerTransportFields[] = {
  {".cmd_enable", 154},
  {".cmd_temperature", 155},
  {".enable", 156},
  {".relative", 157},
  {".state_enable", 158},
  {".state_temperature", 159},
  {".temperature", 160},
};
static const PortFamily families[] = {
  ports("clock", clockFields, 40), ports("ws-didgi", digits, 3), ports("ws-didgi.color.", colorFields, 3, Decimal),
  ports("sensors", sensorFields, 8), ports("status", statusFields, 54), ports("fpm", fpmFields, 45),
  ports("PID-", pidFields, 33, Decimal), ports("TERMOSTAT-", thermoFields, 39, Decimal),
  ports("servo-", servoFields, 10, Decimal), ports("encoder-", encoderFields, 11, Decimal),
  ports("rc433-", valueFields, 23, Decimal), ports("RDM6300", valueFields, 24),
  ports("radio", radioFields, 25), ports("motorstep", motorStepFields, 46, HexByte),
  ports("jdbbms", jbdFields, 31),
  ports("ina3221", inaFields, 30),
  ports("ccs811-", gasFields, 13, HexByte), ports("bh1750-", lightFields, 14, HexByte),
  ports("vl53l0x", valueFields, 15), ports("bme280-", bmeFields, 16, HexByte),
  ports("bmp180-", bmpFields, 17, HexByte), ports("airth", airFields, 18),
  ports("ens160", ensFields, 19), ports("GP2Y10", dustFields, 20), ports("dht-", airFields, 21, Decimal),
  ports("roller-binds-", rollerFields, 41, HexByte), ports("modes-", modeFields, 34, Decimal),
  ports("button", valueFields, 42, Decimal), ports("btn-lg", valueFields, 43, Decimal),
  ports("floor_heating", floorFields, 51), ports("floor_heating.z", zoneFields, 51, Decimal),
  ports("floor_heating.remote", remoteFloorFields, 51), ports("boiler_transport", boilerTransportFields, 53),
  ports("opentherm", otFields, 52), ports("boiler_ctrl", boilerFields, 53), ports("logs", logFields, 38)
};

inline bool hexByte(const char *&p, unsigned &value) {
  value = 0;
  for (unsigned i = 0; i < 2; ++i) {
    char c = *p++;
    if (c >= '0' && c <= '9') value = value * 16 + (c - '0');
    else if (c >= 'a' && c <= 'f') value = value * 16 + (c - 'a' + 10);
    else return false;
  }
  return true;
}

// I3 1…16 — результат правила без суффикса. Каналы Interrupts сохраняют kind 12.
static constexpr unsigned ruleOutputKind = 81;
struct RuleOutput {
  uint8_t type;
  uint8_t role;
  const char *suffix;
};
static const RuleOutput ruleOutputs[] = {
  {9,17,".st"}, {9,18,".val"}, {10,19,".left"}, {10,20,".right"}, {10,21,".val"},
  {11,22,".u"}, {11,23,".r"}, {11,24,".valid"}, {12,25,".u"}
};

// Биты 27…24 задают роль, 23…0 — три байта имени сигнала, не полный ROM.
// 0…2 — основной порт, 3 — резерв, 4…11 — дискретные каналы, 12…15 — аналоговые.
static const char *const oneWireNames[] = {"ds_temp.", "ds_d.", "ds_analog."};

inline uint32_t oneWireId(const char *p) {
  for (unsigned role = 0; role < 3; ++role) {
    const size_t n = strlen(oneWireNames[role]);
    if (strncmp(p, oneWireNames[role], n)) continue;
    p += n;
    unsigned a, b, c, channel;
    if (!number(p, a) || *p++ != ':' || !number(p, b) || *p++ != ':' || !number(p, c)) return 0;
    if (*p) {
      if (!role || *p++ != '.' || !number(p, channel) || *p || channel >= (role == 1 ? 8U : 4U)) return 0;
      role = (role == 1 ? 4 : 12) + channel;
    }
    return 0xe0000000U | (role << 24) | (a << 16) | (b << 8) | c;
  }
  return 0;
}

inline uint32_t parseAddress(const char *p, bool persistent = false) {
  if (!p || !*p) return 0;
  unsigned slot, param;
  if (!strncmp(p, "rewriter-", 9)) {
    unsigned group, type;
    p += 9;
    if (!number(p, group) || *p != '-') return 0;
    ++p;
    if (!number(p, type) || !type || type > 16 || strncmp(p, ":id=", 4)) return 0;
    p += 4;
    if (!number(p, slot)) return 0;
    if (!*p) return makeAddress(36, group, slot, type, ruleOutputKind);
    if (type == 9 && !strncmp(p, ".ch_", 4)) {
      p += 4;
      if (!number(p, param) || *p) return 0;
      return makeAddress(36, group, slot, param, 12);
    }
    for (const auto &output : ruleOutputs)
      if (type == output.type && !strcmp(p, output.suffix))
        return makeAddress(36, group, slot, output.role, ruleOutputKind);
    return 0;
  }
  if (!strncmp(p, "my_485.dev", 10)) {
    p += 10;
    if (!number(p, slot)) return 0;
    // Persistent IDs use devN. Runtime IDs use the registered bus slot.
    if (!slot || slot == 255) return 0;
    int index = persistent ? int(slot) : busSlots.find(slot);
    if (index < 0) return 0;
    for (const auto &field : busFields)
      if (!strcmp(p, field.name)) return makeAddress(49, persistent, index, 0, field.kind);
    for (const auto &field : channels) {
      size_t n = strlen(field.name);
      if (strncmp(p, field.name, n)) continue;
      p += n;
      if (!number(p, param) || *p || !param || param > busChannelLimit(field.kind)) return 0;
      return makeAddress(49, persistent, index, param, field.kind);
    }
    return 0;
  }
  if (!strncmp(p, "ds_", 3)) return oneWireId(p);
  if (!strncmp(p, "watchdog-", 9)) {
    p += 9;
    unsigned instance;
    if (!number(p, instance)) return 0;
    if (!strcmp(p, ".out")) return makeAddress(6, instance, 0, 1, 7);
    if (!strcmp(p, ".cnt")) return makeAddress(6, instance, 0, 0, 45);
    if (strncmp(p, ".st_", 4)) return 0;
    p += 4;
    return number(p, slot) && slot < 30 && !*p ? makeAddress(6, instance, slot, 0, 7) : 0;
  }
  if (!strncmp(p, "gpio.", 5)) {
    p += 5;
    return number(p, slot) && !*p ? makeAddress(29, 0, slot, 0, 7) : 0;
  }
  if (!strncmp(p, "gpio-", 5)) {
    p += 5;
    unsigned bank;
    if (!hexByte(p, bank) || bank < 0x20 || bank > 0x27 || *p++ != '.') return 0;
    return number(p, slot) && !*p && slot < 16 ? makeAddress(29, bank - 0x1f, slot, 0, 7) : 0;
  }
  if (!strncmp(p, "pca9685-", 8)) {
    p += 8;
    if (!hexByte(p, slot)) return 0;
    for (const auto &field : servoFields) {
      size_t n = strlen(field.name);
      if (strncmp(p, field.name, n) || p[n] != '.') continue;
      p += n + 1;
      return number(p, param) && param < 16 && !*p ? makeAddress(32, 0, slot, param, field.kind) : 0;
    }
    return 0;
  }
  if (!strncmp(p, "jdbbms.cell_", 12) || (!strncmp(p, "jdbbms.t_", 9) && p[9] >= '0' && p[9] <= '9')) {
    bool cell = p[7] == 'c';
    p += cell ? 12 : 9;
    return number(p, param) && param && param <= (cell ? 16U : 6U) && !*p ?
           makeAddress(31, 0, 0, param, cell ? 2 : 8) : 0;
  }
  if (!strncmp(p, "ina3221.ch", 10) && p[10] >= '0' && p[10] <= '9') {
    p += 10;
    if (!number(p, slot) || slot < 0x40 || slot > 0x43 || *p++ != '.' ||
        !number(p, param) || param > 2) return 0;
    for (const auto &field : inaChannels)
      if (!strcmp(p, field.name)) return makeAddress(30, 0, slot, param, field.kind);
    return 0;
  }
  if (!strncmp(p, "ina3221.out.", 12)) {
    p += 12;
    if (!number(p, slot)) return 0;
    for (const auto &field : inaOutputs)
      if (!strcmp(p, field.name)) return makeAddress(30, 1, slot, 0, field.kind);
    return 0;
  }
  if (!strncmp(p, "modes-", 6)) {
    const char *suffix = p + 6;
    if (number(suffix, slot) && !strncmp(suffix, ".val.", 5)) {
      suffix += 5;
      return number(suffix, param) && !*suffix ? makeAddress(34, 1 + (param >> 6), slot, param & 63, 12) : 0;
    }
  }
  if (!strncmp(p, "analog-", 7)) {
    p += 7;
    if (!number(p, slot)) return 0;
    for (const auto &field : analogFields)
      if (!strcmp(p, field.name)) return makeAddress(7, 0, slot, 0, field.kind);
    return 0;
  }
  if (!strncmp(p, "counter-", 8)) {
    p += 8;
    if (!number(p, slot)) return 0;
    for (const auto &field : counters)
      if (!strcmp(p, field.name)) return makeAddress(9, 0, slot, 0, field.kind);
    return 0;
  }
  if (!strncmp(p, "ads1115-", 8)) {
    p += 8;
    unsigned address = 0;
    if (*p == '4' && p[1] && strchr("89ab", p[1]))
      address = 0x40 + (p[1] <= '9' ? p[1] - '0' : p[1] - 'a' + 10);
    else if (strncmp(p, "00", 2)) return 0;
    int instance = adsInstance(0, address);
    if (p[2] != '.' || adsName(instance) != address) return 0;
    for (const auto &field : spikes)
      if (!strcmp(p + 2, field.name)) return makeAddress(26, instance, 0, 0, field.kind);
    p += 3;
    if (!strncmp(p, "adc.", 4) || !strncmp(p, "u.", 2) || !strncmp(p, "r.", 2)) {
      unsigned kind = *p == 'a' ? 83 : *p == 'u' ? 2 : 107;
      p += kind == 83 ? 4 : 2;
      return number(p, slot) && slot < 4 && !*p ? makeAddress(26, instance, slot, 1, kind) : 0;
    }
    if (!number(p, slot) || slot > 3) return 0;
    if (!*p) return makeAddress(26, instance, slot, 0, adsKind(instance));
    for (const auto &field : voltage)
      if (!strcmp(p, field.name)) return makeAddress(26, instance, slot, 0, field.kind);
    return 0;
  }
  unsigned module = !strncmp(p, "tac11xx.", 8) ? 47 : !strncmp(p, "kws306l.", 8) ? 48 : 0;
  if (module) {
    p += 8;
    if (!strcmp(p, "send")) return makeAddress(module, 0, 0, 0, 143);
    if (!strncmp(p, "online.", 7)) {
      p += 7;
      return number(p, slot) && !*p ? makeAddress(module, 0, slot, 0, 1) : 0;
    }
    bool command = module == 48 && !strncmp(p, "cmd.", 4);
    if (command) p += 4;
    bool write = !command && !strncmp(p, "write.", 6);
    if (write) p += 6;
    if (!number(p, slot) || *p != '.') return 0;
    ++p;
    if (!number(p, param) || *p || command != (param >= 41) ||
        write != (module == 47 ? param == 18 : param >= 30 && param < 41)) return 0;
    return meter(module, slot, param);
  }
  for (const auto &field : systemFields)
    if (!strcmp(p, field.name)) return makeAddress(55, 0, 0, 0, field.kind);
  for (const auto &family : families) {
    if (*p != *family.prefix) continue;
    const size_t n = strlen(family.prefix);
    if (strncmp(p, family.prefix, n)) continue;
    const char *suffix = p + n;
    slot = 0;
    if (family.index == Decimal && !number(suffix, slot)) continue;
    if (family.index == HexByte && !hexByte(suffix, slot)) continue;
    for (unsigned i = 0; i < family.count; ++i)
      if (!strcmp(suffix, family.fields[i].name)) return makeAddress(family.owner, 0, slot, 0, family.fields[i].kind);
  }
  return 0;
}

inline bool addressToCode(uint32_t id, char *out, size_t size) {
  if (!out || !size) return false;
  *out = 0;
  unsigned module = moduleOf(id), instance = instanceOf(id), slot = slotOf(id);
  unsigned kind = kindOf(id);
  int length = -1;
  if (isOneWire(id)) {
    unsigned role = (id >> 24) & 15;
    if (role == 3) return false;
    unsigned a = (id >> 16) & 255, b = (id >> 8) & 255;
    if (role < 3)
      length = snprintf(out, size, "%s%u:%u:%u", oneWireNames[role], a, b, kind);
    else
      length = snprintf(out, size, "%s%u:%u:%u.%u", oneWireNames[role < 12 ? 1 : 2], a, b, kind, (role - 4) % 8);
  }
  if (module == 6) {
    if (id == makeAddress(6, instance, 0, 1, 7)) length = snprintf(out, size, "watchdog-%u.out", instance);
    if (id == makeAddress(6, instance, 0, 0, 45)) length = snprintf(out, size, "watchdog-%u.cnt", instance);
    if (slot < 30 && id == makeAddress(6, instance, slot, 0, 7))
      length = snprintf(out, size, "watchdog-%u.st_%u", instance, slot);
  }
  if (module == 36 && kind == 12)
    length = snprintf(out, size, "rewriter-%u-9:id=%u.ch_%u", instance, slot, unsigned(channelOf(id)));
  if (module == 36 && kind == ruleOutputKind) {
    unsigned role = channelOf(id);
    if (role && role <= 16)
      length = snprintf(out, size, "rewriter-%u-%u:id=%u", instance, role, slot);
    else
      for (const auto &output : ruleOutputs)
        if (role == output.role)
          length = snprintf(out, size, "rewriter-%u-%u:id=%u%s", instance, unsigned(output.type), slot, output.suffix);
  }
  if (module == 49 && ((!instance && slot < sizeof(busSlots.names)) || (instance == 1 && slot < 255))) {
    unsigned number = instance ? slot : __atomic_load_n(busSlots.names + slot, __ATOMIC_RELAXED);
    if (!number) return false;
    unsigned channel = channelOf(id);
    if (!channel) {
      for (const auto &field : busFields)
        if (kind == field.kind) length = snprintf(out, size, "my_485.dev%u%s", number, field.name);
    } else if (channel <= busChannelLimit(kind)) {
      for (const auto &field : channels)
        if (kind == field.kind) length = snprintf(out, size, "my_485.dev%u%s%u", number, field.name, channel);
    }
  }
  if (module == 29 && id == makeAddress(29, 0, slot, 0, 7))
    length = snprintf(out, size, "gpio.%u", slot);
  if (module == 29 && instance && instance <= 8 && slot < 16 && id == makeAddress(29, instance, slot, 0, 7))
    length = snprintf(out, size, "gpio-%02x.%u", instance + 0x1f, slot);
  if (module == 32) {
    unsigned channel = channelOf(id);
    if (channel < 16 && id == makeAddress(32, 0, slot, channel, kind))
      for (const auto &field : servoFields)
        if (kind == field.kind)
          length = snprintf(out, size, "pca9685-%02x%s.%u", slot, field.name, channel);
  }
  if (module == 31) {
    unsigned channel = channelOf(id);
    if (channel && (kind == 2 || kind == 8) && channel <= (kind == 2 ? 16U : 6U) &&
        id == makeAddress(31, 0, 0, channel, kind))
      length = snprintf(out, size, "jdbbms.%s_%u", kind == 2 ? "cell" : "t", channel);
  }
  if (module == 30) {
    unsigned channel = channelOf(id);
    if (!instance && slot >= 0x40 && slot <= 0x43 && channel <= 2)
      for (const auto &field : inaChannels)
        if (kind == field.kind)
          length = snprintf(out, size, "ina3221.ch%u.%u%s", slot, channel, field.name);
    if (instance == 1 && !channel)
      for (const auto &field : inaOutputs)
        if (kind == field.kind)
          length = snprintf(out, size, "ina3221.out.%u%s", slot, field.name);
  }
  if (module == 34 && instance >= 1 && instance <= 4 && kind == 12)
    length = snprintf(out, size, "modes-%u.val.%u", slot, ((instance - 1) << 6) | unsigned(channelOf(id)));
  if (module == 26 && instance < 4 && slot < 4 && (kind == 83 || kind == 2 || kind == 107) &&
      id == makeAddress(26, instance, slot, 1, kind))
    length = snprintf(out, size, "ads1115-%02x.%s.%u", adsName(instance), kind == 83 ? "adc" : kind == 2 ? "u" : "r", slot);
  if (module == 55)
    for (const auto &field : systemFields)
      if (id == makeAddress(55, 0, 0, 0, field.kind)) length = snprintf(out, size, "%s", field.name);
  if (module == 7)
    for (const auto &field : analogFields)
      if (id == makeAddress(7, 0, slot, 0, field.kind)) length = snprintf(out, size, "analog-%u%s", slot, field.name);
  if (module == 26 && instance < 4)
    for (const auto &field : spikes)
      if (id == makeAddress(26, instance, 0, 0, field.kind))
        length = snprintf(out, size, "ads1115-%02x%s", adsName(instance), field.name);
  if (module == 9)
    for (const auto &field : counters)
      if (id == makeAddress(9, 0, slot, 0, field.kind)) length = snprintf(out, size, "counter-%u%s", slot, field.name);
  if (module == 26 && instance < 4 && slot < 4 &&
      id == makeAddress(26, instance, slot, 0, adsKind(instance)))
    length = snprintf(out, size, "ads1115-%02x.%u", adsName(instance), slot);
  if (module == 26 && instance < 4 && slot < 4)
    for (const auto &field : voltage)
      if (id == makeAddress(26, instance, slot, 0, field.kind))
        length = snprintf(out, size, "ads1115-%02x.%u%s", adsName(instance), slot, field.name);
  if (module == 47 || module == 48) {
    const char *name = module == 47 ? "tac11xx" : "kws306l";
    if (id == makeAddress(module, 0, 0, 0, 143))
      length = snprintf(out, size, "%s.send", name);
    else if (kind == 1 && id == makeAddress(module, 0, slot, 0, 1))
      length = snprintf(out, size, "%s.online.%u", name, slot);
    else
      for (unsigned i = 0; i < (module == 47 ? 23U : 43U); ++i)
        if (meter(module, slot, i) == id) {
          bool write = module == 47 ? i == 18 : i >= 30;
          length = snprintf(out, size, "%s.%s%u.%u", name, i >= 41 ? "cmd." : write ? "write." : "", slot, i);
          break;
        }
  }
  if (length < 0 && id == makeAddress(module, 0, slot, 0, kind))
    for (const auto &family : families) {
      if (family.owner != module || (family.index == Fixed && slot)) continue;
      for (unsigned i = 0; i < family.count; ++i) {
        const Field &field = family.fields[i];
        if (field.kind != kind) continue;
        if (family.index == Fixed) length = snprintf(out, size, "%s%s", family.prefix, field.name);
        else length = snprintf(out, size, family.index == Decimal ? "%s%u%s" : "%s%02x%s", family.prefix, slot, field.name);
        break;
      }
      if (length >= 0) break;
    }
  if (length > 0 && size_t(length) < size) return true;
  *out = 0;
  return false;
}

inline bool addressToLocal(uint32_t id, char *out, size_t size) {
  if (!out || !size) return false;
  *out = 0;
  if (!addressToCode(id, out + 1, size - 1)) return false;
  *out = 'l';
  return true;
}

inline uint32_t parseLocal(const char *p, bool persistent = false) {
  return p && *p == 'l' ? parseAddress(p + 1, persistent) : 0;
}
}
