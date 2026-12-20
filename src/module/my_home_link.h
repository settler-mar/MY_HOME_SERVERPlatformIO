#ifndef MY_HOME_LINK_H
#define MY_HOME_LINK_H

#include <WiFiUdp.h>
#include <ArduinoJson.h>

#ifndef MY_HOME_LINK_MAX_PEERS
#define MY_HOME_LINK_MAX_PEERS 12
#endif

#ifndef MY_HOME_LINK_MAX_CHANNELS
#define MY_HOME_LINK_MAX_CHANNELS 24
#endif

#ifndef MY_HOME_LINK_MAX_DISCOVERED
#define MY_HOME_LINK_MAX_DISCOVERED 4
#endif

#ifndef MY_HOME_LINK_PACKET_SIZE
#define MY_HOME_LINK_PACKET_SIZE 64
#endif

#ifndef MY_HOME_LINK_MQTT_ONLY_CHANNELS
#define MY_HOME_LINK_MQTT_ONLY_CHANNELS 1
#endif

#ifndef MY_HOME_LINK_PORT
#define MY_HOME_LINK_PORT 19777
#endif

enum MyHomeLinkPacketType : uint8_t {
  LINK_PACKET_DISCOVER = 1,
  LINK_PACKET_DISCOVER_REPLY = 2,
  LINK_PACKET_PAIR_REQUEST = 3,
  LINK_PACKET_PAIR_ACK = 4,
  LINK_PACKET_STATE = 5
};

enum MyHomeLinkValueType : uint8_t {
  LINK_VALUE_INT32 = 0,
  LINK_VALUE_CENTI = 1,
  LINK_VALUE_BOOL = 2,
  LINK_VALUE_TEXT = 3
};

enum MyHomeLinkTransport : uint8_t {
  LINK_TRANSPORT_NONE = 0,
  LINK_TRANSPORT_UDP = 1,
  LINK_TRANSPORT_MQTT = 2
};

enum MyHomeLinkRole : uint8_t {
  LINK_ROLE_GENERIC = 0,
  LINK_ROLE_FLOOR = 1,
  LINK_ROLE_BOILER_OWNER = 2,
  LINK_ROLE_ROOM_SENSOR = 3
};

struct MyHomeLinkPeer {
  bool used;
  bool udp_enabled;
  bool mqtt_enabled;
  uint32_t node_id;
  uint8_t uid[6];
  uint8_t key[16];
  char name[16];
  uint8_t role;
  uint32_t ip;
  uint32_t last_udp_seen;
  uint32_t last_mqtt_seen;
  uint32_t last_udp_boot;
  uint32_t last_mqtt_boot;
  uint32_t previous_udp_boot;
  uint32_t previous_mqtt_boot;
  uint32_t last_udp_sequence;
  uint32_t last_mqtt_sequence;
  uint32_t last_applied_boot;
  uint32_t previous_applied_boot;
  uint32_t last_applied_sequence;
  uint32_t last_tx;
  uint32_t last_mqtt_tx;
  uint16_t failover_count;
  uint8_t active_transport;
  uint8_t udp_recovery_count;
  bool compatible;
  bool online;
  bool degraded;

  MyHomeLinkPeer()
      : used(false), udp_enabled(true), mqtt_enabled(true), node_id(0), role(LINK_ROLE_GENERIC),
        ip(0), last_udp_seen(0), last_mqtt_seen(0), last_udp_boot(0),
        last_mqtt_boot(0), previous_udp_boot(0), previous_mqtt_boot(0),
        last_udp_sequence(0), last_mqtt_sequence(0), last_applied_boot(0),
        previous_applied_boot(0), last_applied_sequence(0), last_tx(0), last_mqtt_tx(0),
        failover_count(0), active_transport(LINK_TRANSPORT_NONE),
        udp_recovery_count(0), compatible(true), online(false), degraded(false) {
    memset(uid, 0, sizeof(uid));
    memset(key, 0, sizeof(key));
    name[0] = 0;
  }
};

struct MyHomeLinkChannel {
  bool used;
  uint32_t peer_id;
  uint8_t channel_id;
  uint8_t direction; // 0 = receive, 1 = transmit, 2 = mqtt-only bidirectional
  uint8_t value_type;
  char address[40];
  char bridge_address[64];
  char command_address[64];
  int32_t value;
  bool has_value;
  uint8_t quality;
  uint32_t last_update;
  uint32_t last_dispatch;

  MyHomeLinkChannel()
      : used(false), peer_id(0), channel_id(0), direction(0), value_type(LINK_VALUE_INT32),
        value(0), has_value(false), quality(0), last_update(0), last_dispatch(0) {
    address[0] = 0;
    bridge_address[0] = 0;
    command_address[0] = 0;
  }
};

struct MyHomeLinkDiscovered {
  bool used;
  uint32_t node_id;
  uint8_t uid[6];
  char name[16];
  uint8_t role;
  IPAddress ip;
  uint32_t last_seen;

  MyHomeLinkDiscovered()
      : used(false), node_id(0), role(LINK_ROLE_GENERIC), ip(0, 0, 0, 0), last_seen(0) {
    memset(uid, 0, sizeof(uid));
    name[0] = 0;
  }
};

struct __attribute__((packed)) MyHomeLinkStoredHeader {
  uint32_t magic;
  uint8_t version;
  uint8_t node_role;
  uint8_t mqtt_backup;
  uint8_t peer_count;
  uint8_t channel_count;
  uint16_t udp_port;
  uint16_t state_interval;
  uint16_t mqtt_interval;
  uint16_t udp_failover_timeout;
  uint16_t offline_timeout;
  char node_name[24];
};

struct __attribute__((packed)) MyHomeLinkStoredPeer {
  uint32_t node_id;
  uint8_t uid[6];
  uint8_t key[16];
  char name[24];
  uint8_t role;
  uint8_t flags;
  uint8_t ip[4];
};

struct __attribute__((packed)) MyHomeLinkStoredChannel {
  uint32_t peer_id;
  uint8_t channel_id;
  uint8_t direction;
  uint8_t value_type;
  char address[40];
  char bridge_address[64];
  char command_address[64];
};

struct __attribute__((packed)) MyHomeLinkStoredChannelV4 {
  uint32_t peer_id;
  uint8_t channel_id;
  uint8_t direction;
  uint8_t value_type;
  char address[40];
  char bridge_address[64];
};

struct __attribute__((packed)) MyHomeLinkStoredChannelV3 {
  uint32_t peer_id;
  uint8_t channel_id;
  uint8_t direction;
  uint8_t value_type;
  char address[40];
  char bridge_address[40];
};

struct __attribute__((packed)) MyHomeLinkStoredChannelV2 {
  uint32_t peer_id;
  uint8_t channel_id;
  uint8_t direction;
  uint8_t value_type;
  char address[40];
};

class MY_HOME_LINK_Model : public BaseModule {
public:
  MY_HOME_LINK_Model();
  void loopFast();
  void loopSecond();
  void dataIn(String addr, String val);
  bool config_http(String url);
  void val(JsonDocument &root);
  bool isBoilerOwner() const { return node_role == LINK_ROLE_BOILER_OWNER; }
  bool isFloorController() const { return node_role == LINK_ROLE_FLOOR; }
  bool isReceiveAddress(const String &address) const;
  bool receiveFresh(const String &address, uint16_t stale_s) const;
  bool receiveOnline(const String &address) const;

private:
  static const uint16_t MAGIC = 0x4D48;
  static const uint8_t PROTOCOL_VERSION = 2;
  static const uint8_t HEADER_SIZE = 26;
  static const uint8_t MAC_SIZE = 8;

  WiFiUDP udp;
  MyHomeLinkPeer peers[MY_HOME_LINK_MAX_PEERS];
  MyHomeLinkChannel channels[MY_HOME_LINK_MAX_CHANNELS];
  MyHomeLinkDiscovered discovered[MY_HOME_LINK_MAX_DISCOVERED];
  uint8_t packet[MY_HOME_LINK_PACKET_SIZE];

  uint32_t node_id;
  uint8_t uid[6];
  uint32_t boot_id;
  uint32_t sequence;
  char node_name[24];
  uint8_t node_role;
  uint16_t udp_port;
  uint16_t state_interval;
  uint16_t mqtt_interval;
  uint16_t udp_failover_timeout;
  uint16_t offline_timeout;
  bool mqtt_backup;
  bool pairing_open;
  bool udp_started;
  bool publishing_remote;
  uint32_t pairing_until;
  uint32_t last_discovery;
  uint32_t last_peer_discovery;
  IPAddress last_local_ip;
  String status_message;
  String baseJson = "/pages_base/my_home_link.json";

  void configJson();
  bool load();
  bool loadPath(const String& path);
  bool save();
  bool saveChannelFromHttp();
  bool saveChannelsFromHttp();
  bool removeChannelFromHttp();
  bool hasAnyChannel();
  bool hasOppositeLocalChannel(const MyHomeLinkChannel &channel);
  bool hasLegacyBoilerChannels();
  bool hasLocalMqttAddress(const char *address);
  void clearChannels();
  bool addLocalMqttChannel(uint8_t channel_id, uint8_t direction, uint8_t value_type,
                           const char *local_address, const char *mqtt_address,
                           const char *command_address = nullptr);
  void seedDefaultChannels();
  void subscribeChannel(MyHomeLinkChannel &channel);
  void resetRuntime();
  void ensureUdp();
  IPAddress localIp();
  void processUdp();
  void processFrame(const uint8_t *data, size_t length, const IPAddress &remote_ip, uint8_t transport);
  size_t buildFrame(uint8_t type, uint32_t receiver, uint16_t schema,
                    const uint8_t *payload, size_t payload_length, uint8_t *out,
                    const uint8_t *mac_key = nullptr);
  bool decodeHeader(const uint8_t *data, size_t length, uint8_t &type, uint32_t &sender,
                    uint32_t &receiver, uint16_t &schema, uint32_t &frame_boot,
                    uint32_t &frame_sequence, uint16_t &payload_length);
  void sendUdp(const IPAddress &ip, const uint8_t *data, size_t length);
  void sendDiscovery(uint8_t type, const IPAddress &ip, uint32_t receiver = 0);
  void sendPairRequest(MyHomeLinkPeer &peer);
  void handleIdentity(uint8_t type, uint32_t sender, const uint8_t *payload,
                      size_t payload_length, const IPAddress &remote_ip);
  void handleState(MyHomeLinkPeer &peer, const uint8_t *frame, size_t frame_length,
                   const uint8_t *payload, size_t payload_length, uint16_t schema,
                   uint32_t frame_boot, uint32_t frame_sequence, uint8_t transport);
  bool validateStatePayload(uint32_t peer_id, const uint8_t *payload, size_t payload_length);
  void applyStatePayload(uint32_t peer_id, const uint8_t *payload, size_t payload_length);
  void sendStates();
  size_t buildStatePayload(uint32_t peer_id, uint8_t *out, size_t max_length);
  uint16_t channelSchema(uint32_t peer_id, uint8_t direction);
  bool stateFits(uint32_t peer_id, uint8_t direction);
  bool parseChannelValue(uint8_t value_type, const String &text, int32_t &value);
  String formatChannelValue(uint8_t value_type, int32_t value);
  String formatMqttValue(uint8_t value_type, int32_t value);
  bool acceptSequence(uint32_t frame_boot, uint32_t frame_sequence,
                      uint32_t &current_boot, uint32_t &previous_boot,
                      uint32_t &current_sequence);
  bool isNewApplied(MyHomeLinkPeer &peer, uint32_t frame_boot, uint32_t frame_sequence);
  void invalidatePeerChannels(uint32_t peer_id);
  void maintainPeers();
  void publishPeerStatus(MyHomeLinkPeer &peer, bool force = false);

  MyHomeLinkPeer *findPeer(uint32_t id);
  MyHomeLinkPeer *addPeer(uint32_t id, const uint8_t *peer_uid, const char *peer_name,
                          uint8_t role, const IPAddress &ip);
  void removePeer(uint32_t id);
  MyHomeLinkDiscovered *findDiscovered(uint32_t id);
  void rememberDiscovered(uint32_t id, const uint8_t *peer_uid, const char *peer_name,
                          uint8_t role, const IPAddress &ip);
  bool pairDiscovered(uint32_t id);
  MyHomeLinkChannel *findChannel(uint32_t peer_id, uint8_t channel_id, uint8_t direction);

  uint16_t crc16(const uint8_t *data, size_t length, bool frame = false);
  uint16_t crc16Update(uint16_t crc, const uint8_t *data, size_t length);
  uint64_t sipHashFrame(const uint8_t *data, size_t length, const uint8_t *key);
  bool hasKey(const uint8_t *key);
  void makePairKey(uint8_t *key);
  void putU16(uint8_t *data, size_t offset, uint16_t value);
  void putU32(uint8_t *data, size_t offset, uint32_t value);
  uint16_t getU16(const uint8_t *data, size_t offset);
  uint32_t getU32(const uint8_t *data, size_t offset);
  uint32_t parseU32(const String &value);
  void copyText(char *target, size_t target_size, const String &value);
  void copyText(char *target, size_t target_size, const char *value);
  String ipToString(const IPAddress &ip);
  uint32_t ipToU32(const IPAddress &ip);
  IPAddress u32ToIp(uint32_t ip);
  String uidToString(const uint8_t *value);
  bool parseUid(const String &value, uint8_t *out);
  uint32_t makeNodeId();
  void makeUid();
  String roleName(uint8_t role);
  String transportName(uint8_t transport);

#if defined(MQTT_CLIENT) && defined(MY_HOME_LINK_MQTT_BACKUP)
  void subscribeMqtt();
  void publishMqtt(uint32_t receiver, const uint8_t *data, size_t length);
  size_t base64Encode(const uint8_t *input, size_t length, char *output, size_t output_size);
  size_t base64Decode(const String &input, uint8_t *output, size_t output_size);
#endif
};

void MY_HOME_LINK_Model::copyText(char *target, size_t target_size, const String &value) {
  if (target_size == 0) return;
  size_t length = min(value.length(), target_size - 1);
  memcpy(target, value.c_str(), length);
  target[length] = 0;
}

void MY_HOME_LINK_Model::copyText(char *target, size_t target_size, const char *value) {
  if (target_size == 0) return;
  if (!value) {
    target[0] = 0;
    return;
  }
  size_t length = min(strlen(value), target_size - 1);
  memcpy(target, value, length);
  target[length] = 0;
}

uint32_t MY_HOME_LINK_Model::parseU32(const String &value) {
  return (uint32_t)strtoul(value.c_str(), nullptr, 0);
}

void MY_HOME_LINK_Model::putU16(uint8_t *data, size_t offset, uint16_t value) {
  data[offset] = (uint8_t)(value >> 8);
  data[offset + 1] = (uint8_t)value;
}

void MY_HOME_LINK_Model::putU32(uint8_t *data, size_t offset, uint32_t value) {
  data[offset] = (uint8_t)(value >> 24);
  data[offset + 1] = (uint8_t)(value >> 16);
  data[offset + 2] = (uint8_t)(value >> 8);
  data[offset + 3] = (uint8_t)value;
}

uint16_t MY_HOME_LINK_Model::getU16(const uint8_t *data, size_t offset) {
  return ((uint16_t)data[offset] << 8) | data[offset + 1];
}

uint32_t MY_HOME_LINK_Model::getU32(const uint8_t *data, size_t offset) {
  return ((uint32_t)data[offset] << 24) | ((uint32_t)data[offset + 1] << 16) |
         ((uint32_t)data[offset + 2] << 8) | data[offset + 3];
}

uint16_t MY_HOME_LINK_Model::crc16(const uint8_t *data, size_t length, bool frame) {
  uint16_t crc = 0xFFFF;
  for (size_t i = 0; i < length; i++) {
    uint8_t value = (frame && (i == 24 || i == 25)) ? 0 : data[i];
    crc ^= (uint16_t)value << 8;
    for (uint8_t bit = 0; bit < 8; bit++) {
      crc = (crc & 0x8000) ? (uint16_t)((crc << 1) ^ 0x1021) : (uint16_t)(crc << 1);
    }
  }
  return crc;
}

uint16_t MY_HOME_LINK_Model::crc16Update(uint16_t crc, const uint8_t *data, size_t length) {
  for (size_t i = 0; i < length; i++) {
    crc ^= (uint16_t)data[i] << 8;
    for (uint8_t bit = 0; bit < 8; bit++)
      crc = (crc & 0x8000) ? (uint16_t)((crc << 1) ^ 0x1021) : (uint16_t)(crc << 1);
  }
  return crc;
}

uint64_t MY_HOME_LINK_Model::sipHashFrame(const uint8_t *data, size_t length,
                                           const uint8_t *key) {
  auto read64 = [](const uint8_t *value) -> uint64_t {
    uint64_t out = 0;
    for (uint8_t i = 0; i < 8; i++) out |= (uint64_t)value[i] << (8 * i);
    return out;
  };
  auto rotate = [](uint64_t value, uint8_t shift) -> uint64_t {
    return (value << shift) | (value >> (64 - shift));
  };
  uint64_t v0 = 0x736f6d6570736575ULL ^ read64(key);
  uint64_t v1 = 0x646f72616e646f6dULL ^ read64(key + 8);
  uint64_t v2 = 0x6c7967656e657261ULL ^ read64(key);
  uint64_t v3 = 0x7465646279746573ULL ^ read64(key + 8);
  auto round = [&]() {
    v0 += v1; v1 = rotate(v1, 13); v1 ^= v0; v0 = rotate(v0, 32);
    v2 += v3; v3 = rotate(v3, 16); v3 ^= v2;
    v0 += v3; v3 = rotate(v3, 21); v3 ^= v0;
    v2 += v1; v1 = rotate(v1, 17); v1 ^= v2; v2 = rotate(v2, 32);
  };
  size_t offset = 0;
  while (offset + 8 <= length) {
    uint64_t block = 0;
    for (uint8_t i = 0; i < 8; i++) {
      size_t index = offset + i;
      uint8_t value = index == 24 || index == 25 ? 0 : data[index];
      block |= (uint64_t)value << (8 * i);
    }
    v3 ^= block; round(); round(); v0 ^= block;
    offset += 8;
  }
  uint64_t tail = (uint64_t)length << 56;
  for (uint8_t i = 0; offset + i < length; i++) {
    size_t index = offset + i;
    uint8_t value = index == 24 || index == 25 ? 0 : data[index];
    tail |= (uint64_t)value << (8 * i);
  }
  v3 ^= tail; round(); round(); v0 ^= tail;
  v2 ^= 0xff;
  round(); round(); round(); round();
  return v0 ^ v1 ^ v2 ^ v3;
}

bool MY_HOME_LINK_Model::hasKey(const uint8_t *value) {
  uint8_t combined = 0;
  for (uint8_t i = 0; i < 16; i++) combined |= value[i];
  return combined != 0;
}

void MY_HOME_LINK_Model::makePairKey(uint8_t *value) {
  for (uint8_t i = 0; i < 16; i += 4) {
#ifdef ESP32
    uint32_t random_value = esp_random();
#else
    uint32_t random_value = ((uint32_t)random(0x10000) << 16) | random(0x10000);
#endif
    memcpy(value + i, &random_value, sizeof(random_value));
  }
}

String MY_HOME_LINK_Model::ipToString(const IPAddress &ip) {
  return String(ip[0]) + "." + String(ip[1]) + "." + String(ip[2]) + "." + String(ip[3]);
}

uint32_t MY_HOME_LINK_Model::ipToU32(const IPAddress &ip) {
  return ((uint32_t)ip[0] << 24) | ((uint32_t)ip[1] << 16) |
         ((uint32_t)ip[2] << 8) | ip[3];
}

IPAddress MY_HOME_LINK_Model::u32ToIp(uint32_t value) {
  return IPAddress((uint8_t)(value >> 24), (uint8_t)(value >> 16),
                   (uint8_t)(value >> 8), (uint8_t)value);
}

String MY_HOME_LINK_Model::uidToString(const uint8_t *value) {
  char out[18];
  snprintf(out, sizeof(out), "%02X:%02X:%02X:%02X:%02X:%02X",
           value[0], value[1], value[2], value[3], value[4], value[5]);
  return String(out);
}

bool MY_HOME_LINK_Model::parseUid(const String &value, uint8_t *out) {
  if (value.length() != 17) return false;
  for (uint8_t i = 0; i < 6; i++) {
    uint8_t offset = i * 3;
    char high_char = value[offset];
    char low_char = value[offset + 1];
    int8_t high = high_char >= '0' && high_char <= '9' ? high_char - '0'
                  : high_char >= 'A' && high_char <= 'F' ? high_char - 'A' + 10
                  : high_char >= 'a' && high_char <= 'f' ? high_char - 'a' + 10 : -1;
    int8_t low = low_char >= '0' && low_char <= '9' ? low_char - '0'
                 : low_char >= 'A' && low_char <= 'F' ? low_char - 'A' + 10
                 : low_char >= 'a' && low_char <= 'f' ? low_char - 'a' + 10 : -1;
    if (high < 0 || low < 0 || (i < 5 && value[offset + 2] != ':')) return false;
    out[i] = (uint8_t)((high << 4) | low);
  }
  return true;
}

void MY_HOME_LINK_Model::makeUid() {
  String mac = GetMacAddress();
  if (!parseUid(mac, uid)) {
    uint32_t chip = parseU32(getChipId());
    uid[0] = (uint8_t)(chip >> 24);
    uid[1] = (uint8_t)(chip >> 16);
    uid[2] = (uint8_t)(chip >> 8);
    uid[3] = (uint8_t)chip;
    uid[4] = 0;
    uid[5] = 1;
  }
}

uint32_t MY_HOME_LINK_Model::makeNodeId() {
  uint32_t hash = 2166136261UL;
  for (uint8_t i = 0; i < 6; i++) {
    hash ^= uid[i];
    hash *= 16777619UL;
  }
  return hash == 0 ? 1 : hash;
}

String MY_HOME_LINK_Model::roleName(uint8_t role) {
  if (role == LINK_ROLE_FLOOR) return "Floor controller";
  if (role == LINK_ROLE_BOILER_OWNER) return "Heating arbiter";
  if (role == LINK_ROLE_ROOM_SENSOR) return "Room sensor";
  return "Generic";
}

String MY_HOME_LINK_Model::transportName(uint8_t transport) {
  if (transport == LINK_TRANSPORT_UDP) return "udp";
  if (transport == LINK_TRANSPORT_MQTT) return "mqtt";
  return "none";
}

MY_HOME_LINK_Model::MY_HOME_LINK_Model()
    : node_id(0), boot_id(0), sequence(0), node_role(LINK_ROLE_GENERIC),
      udp_port(MY_HOME_LINK_PORT), state_interval(2), mqtt_interval(5),
      udp_failover_timeout(10), offline_timeout(20),
#ifdef DISABLE_MQTT
      mqtt_backup(false),
#else
      mqtt_backup(true),
#endif
      pairing_open(false), udp_started(false), publishing_remote(false),
      pairing_until(0), last_discovery(0), last_peer_discovery(0),
      last_local_ip(0, 0, 0, 0),
      status_message("Waiting for network") {
  name = "MY_HOME Link";
  url = "my_home_link";
  makeUid();
  node_id = makeNodeId();
  boot_id = node_id ^ micros();
#ifdef ESP32
  boot_id ^= esp_random();
#endif
  if (!boot_id) boot_id = 1;
  copyText(node_name, sizeof(node_name), config.name.length() ? config.name : String("MY_HOME"));
  configJson();
  load();
  seedDefaultChannels();
  for (uint8_t i = 0; i < MY_HOME_LINK_MAX_CHANNELS; i++)
    if (channels[i].used)
      subscribeChannel(channels[i]);
#if defined(MQTT_CLIENT) && defined(MY_HOME_LINK_MQTT_BACKUP)
  subscribeMqtt();
#endif
}

void MY_HOME_LINK_Model::configJson() {
  File source = FileFS.open(baseJson, "r");
  if (!source) {
    to_debug(3, "MY_HOME_LINK page missing", baseJson);
    return;
  }
  DynamicJsonDocument json(12288);
  if (deserializeJson(json, source)) return;
  source.close();
#ifdef DISABLE_MQTT
  JsonArray channel_type = json["types"]["channel"].as<JsonArray>();
  for (int i = (int)channel_type.size() - 1; i >= 0; i--) {
    String field = channel_type[i]["name"].as<String>();
    if (field == "bridge_address" || field == "command_address")
      channel_type.remove(i);
  }
  JsonArray page_data = json["data"].as<JsonArray>();
  for (JsonVariant section : page_data) {
    if (section["type"] != "form") continue;
    JsonArray form_data = section["data"].as<JsonArray>();
    for (int i = (int)form_data.size() - 1; i >= 0; i--) {
      if (form_data[i]["name"].as<String>() == "mqtt_backup")
        form_data.remove(i);
    }
  }
#endif
  json["title"] = name;
  json["url"] = "/" + url;
  File target = FileFS.open("/pages/" + url + ".json", "w");
  if (!target) return;
  serializeJson(json, target);
  target.close();
}

void MY_HOME_LINK_Model::resetRuntime() {
  for (uint8_t i = 0; i < MY_HOME_LINK_MAX_PEERS; i++) {
    peers[i].last_udp_seen = 0;
    peers[i].last_mqtt_seen = 0;
    peers[i].active_transport = LINK_TRANSPORT_NONE;
    peers[i].online = false;
    peers[i].degraded = false;
    peers[i].udp_recovery_count = 0;
  }
}

bool MY_HOME_LINK_Model::load() {
  if (loadPath("/config/" + url + ".bin"))
    return true;
  if (loadPath("/config/" + url + ".bak")) {
    status_message = "Link config restored from backup";
    return true;
  }
  return false;
}

bool MY_HOME_LINK_Model::loadPath(const String& path) {
  for (uint8_t i = 0; i < MY_HOME_LINK_MAX_PEERS; i++) peers[i] = MyHomeLinkPeer();
  for (uint8_t i = 0; i < MY_HOME_LINK_MAX_CHANNELS; i++) channels[i] = MyHomeLinkChannel();
  File file = FileFS.open(path, "r");
  if (!file) return false;
  MyHomeLinkStoredHeader header;
  if (file.read((uint8_t *)&header, sizeof(header)) != sizeof(header) ||
      header.magic != 0x4D484C43UL ||
      (header.version != 2 && header.version != 3 && header.version != 4 && header.version != 5) ||
      header.peer_count > MY_HOME_LINK_MAX_PEERS ||
      header.channel_count > MY_HOME_LINK_MAX_CHANNELS) {
    file.close();
    status_message = "Link config requires re-pairing";
    return false;
  }
  uint16_t stored_crc;
  if (file.read((uint8_t *)&stored_crc, sizeof(stored_crc)) != sizeof(stored_crc)) {
    file.close();
    return false;
  }
  uint16_t config_crc = crc16Update(0xFFFF, (const uint8_t *)&header, sizeof(header));
  copyText(node_name, sizeof(node_name), header.node_name);
  node_role = header.node_role <= LINK_ROLE_ROOM_SENSOR ? header.node_role : LINK_ROLE_GENERIC;
  mqtt_backup = header.mqtt_backup != 0;
#ifdef DISABLE_MQTT
  mqtt_backup = false;
#endif
  udp_port = constrain(header.udp_port, 1024, 65535);
  state_interval = constrain(header.state_interval, 1, 3600);
  mqtt_interval = constrain(header.mqtt_interval, 1, 3600);
  udp_failover_timeout = constrain(header.udp_failover_timeout, 3, 3600);
  offline_timeout = constrain(header.offline_timeout, udp_failover_timeout, 7200);

  for (uint8_t i = 0; i < header.peer_count; i++) {
    MyHomeLinkStoredPeer stored;
    if (file.read((uint8_t *)&stored, sizeof(stored)) != sizeof(stored)) {
      file.close();
      return false;
    }
    config_crc = crc16Update(config_crc, (const uint8_t *)&stored, sizeof(stored));
    MyHomeLinkPeer &peer = peers[i];
    peer.used = stored.node_id != 0 && stored.node_id != node_id;
    peer.node_id = stored.node_id;
    memcpy(peer.uid, stored.uid, sizeof(peer.uid));
    memcpy(peer.key, stored.key, sizeof(peer.key));
    copyText(peer.name, sizeof(peer.name), stored.name);
    peer.role = stored.role <= LINK_ROLE_ROOM_SENSOR ? stored.role : LINK_ROLE_GENERIC;
    peer.udp_enabled = (stored.flags & 1) != 0;
    peer.mqtt_enabled = (stored.flags & 2) != 0;
    peer.ip = ipToU32(IPAddress(stored.ip[0], stored.ip[1], stored.ip[2], stored.ip[3]));
  }
  for (uint8_t i = 0; i < header.channel_count; i++) {
    MyHomeLinkStoredChannel stored = {};
    if (header.version == 2) {
      MyHomeLinkStoredChannelV2 stored_v2;
      if (file.read((uint8_t *)&stored_v2, sizeof(stored_v2)) != sizeof(stored_v2)) {
        file.close();
        return false;
      }
      config_crc = crc16Update(config_crc, (const uint8_t *)&stored_v2, sizeof(stored_v2));
      stored.peer_id = stored_v2.peer_id;
      stored.channel_id = stored_v2.channel_id;
      stored.direction = stored_v2.direction;
      stored.value_type = stored_v2.value_type;
      copyText(stored.address, sizeof(stored.address), stored_v2.address);
    } else if (header.version == 3) {
      MyHomeLinkStoredChannelV3 stored_v3;
      if (file.read((uint8_t *)&stored_v3, sizeof(stored_v3)) != sizeof(stored_v3)) {
        file.close();
        return false;
      }
      config_crc = crc16Update(config_crc, (const uint8_t *)&stored_v3, sizeof(stored_v3));
      stored.peer_id = stored_v3.peer_id;
      stored.channel_id = stored_v3.channel_id;
      stored.direction = stored_v3.direction;
      stored.value_type = stored_v3.value_type;
      copyText(stored.address, sizeof(stored.address), stored_v3.address);
      copyText(stored.bridge_address, sizeof(stored.bridge_address), stored_v3.bridge_address);
    } else if (header.version == 4) {
      MyHomeLinkStoredChannelV4 stored_v4;
      if (file.read((uint8_t *)&stored_v4, sizeof(stored_v4)) != sizeof(stored_v4)) {
        file.close();
        return false;
      }
      config_crc = crc16Update(config_crc, (const uint8_t *)&stored_v4, sizeof(stored_v4));
      stored.peer_id = stored_v4.peer_id;
      stored.channel_id = stored_v4.channel_id;
      stored.direction = stored_v4.direction;
      stored.value_type = stored_v4.value_type;
      copyText(stored.address, sizeof(stored.address), stored_v4.address);
      copyText(stored.bridge_address, sizeof(stored.bridge_address), stored_v4.bridge_address);
    } else {
      if (file.read((uint8_t *)&stored, sizeof(stored)) != sizeof(stored)) {
        file.close();
        return false;
      }
      config_crc = crc16Update(config_crc, (const uint8_t *)&stored, sizeof(stored));
    }
    MyHomeLinkChannel &channel = channels[i];
    bool address_ok = stored.address[0] == 'l' || stored.address[0] == 'm';
    bool bridge_ok = stored.bridge_address[0] == 0 || stored.bridge_address[0] == 'm';
    bool command_ok = stored.command_address[0] == 0 || stored.command_address[0] == 'm';
#if MY_HOME_LINK_MQTT_ONLY_CHANNELS
    bool peer_ok = stored.peer_id == 0 || findPeer(stored.peer_id);
#else
    bool peer_ok = stored.peer_id != 0 && findPeer(stored.peer_id);
    bridge_ok = stored.bridge_address[0] == 0;
    command_ok = stored.command_address[0] == 0;
#endif
    channel.used = peer_ok && stored.channel_id > 0 && stored.direction <= 2 &&
                   stored.value_type <= LINK_VALUE_BOOL && address_ok && bridge_ok && command_ok;
    if (channel.used && stored.direction == 2)
      channel.used = stored.peer_id == 0 && stored.address[0] == 'l' &&
                     stored.bridge_address[0] == 'm' && stored.command_address[0] == 'm';
    channel.peer_id = stored.peer_id;
    channel.channel_id = stored.channel_id;
    channel.direction = stored.direction;
    channel.value_type = stored.value_type;
    copyText(channel.address, sizeof(channel.address), stored.address);
#if MY_HOME_LINK_MQTT_ONLY_CHANNELS
    copyText(channel.bridge_address, sizeof(channel.bridge_address), stored.bridge_address);
    copyText(channel.command_address, sizeof(channel.command_address), stored.command_address);
#endif
  }
  file.close();
  if (config_crc != stored_crc) {
    for (uint8_t i = 0; i < MY_HOME_LINK_MAX_PEERS; i++) peers[i] = MyHomeLinkPeer();
    for (uint8_t i = 0; i < MY_HOME_LINK_MAX_CHANNELS; i++) channels[i] = MyHomeLinkChannel();
    status_message = "Link config CRC error";
    return false;
  }
  for (uint8_t i = 0; i < MY_HOME_LINK_MAX_PEERS; i++) {
    if (!peers[i].used) continue;
    if (!hasKey(peers[i].key) || !stateFits(peers[i].node_id, 0) ||
        !stateFits(peers[i].node_id, 1)) {
      status_message = "Link config requires re-pairing";
      for (uint8_t j = 0; j < MY_HOME_LINK_MAX_PEERS; j++) peers[j] = MyHomeLinkPeer();
      for (uint8_t j = 0; j < MY_HOME_LINK_MAX_CHANNELS; j++) channels[j] = MyHomeLinkChannel();
      return false;
    }
  }
  resetRuntime();
  return true;
}

bool MY_HOME_LINK_Model::save() {
  MyHomeLinkStoredHeader header = {};
  header.magic = 0x4D484C43UL;
  header.version = 5;
  header.node_role = node_role;
  header.mqtt_backup = mqtt_backup ? 1 : 0;
  header.udp_port = udp_port;
  header.state_interval = state_interval;
  header.mqtt_interval = mqtt_interval;
  header.udp_failover_timeout = udp_failover_timeout;
  header.offline_timeout = offline_timeout;
  copyText(header.node_name, sizeof(header.node_name), node_name);
  for (uint8_t i = 0; i < MY_HOME_LINK_MAX_PEERS; i++) if (peers[i].used) header.peer_count++;
  for (uint8_t i = 0; i < MY_HOME_LINK_MAX_CHANNELS; i++) if (channels[i].used) header.channel_count++;

  uint16_t config_crc = crc16Update(0xFFFF, (const uint8_t *)&header, sizeof(header));
  for (uint8_t i = 0; i < MY_HOME_LINK_MAX_PEERS; i++) {
    if (!peers[i].used) continue;
    MyHomeLinkStoredPeer stored = {};
    stored.node_id = peers[i].node_id;
    memcpy(stored.uid, peers[i].uid, sizeof(stored.uid));
    memcpy(stored.key, peers[i].key, sizeof(stored.key));
    copyText(stored.name, sizeof(stored.name), peers[i].name);
    stored.role = peers[i].role;
    stored.flags = (peers[i].udp_enabled ? 1 : 0) | (peers[i].mqtt_enabled ? 2 : 0);
    IPAddress peer_ip = u32ToIp(peers[i].ip);
    for (uint8_t j = 0; j < 4; j++) stored.ip[j] = peer_ip[j];
    config_crc = crc16Update(config_crc, (const uint8_t *)&stored, sizeof(stored));
  }
  for (uint8_t i = 0; i < MY_HOME_LINK_MAX_CHANNELS; i++) {
    if (!channels[i].used) continue;
    MyHomeLinkStoredChannel stored = {};
    stored.peer_id = channels[i].peer_id;
    stored.channel_id = channels[i].channel_id;
    stored.direction = channels[i].direction;
    stored.value_type = channels[i].value_type;
    copyText(stored.address, sizeof(stored.address), channels[i].address);
#if MY_HOME_LINK_MQTT_ONLY_CHANNELS
    copyText(stored.bridge_address, sizeof(stored.bridge_address), channels[i].bridge_address);
    copyText(stored.command_address, sizeof(stored.command_address), channels[i].command_address);
#endif
    config_crc = crc16Update(config_crc, (const uint8_t *)&stored, sizeof(stored));
  }

  String path = "/config/" + url + ".bin";
  String temporary = "/config/" + url + ".tmp";
  String backup = "/config/" + url + ".bak";
  FileFS.remove(temporary);
  File file = FileFS.open(temporary, "w");
  if (!file) return false;
  if (file.write((const uint8_t *)&header, sizeof(header)) != sizeof(header) ||
      file.write((const uint8_t *)&config_crc, sizeof(config_crc)) != sizeof(config_crc)) {
    file.close();
    FileFS.remove(temporary);
    return false;
  }
  for (uint8_t i = 0; i < MY_HOME_LINK_MAX_PEERS; i++) {
    if (!peers[i].used) continue;
    MyHomeLinkStoredPeer stored = {};
    stored.node_id = peers[i].node_id;
    memcpy(stored.uid, peers[i].uid, sizeof(stored.uid));
    memcpy(stored.key, peers[i].key, sizeof(stored.key));
    copyText(stored.name, sizeof(stored.name), peers[i].name);
    stored.role = peers[i].role;
    stored.flags = (peers[i].udp_enabled ? 1 : 0) | (peers[i].mqtt_enabled ? 2 : 0);
    IPAddress peer_ip = u32ToIp(peers[i].ip);
    for (uint8_t j = 0; j < 4; j++) stored.ip[j] = peer_ip[j];
    if (file.write((const uint8_t *)&stored, sizeof(stored)) != sizeof(stored)) {
      file.close();
      FileFS.remove(temporary);
      return false;
    }
  }
  for (uint8_t i = 0; i < MY_HOME_LINK_MAX_CHANNELS; i++) {
    if (!channels[i].used) continue;
    MyHomeLinkStoredChannel stored = {};
    stored.peer_id = channels[i].peer_id;
    stored.channel_id = channels[i].channel_id;
    stored.direction = channels[i].direction;
    stored.value_type = channels[i].value_type;
    copyText(stored.address, sizeof(stored.address), channels[i].address);
#if MY_HOME_LINK_MQTT_ONLY_CHANNELS
    copyText(stored.bridge_address, sizeof(stored.bridge_address), channels[i].bridge_address);
    copyText(stored.command_address, sizeof(stored.command_address), channels[i].command_address);
#endif
    if (file.write((const uint8_t *)&stored, sizeof(stored)) != sizeof(stored)) {
      file.close();
      FileFS.remove(temporary);
      return false;
    }
  }
  file.flush();
  file.close();
  FileFS.remove(backup);
  if (FileFS.exists(path) && !FileFS.rename(path, backup)) {
    FileFS.remove(temporary);
    return false;
  }
  if (!FileFS.rename(temporary, path)) {
    if (FileFS.exists(backup)) FileFS.rename(backup, path);
    FileFS.remove(temporary);
    return false;
  }
  return true;
}

IPAddress MY_HOME_LINK_Model::localIp() {
#if defined(ESP32) && defined(ETH_PHY_TYPE)
  if (ethIsConnected) return ETH.localIP();
#endif
#ifdef ETHERNET_ONLY
  return IPAddress(0, 0, 0, 0);
#else
  return WiFi.localIP();
#endif
}

void MY_HOME_LINK_Model::ensureUdp() {
  if (!networkManager_connected) {
    if (udp_started) {
      udp.stop();
      udp_started = false;
    }
    return;
  }
  IPAddress current = localIp();
  if (udp_started && current == last_local_ip) return;
  if (udp_started) udp.stop();
  udp_started = udp.begin(udp_port) == 1;
  last_local_ip = current;
  status_message = udp_started ? "UDP active" : "UDP start failed";
}

size_t MY_HOME_LINK_Model::buildFrame(uint8_t type, uint32_t receiver, uint16_t schema,
                                      const uint8_t *payload, size_t payload_length, uint8_t *out,
                                      const uint8_t *mac_key) {
  size_t mac_length = mac_key ? MAC_SIZE : 0;
  if (payload_length + HEADER_SIZE + mac_length > MY_HOME_LINK_PACKET_SIZE) return 0;
  putU16(out, 0, MAGIC);
  out[2] = PROTOCOL_VERSION;
  out[3] = type;
  putU32(out, 4, node_id);
  putU32(out, 8, receiver);
  putU16(out, 12, schema);
  putU32(out, 14, boot_id);
  putU32(out, 18, ++sequence);
  putU16(out, 22, payload_length);
  putU16(out, 24, 0);
  if (payload_length > 0) memcpy(out + HEADER_SIZE, payload, payload_length);
  size_t length = HEADER_SIZE + payload_length;
  if (mac_key) {
    uint64_t mac = sipHashFrame(out, length, mac_key);
    for (uint8_t i = 0; i < MAC_SIZE; i++) out[length + i] = (uint8_t)(mac >> (56 - 8 * i));
    length += MAC_SIZE;
  }
  putU16(out, 24, crc16(out, length, true));
  return length;
}

bool MY_HOME_LINK_Model::decodeHeader(const uint8_t *data, size_t length, uint8_t &type,
                                      uint32_t &sender, uint32_t &receiver, uint16_t &schema,
                                      uint32_t &frame_boot, uint32_t &frame_sequence,
                                      uint16_t &payload_length) {
  if (length < HEADER_SIZE || length > MY_HOME_LINK_PACKET_SIZE) return false;
  if (getU16(data, 0) != MAGIC || data[2] != PROTOCOL_VERSION) return false;
  type = data[3];
  payload_length = getU16(data, 22);
  size_t expected_length = (size_t)payload_length + HEADER_SIZE +
                           (type == LINK_PACKET_STATE ? MAC_SIZE : 0);
  if (expected_length != length) return false;
  if (getU16(data, 24) != crc16(data, length, true)) return false;
  sender = getU32(data, 4);
  receiver = getU32(data, 8);
  schema = getU16(data, 12);
  frame_boot = getU32(data, 14);
  frame_sequence = getU32(data, 18);
  return sender != 0 && sender != node_id;
}

void MY_HOME_LINK_Model::sendUdp(const IPAddress &ip, const uint8_t *data, size_t length) {
  if (!udp_started || ip == IPAddress(0, 0, 0, 0) || length == 0) return;
  if (!udp.beginPacket(ip, udp_port)) return;
  udp.write(data, length);
  udp.endPacket();
}

void MY_HOME_LINK_Model::sendDiscovery(uint8_t type, const IPAddress &ip, uint32_t receiver) {
  uint8_t payload[32];
  memcpy(payload, uid, 6);
  payload[6] = node_role;
  uint8_t name_length = min((size_t)23, strlen(node_name));
  payload[7] = name_length;
  memcpy(payload + 8, node_name, name_length);
  size_t length = buildFrame(type, receiver, 0, payload, 8 + name_length, packet);
  sendUdp(ip, packet, length);
}

void MY_HOME_LINK_Model::sendPairRequest(MyHomeLinkPeer &peer) {
  uint8_t payload[38];
  memcpy(payload, uid, 6);
  payload[6] = node_role;
  uint8_t name_length = min((size_t)14, strlen(node_name));
  payload[7] = name_length;
  memcpy(payload + 8, node_name, name_length);
  memcpy(payload + 8 + name_length, peer.key, sizeof(peer.key));
  size_t length = buildFrame(LINK_PACKET_PAIR_REQUEST, peer.node_id, 0, payload,
                             8 + name_length + sizeof(peer.key), packet);
  sendUdp(u32ToIp(peer.ip), packet, length);
}

MyHomeLinkPeer *MY_HOME_LINK_Model::findPeer(uint32_t id) {
  for (uint8_t i = 0; i < MY_HOME_LINK_MAX_PEERS; i++) {
    if (peers[i].used && peers[i].node_id == id) return &peers[i];
  }
  return nullptr;
}

MyHomeLinkPeer *MY_HOME_LINK_Model::addPeer(uint32_t id, const uint8_t *peer_uid,
                                            const char *peer_name, uint8_t role,
                                            const IPAddress &ip) {
  MyHomeLinkPeer *existing = findPeer(id);
  if (existing) {
    existing->ip = ipToU32(ip);
    copyText(existing->name, sizeof(existing->name), peer_name);
    memcpy(existing->uid, peer_uid, 6);
    existing->role = role;
    return existing;
  }
  for (uint8_t i = 0; i < MY_HOME_LINK_MAX_PEERS; i++) {
    if (peers[i].used) continue;
    peers[i] = MyHomeLinkPeer();
    peers[i].used = true;
    peers[i].node_id = id;
    peers[i].ip = ipToU32(ip);
    peers[i].role = role;
    memcpy(peers[i].uid, peer_uid, 6);
    copyText(peers[i].name, sizeof(peers[i].name), peer_name);
    return &peers[i];
  }
  return nullptr;
}

void MY_HOME_LINK_Model::removePeer(uint32_t id) {
  for (uint8_t i = 0; i < MY_HOME_LINK_MAX_CHANNELS; i++) {
    if (channels[i].used && channels[i].peer_id == id) channels[i] = MyHomeLinkChannel();
  }
  MyHomeLinkPeer *peer = findPeer(id);
  if (peer) *peer = MyHomeLinkPeer();
}

MyHomeLinkDiscovered *MY_HOME_LINK_Model::findDiscovered(uint32_t id) {
  for (uint8_t i = 0; i < MY_HOME_LINK_MAX_DISCOVERED; i++) {
    if (discovered[i].used && discovered[i].node_id == id) return &discovered[i];
  }
  return nullptr;
}

void MY_HOME_LINK_Model::rememberDiscovered(uint32_t id, const uint8_t *peer_uid,
                                            const char *peer_name, uint8_t role,
                                            const IPAddress &ip) {
  MyHomeLinkDiscovered *item = findDiscovered(id);
  if (!item) {
    for (uint8_t i = 0; i < MY_HOME_LINK_MAX_DISCOVERED; i++) {
      if (!discovered[i].used) {
        item = &discovered[i];
        *item = MyHomeLinkDiscovered();
        item->used = true;
        item->node_id = id;
        break;
      }
    }
  }
  if (!item) return;
  memcpy(item->uid, peer_uid, 6);
  copyText(item->name, sizeof(item->name), peer_name);
  item->role = role;
  item->ip = ip;
  item->last_seen = millis();
}

bool MY_HOME_LINK_Model::pairDiscovered(uint32_t id) {
  MyHomeLinkDiscovered *item = findDiscovered(id);
  if (!item) return false;
  MyHomeLinkPeer *peer = addPeer(item->node_id, item->uid, item->name, item->role, item->ip);
  if (!peer) return false;
  makePairKey(peer->key);
  save();
  sendPairRequest(*peer);
  status_message = "Pair request sent";
  return true;
}

void MY_HOME_LINK_Model::handleIdentity(uint8_t type, uint32_t sender, const uint8_t *payload,
                                        size_t payload_length, const IPAddress &remote_ip) {
  if (payload_length < 8) return;
  uint8_t name_length = payload[7];
  if (name_length > 23 || 8 + name_length > payload_length) return;
  char remote_name[24];
  memcpy(remote_name, payload + 8, name_length);
  remote_name[name_length] = 0;
  uint8_t role = payload[6] <= LINK_ROLE_ROOM_SENSOR ? payload[6] : LINK_ROLE_GENERIC;

  if (type == LINK_PACKET_DISCOVER || type == LINK_PACKET_DISCOVER_REPLY) {
    if (pairing_open) rememberDiscovered(sender, payload, remote_name, role, remote_ip);
    MyHomeLinkPeer *peer = findPeer(sender);
    if (peer && memcmp(peer->uid, payload, sizeof(peer->uid)) != 0) return;
    if (peer) peer->ip = ipToU32(remote_ip);
    if (type == LINK_PACKET_DISCOVER && (pairing_open || peer)) {
      sendDiscovery(LINK_PACKET_DISCOVER_REPLY, remote_ip, sender);
    }
    return;
  }

  if (type == LINK_PACKET_PAIR_REQUEST) {
    if (!pairing_open) return;
    if (payload_length != (size_t)8 + name_length + 16) return;
    MyHomeLinkPeer *existing = findPeer(sender);
    if (existing && memcmp(existing->uid, payload, sizeof(existing->uid)) != 0) return;
    MyHomeLinkPeer *peer = addPeer(sender, payload, remote_name, role, remote_ip);
    if (!peer) return;
    memcpy(peer->key, payload + 8 + name_length, sizeof(peer->key));
    save();
    sendDiscovery(LINK_PACKET_PAIR_ACK, remote_ip, sender);
    status_message = "Device paired";
    return;
  }

  if (type == LINK_PACKET_PAIR_ACK) {
    MyHomeLinkPeer *peer = findPeer(sender);
    if (!peer) return;
    if (memcmp(peer->uid, payload, sizeof(peer->uid)) != 0) return;
    peer->ip = ipToU32(remote_ip);
    memcpy(peer->uid, payload, 6);
    copyText(peer->name, sizeof(peer->name), remote_name);
    peer->role = role;
    save();
    status_message = "Pair completed";
  }
}

MyHomeLinkChannel *MY_HOME_LINK_Model::findChannel(uint32_t peer_id, uint8_t channel_id,
                                                   uint8_t direction) {
  for (uint8_t i = 0; i < MY_HOME_LINK_MAX_CHANNELS; i++) {
    if (channels[i].used && channels[i].peer_id == peer_id &&
        channels[i].channel_id == channel_id && channels[i].direction == direction) return &channels[i];
  }
  return nullptr;
}

bool MY_HOME_LINK_Model::parseChannelValue(uint8_t value_type, const String &text,
                                           int32_t &value) {
  if (value_type == LINK_VALUE_BOOL) {
    String normalized = text;
    normalized.trim();
    normalized.toLowerCase();
    value = (StringToInt(normalized) != 0 || normalized == "on" ||
             normalized == "true" || normalized == "heat") ? 1 : 0;
    return true;
  }
  if (value_type == LINK_VALUE_CENTI) {
    float parsed = StringToFloat(text);
    if (!isfinite(parsed) || parsed < -327.68f || parsed > 327.67f) return false;
    value = (int32_t)roundf(parsed * 100.0f);
    return true;
  }
  if (value_type == LINK_VALUE_INT32) {
    char *end = nullptr;
    long parsed = strtol(text.c_str(), &end, 10);
    if (!end || end == text.c_str() || *end != 0) return false;
    value = (int32_t)parsed;
    return true;
  }
  return false;
}

String MY_HOME_LINK_Model::formatChannelValue(uint8_t value_type, int32_t value) {
  if (value_type == LINK_VALUE_BOOL) return value ? "255" : "0";
  if (value_type == LINK_VALUE_CENTI) return String((float)value / 100.0f, 2);
  return String(value);
}

String MY_HOME_LINK_Model::formatMqttValue(uint8_t value_type, int32_t value) {
  if (value_type == LINK_VALUE_BOOL) return value ? "1" : "0";
  return formatChannelValue(value_type, value);
}

uint16_t MY_HOME_LINK_Model::channelSchema(uint32_t peer_id, uint8_t direction) {
  uint16_t schema = 0xFFFF;
  for (uint8_t i = 0; i < MY_HOME_LINK_MAX_CHANNELS; i++) {
    MyHomeLinkChannel &channel = channels[i];
    if (!channel.used || channel.peer_id != peer_id || channel.direction != direction) continue;
    uint8_t item[2] = {channel.channel_id, channel.value_type};
    schema ^= crc16Update(0xFFFF, item, sizeof(item));
  }
  return schema;
}

bool MY_HOME_LINK_Model::stateFits(uint32_t peer_id, uint8_t direction) {
#if MY_HOME_LINK_MQTT_ONLY_CHANNELS
  if (peer_id == 0) return true;
#endif
  size_t length = HEADER_SIZE + MAC_SIZE + 1;
  for (uint8_t i = 0; i < MY_HOME_LINK_MAX_CHANNELS; i++) {
    MyHomeLinkChannel &channel = channels[i];
    if (!channel.used || channel.peer_id != peer_id || channel.direction != direction) continue;
    length += 3;
    length += channel.value_type == LINK_VALUE_BOOL ? 1 :
              channel.value_type == LINK_VALUE_CENTI ? 2 : 4;
  }
  return length <= MY_HOME_LINK_PACKET_SIZE;
}

bool MY_HOME_LINK_Model::hasAnyChannel() {
  for (uint8_t i = 0; i < MY_HOME_LINK_MAX_CHANNELS; i++)
    if (channels[i].used) return true;
  return false;
}

bool MY_HOME_LINK_Model::hasOppositeLocalChannel(const MyHomeLinkChannel &channel) {
  if (channel.used && channel.direction == 2) return true;
  if (!channel.used || channel.address[0] != 'l') return false;
  for (uint8_t i = 0; i < MY_HOME_LINK_MAX_CHANNELS; i++) {
    const MyHomeLinkChannel &other = channels[i];
    if (!other.used || other.peer_id != channel.peer_id ||
        other.direction == channel.direction ||
        other.value_type != channel.value_type ||
        strcmp(other.address, channel.address) != 0)
      continue;
#if MY_HOME_LINK_MQTT_ONLY_CHANNELS
    if (channel.peer_id == 0 && (channel.bridge_address[0] == 0 || other.bridge_address[0] == 0))
      continue;
#endif
    return true;
  }
  return false;
}

bool MY_HOME_LINK_Model::hasLegacyBoilerChannels() {
  bool enable_state = false, enable_cmd = false, temp_state = false, temp_cmd = false;
  uint8_t count = 0;
  for (uint8_t i = 0; i < MY_HOME_LINK_MAX_CHANNELS; i++) {
    MyHomeLinkChannel &c = channels[i];
    if (!c.used) continue;
    count++;
    if (c.peer_id != 0) return false;
    if (c.direction == 0 && c.value_type == LINK_VALUE_BOOL &&
        strcmp(c.address, "lBOILER_TRANSPORT.state_enable") == 0) enable_state = true;
    else if (c.direction == 1 && c.value_type == LINK_VALUE_BOOL &&
             strcmp(c.address, "lBOILER_TRANSPORT.cmd_enable") == 0) enable_cmd = true;
    else if (c.direction == 0 && c.value_type == LINK_VALUE_CENTI &&
             strcmp(c.address, "lBOILER_TRANSPORT.state_temperature") == 0) temp_state = true;
    else if (c.direction == 1 && c.value_type == LINK_VALUE_CENTI &&
             strcmp(c.address, "lBOILER_TRANSPORT.cmd_temperature") == 0) temp_cmd = true;
    else return false;
  }
  return count == 4 && enable_state && enable_cmd && temp_state && temp_cmd;
}

bool MY_HOME_LINK_Model::hasLocalMqttAddress(const char *address) {
  if (!address) return false;
  for (uint8_t i = 0; i < MY_HOME_LINK_MAX_CHANNELS; i++) {
    MyHomeLinkChannel &channel = channels[i];
    if (channel.used && channel.peer_id == 0 && channel.direction == 2 &&
        strcmp(channel.address, address) == 0)
      return true;
  }
  return false;
}

void MY_HOME_LINK_Model::clearChannels() {
  for (uint8_t i = 0; i < MY_HOME_LINK_MAX_CHANNELS; i++) channels[i] = MyHomeLinkChannel();
}

bool MY_HOME_LINK_Model::addLocalMqttChannel(uint8_t channel_id, uint8_t direction,
                                             uint8_t value_type, const char *local_address,
                                             const char *mqtt_address,
                                             const char *command_address) {
#if MY_HOME_LINK_MQTT_ONLY_CHANNELS
  if (!local_address || !mqtt_address) return false;
  String local = local_address;
  String mqtt = mqtt_address;
  String command = command_address ? String(command_address) : String();
  if (!local.startsWith("l") || !mqtt.startsWith("m") ||
      local.length() >= sizeof(channels[0].address) ||
      mqtt.length() >= sizeof(channels[0].bridge_address) ||
      command.length() >= sizeof(channels[0].command_address))
    return false;
  if (direction == 2 && !command.startsWith("m"))
    return false;
  for (uint8_t i = 0; i < MY_HOME_LINK_MAX_CHANNELS; i++) {
    if (channels[i].used) continue;
    channels[i].used = true;
    channels[i].peer_id = 0;
    channels[i].channel_id = channel_id;
    channels[i].direction = direction;
    channels[i].value_type = value_type;
    copyText(channels[i].address, sizeof(channels[i].address), local);
    copyText(channels[i].bridge_address, sizeof(channels[i].bridge_address), mqtt);
    copyText(channels[i].command_address, sizeof(channels[i].command_address), command);
    return true;
  }
#endif
  return false;
}

void MY_HOME_LINK_Model::seedDefaultChannels() {
#if defined(MY_HOME_LINK_SEED_HA_BOILER_CHANNELS) && MY_HOME_LINK_MQTT_ONLY_CHANNELS
  if (node_role != LINK_ROLE_BOILER_OWNER) return;
  if (hasLegacyBoilerChannels()) clearChannels();
  bool added = false;
#if defined(MY_HOME_LINK_HA_BOILER_ENABLE_STATE_TOPIC) && defined(MY_HOME_LINK_HA_BOILER_ENABLE_CMD_TOPIC)
  if (!hasLocalMqttAddress("lBOILER_TRANSPORT.enable"))
    added |= addLocalMqttChannel(1, 2, LINK_VALUE_BOOL,
                                 "lBOILER_TRANSPORT.enable",
                                 MY_HOME_LINK_HA_BOILER_ENABLE_STATE_TOPIC,
                                 MY_HOME_LINK_HA_BOILER_ENABLE_CMD_TOPIC);
#endif
#if defined(MY_HOME_LINK_HA_BOILER_TEMP_STATE_TOPIC) && defined(MY_HOME_LINK_HA_BOILER_TEMP_CMD_TOPIC)
  if (!hasLocalMqttAddress("lBOILER_TRANSPORT.temperature"))
    added |= addLocalMqttChannel(2, 2, LINK_VALUE_CENTI,
                                 "lBOILER_TRANSPORT.temperature",
                                 MY_HOME_LINK_HA_BOILER_TEMP_STATE_TOPIC,
                                 MY_HOME_LINK_HA_BOILER_TEMP_CMD_TOPIC);
#endif
  if (added) {
    status_message = "Default HA boiler channels loaded";
    save();
  }
#endif
}

size_t MY_HOME_LINK_Model::buildStatePayload(uint32_t peer_id, uint8_t *out, size_t max_length) {
  if (max_length < 1) return 0;
  size_t offset = 1;
  uint8_t count = 0;
  for (uint8_t i = 0; i < MY_HOME_LINK_MAX_CHANNELS; i++) {
    MyHomeLinkChannel *channel = &channels[i];
    if (!channel->used || channel->peer_id != peer_id || channel->direction != 1) continue;
    if (!channel->has_value || offset + 3 > max_length) continue;
    out[offset++] = channel->channel_id;
    out[offset++] = channel->value_type;
    out[offset++] = channel->quality;

    if (channel->value_type == LINK_VALUE_BOOL) {
      if (offset + 1 > max_length) return 0;
      out[offset++] = channel->value ? 1 : 0;
    } else if (channel->value_type == LINK_VALUE_CENTI) {
      if (offset + 2 > max_length) return 0;
      putU16(out, offset, (uint16_t)(int16_t)channel->value);
      offset += 2;
    } else {
      if (offset + 4 > max_length) return 0;
      putU32(out, offset, (uint32_t)channel->value);
      offset += 4;
    }
    count++;
  }
  out[0] = count;
  return offset;
}

bool MY_HOME_LINK_Model::validateStatePayload(uint32_t peer_id, const uint8_t *payload,
                                              size_t payload_length) {
  if (payload_length < 1) return false;
  size_t offset = 1;
  uint8_t count = payload[0];
  for (uint8_t i = 0; i < count; i++) {
    if (offset + 3 > payload_length) return false;
    uint8_t channel_id = payload[offset++];
    uint8_t value_type = payload[offset++];
    uint8_t quality = payload[offset++];
    if (quality > 1) return false;
    MyHomeLinkChannel *channel = findChannel(peer_id, channel_id, 0);
    if (!channel || channel->value_type != value_type) return false;
    if (value_type == LINK_VALUE_BOOL) {
      if (offset + 1 > payload_length || payload[offset] > 1) return false;
      offset++;
    } else if (value_type == LINK_VALUE_CENTI) {
      if (offset + 2 > payload_length) return false;
      offset += 2;
    } else if (value_type == LINK_VALUE_INT32) {
      if (offset + 4 > payload_length) return false;
      offset += 4;
    } else {
      return false;
    }
  }
  return offset == payload_length;
}

void MY_HOME_LINK_Model::applyStatePayload(uint32_t peer_id, const uint8_t *payload,
                                           size_t payload_length) {
  size_t offset = 1;
  uint8_t count = payload[0];
  for (uint8_t i = 0; i < count && offset < payload_length; i++) {
    uint8_t channel_id = payload[offset++];
    uint8_t value_type = payload[offset++];
    uint8_t quality = payload[offset++];
    MyHomeLinkChannel *channel = findChannel(peer_id, channel_id, 0);
    if (!channel) return;
    int32_t value;
    if (value_type == LINK_VALUE_BOOL) {
      value = payload[offset++] ? 1 : 0;
    } else if (value_type == LINK_VALUE_CENTI) {
      value = (int16_t)getU16(payload, offset);
      offset += 2;
    } else {
      value = (int32_t)getU32(payload, offset);
      offset += 4;
    }
    const uint32_t now = millis();
    const bool first_value = channel->last_update == 0;
    channel->last_update = now;
    bool quality_changed = channel->quality != quality;
    channel->quality = quality;
    String address = String(channel->address);
    if (isBoilerOwner() &&
        (address.startsWith("lBOILER_TRANSPORT.") ||
         address.startsWith("lboiler_ctrl.") ||
         address.startsWith("eboiler_ctrl.") ||
         address == "lfloor_heating.summer_command")) {
      channel->has_value = false;
      continue;
    }
    if (quality_changed && address.startsWith("l") && address.length() > 1)
      ModelSetLocalStart(address.substring(1) + ".quality", quality ? "255" : "0");
    if (!quality) {
      channel->has_value = false;
      continue;
    }
    const bool same_value = channel->has_value && value == channel->value &&
                            !quality_changed && !first_value;
    // Keep consumers such as BOILER_CTRL fresh without generating a WS
    // update for an unchanged remote value.  A periodic local dispatch is
    // enough to refresh their stale timers and avoids the old 120 s timeout.
    if (same_value && (uint32_t)(now - channel->last_dispatch) < 30000UL) continue;
    channel->value = value;
    channel->has_value = true;
    channel->last_dispatch = now;
    String formatted = formatChannelValue(value_type, value);
    publishing_remote = true;
    if (address.startsWith("l") && address.length() > 1)
      if (same_value)
        ModelRefreshLocalStart(address.substring(1), formatted);
      else
        ModelSetLocalStart(address.substring(1), formatted);
    else if (address.startsWith("m") && address.length() > 1)
      pub_value_t(address, formatMqttValue(value_type, value));
    if (channel->bridge_address[0] == 'm')
      pub_value_t(String(channel->bridge_address), formatMqttValue(value_type, value));
    publishing_remote = false;
  }
}

bool MY_HOME_LINK_Model::acceptSequence(uint32_t frame_boot, uint32_t frame_sequence,
                                        uint32_t &current_boot, uint32_t &previous_boot,
                                        uint32_t &current_sequence) {
  if (!frame_boot || !frame_sequence) return false;
  if (!current_boot) {
    current_boot = frame_boot;
    current_sequence = frame_sequence;
    return true;
  }
  if (frame_boot == current_boot) {
    if ((int32_t)(frame_sequence - current_sequence) <= 0) return false;
    current_sequence = frame_sequence;
    return true;
  }
  if (frame_boot == previous_boot) return false;
  previous_boot = current_boot;
  current_boot = frame_boot;
  current_sequence = frame_sequence;
  return true;
}

bool MY_HOME_LINK_Model::isNewApplied(MyHomeLinkPeer &peer, uint32_t frame_boot,
                                      uint32_t frame_sequence) {
  if (!peer.last_applied_boot) {
    peer.last_applied_boot = frame_boot;
    peer.last_applied_sequence = frame_sequence;
    return true;
  }
  if (frame_boot == peer.last_applied_boot) {
    if ((int32_t)(frame_sequence - peer.last_applied_sequence) <= 0) return false;
    peer.last_applied_sequence = frame_sequence;
    return true;
  }
  if (frame_boot == peer.previous_applied_boot) return false;
  peer.previous_applied_boot = peer.last_applied_boot;
  peer.last_applied_boot = frame_boot;
  peer.last_applied_sequence = frame_sequence;
  return true;
}

void MY_HOME_LINK_Model::invalidatePeerChannels(uint32_t peer_id) {
  for (uint8_t i = 0; i < MY_HOME_LINK_MAX_CHANNELS; i++) {
    MyHomeLinkChannel &channel = channels[i];
    if (!channel.used || channel.direction != 0 || channel.peer_id != peer_id) continue;
    bool changed = channel.quality != 0 || channel.has_value;
    channel.quality = 0;
    channel.has_value = false;
    if (!changed || channel.address[0] != 'l' || channel.address[1] == 0) continue;
    ModelSetLocalStart(String(channel.address + 1) + ".quality", "0");
  }
}

void MY_HOME_LINK_Model::handleState(MyHomeLinkPeer &peer, const uint8_t *frame,
                                     size_t frame_length, const uint8_t *payload,
                                     size_t payload_length, uint16_t schema,
                                     uint32_t frame_boot, uint32_t frame_sequence,
                                     uint8_t transport) {
  if (schema != channelSchema(peer.node_id, 0) ||
      !validateStatePayload(peer.node_id, payload, payload_length)) {
    peer.compatible = false;
    return;
  }
  peer.compatible = true;
  uint32_t now = millis();
  bool sequence_ok;
  if (transport == LINK_TRANSPORT_UDP) {
    sequence_ok = acceptSequence(frame_boot, frame_sequence, peer.last_udp_boot,
                                 peer.previous_udp_boot, peer.last_udp_sequence);
    if (!sequence_ok) return;
    peer.last_udp_seen = now;
  } else {
    sequence_ok = acceptSequence(frame_boot, frame_sequence, peer.last_mqtt_boot,
                                 peer.previous_mqtt_boot, peer.last_mqtt_sequence);
    if (!sequence_ok) return;
    peer.last_mqtt_seen = now;
  }

  bool apply = false;
  if (transport == LINK_TRANSPORT_UDP) {
    if (peer.active_transport == LINK_TRANSPORT_MQTT) {
      if (peer.udp_recovery_count < 3) peer.udp_recovery_count++;
      if (peer.udp_recovery_count >= 3) {
        peer.active_transport = LINK_TRANSPORT_UDP;
        peer.failover_count++;
        apply = true;
      }
    } else {
      peer.active_transport = LINK_TRANSPORT_UDP;
      peer.udp_recovery_count = 3;
      apply = true;
    }
  } else {
    bool udp_fresh = peer.last_udp_seen && now - peer.last_udp_seen <= (uint32_t)udp_failover_timeout * 1000UL;
    if (!udp_fresh) {
      if (peer.active_transport != LINK_TRANSPORT_MQTT) peer.failover_count++;
      peer.active_transport = LINK_TRANSPORT_MQTT;
      peer.udp_recovery_count = 0;
      apply = true;
    }
  }

  if (apply && isNewApplied(peer, frame_boot, frame_sequence)) {
    applyStatePayload(peer.node_id, payload, payload_length);
  }
  bool was_online = peer.online;
  peer.online = true;
  if (!was_online) publishPeerStatus(peer, true);
  (void)frame;
  (void)frame_length;
}

void MY_HOME_LINK_Model::processFrame(const uint8_t *data, size_t length,
                                      const IPAddress &remote_ip, uint8_t transport) {
  uint8_t type;
  uint32_t sender;
  uint32_t receiver;
  uint16_t schema;
  uint32_t frame_boot;
  uint32_t frame_sequence;
  uint16_t payload_length;
  if (!decodeHeader(data, length, type, sender, receiver, schema, frame_boot,
                    frame_sequence, payload_length)) return;
  if (receiver != 0 && receiver != node_id) return;
  const uint8_t *payload = data + HEADER_SIZE;
  if (type >= LINK_PACKET_DISCOVER && type <= LINK_PACKET_PAIR_ACK) {
    if (transport == LINK_TRANSPORT_UDP)
      handleIdentity(type, sender, payload, payload_length, remote_ip);
    return;
  }
  if (type != LINK_PACKET_STATE || receiver != node_id) return;
  MyHomeLinkPeer *peer = findPeer(sender);
  if (!peer) return;
  if (!hasKey(peer->key)) {
    peer->compatible = false;
    return;
  }
  size_t signed_length = HEADER_SIZE + payload_length;
  uint64_t expected_mac = sipHashFrame(data, signed_length, peer->key);
  uint8_t difference = 0;
  for (uint8_t i = 0; i < MAC_SIZE; i++)
    difference |= data[signed_length + i] ^ (uint8_t)(expected_mac >> (56 - 8 * i));
  if (difference) return;
  if (transport == LINK_TRANSPORT_UDP) peer->ip = ipToU32(remote_ip);
  handleState(*peer, data, length, payload, payload_length, schema,
              frame_boot, frame_sequence, transport);
}

void MY_HOME_LINK_Model::processUdp() {
  if (!udp_started) return;
  uint8_t processed = 0;
  int length;
  while (processed < 4 && (length = udp.parsePacket()) > 0) {
    IPAddress remote = udp.remoteIP();
    if (length <= MY_HOME_LINK_PACKET_SIZE) {
      int read = udp.read(packet, length);
      if (read == length) processFrame(packet, length, remote, LINK_TRANSPORT_UDP);
    } else {
      while (udp.available()) udp.read();
    }
    processed++;
  }
}

void MY_HOME_LINK_Model::sendStates() {
  if (!networkManager_connected) return;
  uint32_t now = millis();
  uint8_t payload[MY_HOME_LINK_PACKET_SIZE - HEADER_SIZE];
  for (uint8_t i = 0; i < MY_HOME_LINK_MAX_PEERS; i++) {
    MyHomeLinkPeer &peer = peers[i];
    if (!peer.used || !hasKey(peer.key)) continue;
    bool udp_due = peer.udp_enabled && now - peer.last_tx >= (uint32_t)state_interval * 1000UL;
    bool mqtt_due = mqtt_backup && peer.mqtt_enabled &&
                    now - peer.last_mqtt_tx >= (uint32_t)mqtt_interval * 1000UL;
    if (!udp_due && !mqtt_due) continue;
    size_t payload_length = buildStatePayload(peer.node_id, payload, sizeof(payload));
    if (!payload_length) continue;
    size_t frame_length = buildFrame(LINK_PACKET_STATE, peer.node_id,
                                     channelSchema(peer.node_id, 1), payload,
                                     payload_length, packet, peer.key);
    if (!frame_length) continue;
    if (udp_due) {
      sendUdp(u32ToIp(peer.ip), packet, frame_length);
      peer.last_tx = now;
    }
#if defined(MQTT_CLIENT) && defined(MY_HOME_LINK_MQTT_BACKUP)
    if (mqtt_due) {
      publishMqtt(peer.node_id, packet, frame_length);
      peer.last_mqtt_tx = now;
    }
#else
    (void)mqtt_due;
#endif
  }
}

void MY_HOME_LINK_Model::publishPeerStatus(MyHomeLinkPeer &peer, bool force) {
  String prefix = url + ".peer." + String(peer.node_id, HEX);
  if (force) {
    ModelSetLocalStart(prefix + ".online", peer.online ? "255" : "0");
    ModelSetLocalStart(prefix + ".degraded", peer.degraded ? "255" : "0");
    ModelSetLocalStart(prefix + ".transport", transportName(peer.active_transport));
    ModelSetLocalStart(prefix + ".compatible", peer.compatible ? "255" : "0");
    ModelSetLocalStart(prefix + ".authenticated", hasKey(peer.key) ? "255" : "0");
  }
}

void MY_HOME_LINK_Model::maintainPeers() {
  uint32_t now = millis();
  for (uint8_t i = 0; i < MY_HOME_LINK_MAX_PEERS; i++) {
    MyHomeLinkPeer &peer = peers[i];
    if (!peer.used) continue;
    uint32_t newest = max(peer.last_udp_seen, peer.last_mqtt_seen);
    bool online = newest && now - newest <= (uint32_t)offline_timeout * 1000UL;
    bool udp_fresh = peer.last_udp_seen && now - peer.last_udp_seen <= (uint32_t)udp_failover_timeout * 1000UL;
    bool mqtt_fresh = peer.last_mqtt_seen && now - peer.last_mqtt_seen <= (uint32_t)offline_timeout * 1000UL;
    bool degraded = online && !udp_fresh && !mqtt_fresh;
    if (online != peer.online) {
      peer.online = online;
      if (!online) {
        peer.active_transport = LINK_TRANSPORT_NONE;
        invalidatePeerChannels(peer.node_id);
      }
      publishPeerStatus(peer, true);
    }
    if (degraded != peer.degraded) {
      peer.degraded = degraded;
      if (degraded) peer.active_transport = LINK_TRANSPORT_NONE;
      publishPeerStatus(peer, true);
    }
    if (!udp_fresh && mqtt_fresh && peer.active_transport != LINK_TRANSPORT_MQTT) {
      peer.active_transport = LINK_TRANSPORT_MQTT;
      peer.udp_recovery_count = 0;
      peer.failover_count++;
      publishPeerStatus(peer, true);
    }
  }
}

void MY_HOME_LINK_Model::loopFast() {
  ensureUdp();
  processUdp();
}

void MY_HOME_LINK_Model::loopSecond() {
  ensureUdp();
  uint32_t now = millis();
  if (pairing_open) {
    if ((int32_t)(now - pairing_until) >= 0) {
      pairing_open = false;
      status_message = "Pairing closed";
    } else if (now - last_discovery >= 2000UL) {
      sendDiscovery(LINK_PACKET_DISCOVER, IPAddress(255, 255, 255, 255));
      last_discovery = now;
    }
  } else if (now - last_peer_discovery >= 30000UL) {
    for (uint8_t i = 0; i < MY_HOME_LINK_MAX_PEERS; i++) {
      if (!peers[i].used || peers[i].online) continue;
      sendDiscovery(LINK_PACKET_DISCOVER, IPAddress(255, 255, 255, 255), peers[i].node_id);
      break;
    }
    last_peer_discovery = now;
  }
  sendStates();
  maintainPeers();
}

void MY_HOME_LINK_Model::dataIn(String addr, String val) {
#if defined(MQTT_CLIENT) && defined(MY_HOME_LINK_MQTT_BACKUP)
  String mqtt_prefix = "mmh/link/";
  if (addr.startsWith(mqtt_prefix)) {
    size_t decoded = base64Decode(val, packet, sizeof(packet));
    if (decoded) processFrame(packet, decoded, IPAddress(0, 0, 0, 0), LINK_TRANSPORT_MQTT);
    return;
  }
#endif
  if (publishing_remote) return;
  for (uint8_t i = 0; i < MY_HOME_LINK_MAX_CHANNELS; i++) {
    MyHomeLinkChannel &channel = channels[i];
#if MY_HOME_LINK_MQTT_ONLY_CHANNELS
    if (channel.used && channel.peer_id == 0) {
      String source = channel.direction == 0 ? String(channel.bridge_address)
                    : channel.direction == 1 ? String(channel.address)
                    : (addr == String(channel.bridge_address) ? String(channel.bridge_address) :
                       addr == String(channel.address) ? String(channel.address) : String());
      if (addr != source) continue;
      int32_t parsed;
      if (!parseChannelValue(channel.value_type, val, parsed)) {
        channel.quality = 0;
        channel.has_value = false;
        continue;
      }
      if (channel.has_value && parsed == channel.value && channel.quality) continue;
      channel.value = parsed;
      channel.has_value = true;
      channel.quality = 1;
      channel.last_update = millis();
      String target = channel.direction == 0 ? String(channel.address)
                    : channel.direction == 1 ? String(channel.bridge_address)
                    : (addr == String(channel.bridge_address) ? String(channel.address) :
                       String(channel.command_address));
      if (target.length() < 2) continue;
      publishing_remote = true;
      if (target.startsWith("l"))
        ModelSetLocalStart(target.substring(1), formatChannelValue(channel.value_type, parsed));
      else if (target.startsWith("m"))
        pub_value_t(target, formatMqttValue(channel.value_type, parsed));
      publishing_remote = false;
      continue;
    }
#endif
    if (!channel.used || channel.direction != 1 || addr != channel.address) continue;
    int32_t parsed;
    if (!parseChannelValue(channel.value_type, val, parsed)) {
      channel.quality = 0;
      channel.value = 0;
      channel.has_value = true;
      continue;
    }
    if (!channel.has_value || parsed != channel.value || !channel.quality) {
      channel.value = parsed;
      channel.has_value = true;
      channel.quality = 1;
      channel.last_update = millis();
      MyHomeLinkPeer *peer = findPeer(channel.peer_id);
      if (peer) {
        uint32_t now = millis();
        peer->last_tx = now - (uint32_t)state_interval * 1000UL;
        peer->last_mqtt_tx = now - (uint32_t)mqtt_interval * 1000UL;
      }
    }
  }
}

void MY_HOME_LINK_Model::subscribeChannel(MyHomeLinkChannel &channel) {
  if (!channel.used) return;
#if MY_HOME_LINK_MQTT_ONLY_CHANNELS
  if (channel.peer_id == 0) {
    if (channel.direction == 0 && channel.bridge_address[0])
      subscribe_value(String(channel.bridge_address));
    else if (channel.direction == 1 && channel.address[0])
      subscribe_value(String(channel.address));
    else if (channel.direction == 2) {
      if (channel.bridge_address[0]) subscribe_value(String(channel.bridge_address));
      if (channel.address[0]) subscribe_value(String(channel.address));
      if (channel.command_address[0]) subscribe_value(String(channel.command_address));
    }
    return;
  }
#endif
  if (channel.direction == 1)
    subscribe_value(String(channel.address));
}

bool MY_HOME_LINK_Model::saveChannelFromHttp() {
  uint32_t peer_id = parseU32(server.arg("peer_id"));
  int channel_id = StringToInt(server.arg("channel_id"));
  int direction = StringToInt(server.arg("direction"));
  int value_type = StringToInt(server.arg("value_type"));
  int source_type = server.hasArg("source_type") ? StringToInt(server.arg("source_type")) : 0;
  String address;
  if (source_type == 1) {
    address = server.arg("ha_topic");
    address.trim();
    address = "m" + address;
  } else {
    address = server.arg("address");
    address.trim();
  }
  bool address_ok = address.startsWith("l") || address.startsWith("m");
#if !MY_HOME_LINK_MQTT_ONLY_CHANNELS
  if (!address.startsWith("l")) return false;
#endif
  if (!findPeer(peer_id) || channel_id < 1 || channel_id > 255 || direction < 0 || direction > 1 ||
      value_type < 0 || value_type > LINK_VALUE_BOOL || !address_ok ||
      address.startsWith("mmh/link/") || address.length() >= sizeof(channels[0].address))
    return false;
  MyHomeLinkChannel *channel = findChannel(peer_id, (uint8_t)channel_id, (uint8_t)direction);
  if (!channel) {
    for (uint8_t i = 0; i < MY_HOME_LINK_MAX_CHANNELS; i++) {
      if (!channels[i].used) {
        channel = &channels[i];
        *channel = MyHomeLinkChannel();
        break;
      }
    }
  }
  if (!channel) return false;
  MyHomeLinkChannel previous = *channel;
  channel->used = true;
  channel->peer_id = peer_id;
  channel->channel_id = (uint8_t)channel_id;
  channel->direction = (uint8_t)direction;
  channel->value_type = (uint8_t)value_type;
  copyText(channel->address, sizeof(channel->address), address);
  channel->has_value = false;
  channel->quality = 0;
  if (!stateFits(peer_id, (uint8_t)direction)) {
    *channel = previous;
    status_message = "Channel set exceeds 64-byte packet";
    return false;
  }
  if (save()) {
    if (channel->direction == 1)
      subscribe_value(String(channel->address));
    return true;
  }
  *channel = previous;
  status_message = "Failed to save channel";
  return false;
}

bool MY_HOME_LINK_Model::saveChannelsFromHttp() {
  String peer_vals[MY_HOME_LINK_MAX_CHANNELS];
  String chan_vals[MY_HOME_LINK_MAX_CHANNELS];
  String dir_vals[MY_HOME_LINK_MAX_CHANNELS];
  String type_vals[MY_HOME_LINK_MAX_CHANNELS];
  String addr_vals[MY_HOME_LINK_MAX_CHANNELS];
  String bridge_vals[MY_HOME_LINK_MAX_CHANNELS];
  String command_vals[MY_HOME_LINK_MAX_CHANNELS];
  uint8_t peer_n = 0, chan_n = 0, dir_n = 0, type_n = 0, addr_n = 0, bridge_n = 0, command_n = 0;
  for (int i = 0; i < server.args(); i++) {
    String a = server.argName(i);
    String v = server.arg(i);
    if ((a == "channel" || a == "channel[]") && peer_n < MY_HOME_LINK_MAX_CHANNELS)
      peer_vals[peer_n++] = v;
    else if ((a == "channel_channel_id" || a == "channel_channel_id[]") && chan_n < MY_HOME_LINK_MAX_CHANNELS)
      chan_vals[chan_n++] = v;
    else if ((a == "channel_direction" || a == "channel_direction[]") && dir_n < MY_HOME_LINK_MAX_CHANNELS)
      dir_vals[dir_n++] = v;
    else if ((a == "channel_value_type" || a == "channel_value_type[]") && type_n < MY_HOME_LINK_MAX_CHANNELS)
      type_vals[type_n++] = v;
    else if ((a == "channel_address" || a == "channel_address[]") && addr_n < MY_HOME_LINK_MAX_CHANNELS)
      addr_vals[addr_n++] = v;
    else if ((a == "channel_bridge_address" || a == "channel_bridge_address[]") && bridge_n < MY_HOME_LINK_MAX_CHANNELS)
      bridge_vals[bridge_n++] = v;
    else if ((a == "channel_command_address" || a == "channel_command_address[]") && command_n < MY_HOME_LINK_MAX_CHANNELS)
      command_vals[command_n++] = v;
  }

  MyHomeLinkChannel staged[MY_HOME_LINK_MAX_CHANNELS];
  uint8_t staged_count = 0;
  for (uint8_t i = 0; i < peer_n; i++) {
    String peer_s = peer_vals[i]; peer_s.trim();
    String addr = i < addr_n ? addr_vals[i] : String(); addr.trim();
    String bridge = i < bridge_n ? bridge_vals[i] : String(); bridge.trim();
    String command = i < command_n ? command_vals[i] : String(); command.trim();
    if (peer_s.length() == 0 && addr.length() == 0 && bridge.length() == 0 && command.length() == 0)
      continue;  // empty row — skip
    uint32_t peer_id = parseU32(peer_s);
    int channel_id = i < chan_n ? StringToInt(chan_vals[i]) : 0;
    int direction = i < dir_n ? StringToInt(dir_vals[i]) : 0;
    int value_type = i < type_n ? StringToInt(type_vals[i]) : 0;
    bool address_ok = addr.startsWith("l") || addr.startsWith("m");
#if MY_HOME_LINK_MQTT_ONLY_CHANNELS
    bool mqtt_only = peer_id == 0;
    bool bridge_ok = !mqtt_only || bridge.startsWith("m");
    bool command_ok = command.length() == 0 || command.startsWith("m");
    bool peer_ok = mqtt_only || findPeer(peer_id);
#else
    bool mqtt_only = false;
    if (!addr.startsWith("l")) {
      status_message = "Direct peer channel needs a local address";
      return false;
    }
    bool bridge_ok = bridge.length() == 0 || bridge.startsWith("m");
    bool command_ok = command.length() == 0;
    bool peer_ok = peer_id != 0 && findPeer(peer_id);
#endif
    if (!peer_ok || channel_id < 1 || channel_id > 255 ||
        direction < 0 || direction > 2 || value_type < 0 || value_type > LINK_VALUE_BOOL ||
        !address_ok || !bridge_ok || !command_ok || addr.startsWith("mmh/link/") ||
        bridge.startsWith("mmh/link/") || addr.length() >= sizeof(staged[0].address) ||
        bridge.length() >= sizeof(staged[0].bridge_address) ||
        command.startsWith("mmh/link/") || command.length() >= sizeof(staged[0].command_address)) {
      status_message = "Invalid channel row " + String(i + 1);
      return false;
    }
    if (mqtt_only && direction == 0 && !addr.startsWith("l")) {
      status_message = "MQTT input row " + String(i + 1) + " needs local target";
      return false;
    }
    if (mqtt_only && direction == 2 && (!addr.startsWith("l") || !bridge.startsWith("m") || !command.startsWith("m"))) {
      status_message = "Bidirectional row " + String(i + 1) + " needs local, state topic and command topic";
      return false;
    }
    if (!mqtt_only && direction == 2) {
      status_message = "Bidirectional row " + String(i + 1) + " is MQTT-only";
      return false;
    }
    for (uint8_t j = 0; j < staged_count; j++) {
      if (staged[j].peer_id == peer_id && staged[j].channel_id == (uint8_t)channel_id &&
          staged[j].direction == (uint8_t)direction) {
        status_message = "Duplicate channel in row " + String(i + 1);
        return false;
      }
    }
    if (staged_count >= MY_HOME_LINK_MAX_CHANNELS) {
      status_message = "Too many channels";
      return false;
    }
    MyHomeLinkChannel &c = staged[staged_count++];
    c = MyHomeLinkChannel();
    c.used = true;
    c.peer_id = peer_id;
    c.channel_id = (uint8_t)channel_id;
    c.direction = (uint8_t)direction;
    c.value_type = (uint8_t)value_type;
    copyText(c.address, sizeof(c.address), addr);
#if MY_HOME_LINK_MQTT_ONLY_CHANNELS
    copyText(c.bridge_address, sizeof(c.bridge_address), bridge);
    copyText(c.command_address, sizeof(c.command_address), command);
#endif
  }

  MyHomeLinkChannel previous[MY_HOME_LINK_MAX_CHANNELS];
  for (uint8_t i = 0; i < MY_HOME_LINK_MAX_CHANNELS; i++) previous[i] = channels[i];
  for (uint8_t i = 0; i < MY_HOME_LINK_MAX_CHANNELS; i++) channels[i] = MyHomeLinkChannel();
  for (uint8_t i = 0; i < staged_count; i++) channels[i] = staged[i];

  bool packet_ok = true;
  for (uint8_t i = 0; i < staged_count && packet_ok; i++) {
    if (!stateFits(staged[i].peer_id, staged[i].direction)) packet_ok = false;
  }
  if (!packet_ok || !save()) {
    for (uint8_t i = 0; i < MY_HOME_LINK_MAX_CHANNELS; i++) channels[i] = previous[i];
    status_message = packet_ok ? "Failed to save channels" : "Channel set exceeds 64-byte packet";
    return false;
  }
  for (uint8_t i = 0; i < staged_count; i++)
    subscribeChannel(channels[i]);
  return true;
}

bool MY_HOME_LINK_Model::removeChannelFromHttp() {
  uint32_t peer_id = parseU32(server.arg("peer_id"));
  int channel_id = StringToInt(server.arg("channel_id"));
  int direction = StringToInt(server.arg("direction"));
  MyHomeLinkChannel *channel = findChannel(peer_id, (uint8_t)channel_id, (uint8_t)direction);
  if (!channel) return false;
  MyHomeLinkChannel previous = *channel;
  *channel = MyHomeLinkChannel();
  if (save()) return true;
  *channel = previous;
  status_message = "Failed to remove channel";
  return false;
}

bool MY_HOME_LINK_Model::config_http(String url_) {
  if (url_ != "/" + url) return false;
  DynamicJsonDocument root(12288);
  if (server.hasArg("command")) {
    int command = StringToInt(server.arg("command"));
    if (command == 1) {
      pairing_open = true;
      pairing_until = millis() + 90000UL;
      last_discovery = 0;
      for (uint8_t i = 0; i < MY_HOME_LINK_MAX_DISCOVERED; i++) discovered[i] = MyHomeLinkDiscovered();
      status_message = "Pairing open for 90 seconds";
      root["msg"] = status_message;
    } else if (command == 0) {
      pairing_open = false;
      status_message = "Pairing closed";
      root["msg"] = status_message;
    } else if (command == 2 && server.hasArg("node_id")) {
      if (pairDiscovered(parseU32(server.arg("node_id")))) root["msg"] = "Pair request sent";
      else root["err"] = "Discovered device not found";
    } else if (command == 3 && server.hasArg("node_id")) {
      removePeer(parseU32(server.arg("node_id")));
      save();
      root["msg"] = "Device removed";
    } else if (command == 4) {
      if (saveChannelFromHttp()) {
        root["msg"] = "Channel saved";
        root["refresh"] = true;
      }
      else root["err"] = "Invalid channel configuration";
    } else if (command == 5) {
      if (removeChannelFromHttp()) root["msg"] = "Channel removed";
      else root["err"] = "Channel not found";
    } else if (command == 7) {
      if (saveChannelsFromHttp()) {
        root["msg"] = "Channels saved";
        root["refresh"] = true;
      } else {
        root["err"] = status_message.length() ? status_message : String("Invalid channel list");
      }
    }
  }

  if (server.hasArg("save_settings")) {
    if (server.hasArg("node_name")) copyText(node_name, sizeof(node_name), server.arg("node_name"));
    node_role = constrain(StringToInt(server.arg("node_role")), 0, 3);
    state_interval = constrain(StringToInt(server.arg("state_interval")), 1, 3600);
    mqtt_interval = constrain(StringToInt(server.arg("mqtt_interval")), 1, 3600);
    udp_failover_timeout = constrain(StringToInt(server.arg("udp_failover_timeout")), 3, 3600);
    offline_timeout = constrain(StringToInt(server.arg("offline_timeout")), (int)udp_failover_timeout, 7200);
#ifdef DISABLE_MQTT
    mqtt_backup = false;
#else
    mqtt_backup = server.hasArg("mqtt_backup") && StringToInt(server.arg("mqtt_backup")) != 0;
#endif
    save();
    root["msg"] = "Settings saved";
  }
  root["status_message"] = status_message;
  root["node_id"] = String(node_id);
  root["node_uid"] = uidToString(uid);
  root["node_name"] = node_name;
  root["node_role"] = node_role;
  root["node_role_text"] = roleName(node_role);
  root["local_ip"] = ipToString(localIp());
  root["udp_port"] = udp_port;
  root["state_interval"] = state_interval;
  root["mqtt_interval"] = mqtt_interval;
  root["udp_failover_timeout"] = udp_failover_timeout;
  root["offline_timeout"] = offline_timeout;
  root["mqtt_backup"] = mqtt_backup ? 1 : 0;
  root["pairing_open"] = pairing_open;
  root["pairing_remaining"] = pairing_open && pairing_until > millis() ? (pairing_until - millis()) / 1000 : 0;

  JsonArray peer_array = root.createNestedArray("peers");
  for (uint8_t i = 0; i < MY_HOME_LINK_MAX_PEERS; i++) {
    MyHomeLinkPeer &peer = peers[i];
    if (!peer.used) continue;
    JsonObject item = peer_array.createNestedObject();
    item["node_id"] = String(peer.node_id);
    item["name"] = peer.name;
    item["role"] = roleName(peer.role);
    item["ip"] = ipToString(u32ToIp(peer.ip));
    item["online"] = peer.online;
    item["degraded"] = peer.degraded;
    item["transport"] = transportName(peer.active_transport);
    item["compatible"] = peer.compatible;
    item["authenticated"] = hasKey(peer.key);
    item["last_seen"] = peer.online ? (millis() - max(peer.last_udp_seen, peer.last_mqtt_seen)) / 1000 : -1;
    item["failovers"] = peer.failover_count;
  }

  JsonArray discovered_array = root.createNestedArray("discovered");
  for (uint8_t i = 0; i < MY_HOME_LINK_MAX_DISCOVERED; i++) {
    if (!discovered[i].used) continue;
    JsonObject item = discovered_array.createNestedObject();
    item["node_id"] = String(discovered[i].node_id);
    item["name"] = discovered[i].name;
    item["role"] = roleName(discovered[i].role);
    item["uid"] = uidToString(discovered[i].uid);
    item["ip"] = ipToString(discovered[i].ip);
    item["last_seen"] = (millis() - discovered[i].last_seen) / 1000;
  }

  JsonArray chan_peer = root.createNestedArray("channel");
  JsonArray chan_cid = root.createNestedArray("channel_channel_id");
  JsonArray chan_dir = root.createNestedArray("channel_direction");
  JsonArray chan_vt = root.createNestedArray("channel_value_type");
  JsonArray chan_addr = root.createNestedArray("channel_address");
#if MY_HOME_LINK_MQTT_ONLY_CHANNELS
  JsonArray chan_bridge = root.createNestedArray("channel_bridge_address");
  JsonArray chan_command = root.createNestedArray("channel_command_address");
#endif
  for (uint8_t i = 0; i < MY_HOME_LINK_MAX_CHANNELS; i++) {
    if (!channels[i].used) continue;
    chan_peer.add(String(channels[i].peer_id));
    chan_cid.add(channels[i].channel_id);
    chan_dir.add(channels[i].direction);
    chan_vt.add(channels[i].value_type);
    chan_addr.add(channels[i].address);
#if MY_HOME_LINK_MQTT_ONLY_CHANNELS
    chan_bridge.add(channels[i].bridge_address);
    chan_command.add(channels[i].command_address);
#endif
  }

  JsonArray channel_array = root.createNestedArray("channels");
  for (uint8_t i = 0; i < MY_HOME_LINK_MAX_CHANNELS; i++) {
    if (!channels[i].used) continue;
    JsonObject item = channel_array.createNestedObject();
    item["channel_id"] = channels[i].channel_id;
    item["peer_id"] = String(channels[i].peer_id);
    item["peer_text"] = channels[i].peer_id == 0 ? "MQTT-only" : String(channels[i].peer_id);
    item["direction"] = channels[i].direction;
#if MY_HOME_LINK_MQTT_ONLY_CHANNELS
    item["direction_text"] = channels[i].peer_id == 0
        ? (channels[i].direction == 2 ? "MQTT ⇄ Local" :
           (channels[i].direction ? "Local → MQTT" : "MQTT → Local"))
        : (channels[i].direction ? "Transmit" : "Receive");
#else
    item["direction_text"] = channels[i].direction ? "Transmit" : "Receive";
#endif
    item["value_type"] = channels[i].value_type;
    item["purpose"] = "Custom";
    item["address"] = channels[i].address;
    item["local_variable"] = channels[i].address[0] == 'l' ? channels[i].address : "";
    item["current_value"] = channels[i].has_value ? formatChannelValue(channels[i].value_type, channels[i].value) : "";
    item["quality"] = channels[i].quality ? "ok" : "no data";
    item["mode_text"] = hasOppositeLocalChannel(channels[i]) ? "Shared local variable RX+TX" : "";
#if MY_HOME_LINK_MQTT_ONLY_CHANNELS
    item["bridge_address"] = channels[i].bridge_address;
    item["command_address"] = channels[i].command_address;
    item["source_text"] = channels[i].peer_id == 0 ? "MQTT only" :
                          (channels[i].address[0] == 'm' ? "Home Assistant / MQTT" : "Internal value");
#else
    item["bridge_address"] = "";
    item["command_address"] = "";
    item["source_text"] = channels[i].address[0] == 'm' ? "Home Assistant / MQTT" : "Internal value";
#endif
  }

  String out;
  serializeJson(root, out);
  server.send(200, "text/html", out);
  return true;
}

void MY_HOME_LINK_Model::val(JsonDocument &root) {
  JsonObject data = root.createNestedObject();
  data["href"] = "/#" + url;
  data["title"] = name;
  JsonArray values = data.createNestedArray("data");
  JsonObject status = values.createNestedObject();
  status["code"] = url + ".status";
  status["type"] = "in.text";
  status["val"] = status_message;
  JsonObject peers_value = values.createNestedObject();
  peers_value["code"] = url + ".peers";
  peers_value["type"] = "in.text";
  uint8_t count = 0;
  for (uint8_t i = 0; i < MY_HOME_LINK_MAX_PEERS; i++) if (peers[i].used) count++;
  peers_value["val"] = count;
  uint8_t online_count = 0;
  uint8_t degraded_count = 0;
  for (uint8_t i = 0; i < MY_HOME_LINK_MAX_PEERS; i++) {
    if (!peers[i].used) continue;
    if (peers[i].online) online_count++;
    if (peers[i].degraded) degraded_count++;
  }
  JsonObject online_value = values.createNestedObject();
  online_value["code"] = url + ".online_peers";
  online_value["type"] = "in.text";
  online_value["title"] = "Peers online";
  online_value["val"] = String(online_count) + "/" + String(count);
  JsonObject degraded_value = values.createNestedObject();
  degraded_value["code"] = url + ".degraded_peers";
  degraded_value["type"] = "in.text";
  degraded_value["title"] = "Peers degraded";
  degraded_value["val"] = degraded_count;
  JsonObject udp_value = values.createNestedObject();
  udp_value["code"] = url + ".udp";
  udp_value["type"] = "in.text";
  udp_value["title"] = "UDP link";
  udp_value["val"] = udp_started ? "active" : "stopped";
#if defined(MQTT_CLIENT) && defined(MY_HOME_LINK_MQTT_BACKUP)
  JsonObject mqtt_value = values.createNestedObject();
  mqtt_value["code"] = url + ".mqtt_backup";
  mqtt_value["type"] = "in.text";
  mqtt_value["title"] = "MQTT backup";
  mqtt_value["val"] = mqtt_connect ? "connected" : "offline";
#endif
  for (uint8_t i = 0; i < MY_HOME_LINK_MAX_CHANNELS; i++) {
    if (!channels[i].used) continue;
    JsonObject channel_value = values.createNestedObject();
    bool editable = channels[i].direction != 0 && channels[i].address[0] == 'l';
    String channel_code = editable || channels[i].address[0] == 'l'
                            ? String(channels[i].address + 1)
                            : url + ".channel." + String(i);
    // RX and TX are distinct HA entities.  A shared local address is an
    // implementation detail and must never create duplicate /values codes.
    if (channels[i].address[0] == 'l' &&
        (hasOppositeLocalChannel(channels[i]) ||
         String(channels[i].address + 1).startsWith("BOILER_TRANSPORT") ||
         String(channels[i].address + 1).startsWith("floor_heating."))) {
      String suffix = channels[i].direction == 0 ? ".rx" :
                      (channels[i].direction == 1 ? ".tx" : ".io");
      channel_code += suffix;
      channel_code.replace("BOILER_TRANSPORT", "boiler_transport");
    }
    channel_value["code"] = channel_code;
    if (channels[i].value_type == LINK_VALUE_BOOL) {
      channel_value["type"] = editable ? "out.didgi" : "in.didgi";
      channel_value["on"] = "ON";
      channel_value["off"] = "OFF";
    } else {
      channel_value["type"] = editable ? "out.text" : "in.text";
    }
    channel_value["title"] = String(channels[i].peer_id == 0 ? "MQTT " : "Peer ") +
                             String(channels[i].channel_id) +
                             (channels[i].direction == 2 ? " RX+TX" :
                              (channels[i].direction ? " TX" : " RX"));
    channel_value["val"] = channels[i].has_value ?
                           formatChannelValue(channels[i].value_type, channels[i].value) :
                           String("-");
  }
}

#if defined(MQTT_CLIENT) && defined(MY_HOME_LINK_MQTT_BACKUP)
void MY_HOME_LINK_Model::subscribeMqtt() {
  subscribe_value("mmh/link/+/" + String(node_id, HEX) + "/s");
}

size_t MY_HOME_LINK_Model::base64Encode(const uint8_t *input, size_t length,
                                        char *output, size_t output_size) {
  static const char table[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
  size_t required = ((length + 2) / 3) * 4;
  if (output_size <= required) return 0;
  size_t in = 0, out = 0;
  while (in < length) {
    uint32_t value = (uint32_t)input[in++] << 16;
    bool has_second = in < length;
    if (has_second) value |= (uint32_t)input[in++] << 8;
    bool has_third = in < length;
    if (has_third) value |= input[in++];
    output[out++] = table[(value >> 18) & 0x3F];
    output[out++] = table[(value >> 12) & 0x3F];
    output[out++] = has_second ? table[(value >> 6) & 0x3F] : '=';
    output[out++] = has_third ? table[value & 0x3F] : '=';
  }
  output[out] = 0;
  return out;
}

size_t MY_HOME_LINK_Model::base64Decode(const String &input, uint8_t *output, size_t output_size) {
  auto decode = [](char c) -> int8_t {
    if (c >= 'A' && c <= 'Z') return c - 'A';
    if (c >= 'a' && c <= 'z') return c - 'a' + 26;
    if (c >= '0' && c <= '9') return c - '0' + 52;
    if (c == '+') return 62;
    if (c == '/') return 63;
    return -1;
  };
  if (input.length() == 0 || input.length() % 4 != 0) return 0;
  size_t out = 0;
  for (size_t i = 0; i < input.length(); i += 4) {
    int8_t a = decode(input[i]);
    int8_t b = decode(input[i + 1]);
    int8_t c = input[i + 2] == '=' ? 0 : decode(input[i + 2]);
    int8_t d = input[i + 3] == '=' ? 0 : decode(input[i + 3]);
    if (a < 0 || b < 0 || c < 0 || d < 0) return 0;
    uint32_t value = ((uint32_t)a << 18) | ((uint32_t)b << 12) | ((uint32_t)c << 6) | d;
    if (out >= output_size) return 0;
    output[out++] = (uint8_t)(value >> 16);
    if (input[i + 2] != '=') {
      if (out >= output_size) return 0;
      output[out++] = (uint8_t)(value >> 8);
    }
    if (input[i + 3] != '=') {
      if (out >= output_size) return 0;
      output[out++] = (uint8_t)value;
    }
  }
  return out;
}

void MY_HOME_LINK_Model::publishMqtt(uint32_t receiver, const uint8_t *data, size_t length) {
  // 64 raw bytes become at most 88 Base64 characters and still fit the
  // project's 128-byte MQTT packet buffer together with the compact topic.
  if (!mqtt_connect || !mqtt_backup || length > 64) return;
  char encoded[((MY_HOME_LINK_PACKET_SIZE + 2) / 3) * 4 + 1];
  if (!base64Encode(data, length, encoded, sizeof(encoded))) return;
  String topic = "mmh/link/" + String(node_id, HEX) + "/" + String(receiver, HEX) + "/s";
  pub_value(topic, String(encoded));
}
#endif

MY_HOME_LINK_Model *my_home_link_model = nullptr;

bool MY_HOME_LINK_Model::isReceiveAddress(const String &address) const {
  for (uint8_t i = 0; i < MY_HOME_LINK_MAX_CHANNELS; i++) {
    const MyHomeLinkChannel &channel = channels[i];
    if (channel.used && channel.direction == 0 && address == channel.address)
      return true;
  }
  return false;
}

bool MY_HOME_LINK_Model::receiveFresh(const String &address, uint16_t stale_s) const {
  const uint32_t now = millis();
  for (uint8_t i = 0; i < MY_HOME_LINK_MAX_CHANNELS; i++) {
    const MyHomeLinkChannel &channel = channels[i];
    if (!channel.used || channel.direction != 0 || address != channel.address) continue;
    if (!networkManager_connected || !channel.has_value || !channel.quality ||
        (uint32_t)(now - channel.last_update) > (uint32_t)stale_s * 1000UL)
      return false;
    bool found_peer = false;
    for (uint8_t j = 0; j < MY_HOME_LINK_MAX_PEERS; j++) {
      const MyHomeLinkPeer &peer = peers[j];
      if (!peer.used || peer.node_id != channel.peer_id) continue;
      found_peer = true;
      uint32_t seen = max(peer.last_udp_seen, peer.last_mqtt_seen);
      if (!peer.compatible || !seen ||
          (uint32_t)(now - seen) > (uint32_t)offline_timeout * 1000UL)
        return false;
    }
    if (!found_peer) return false;
  }
  return true;
}

bool MY_HOME_LINK_Model::receiveOnline(const String &address) const {
  return isReceiveAddress(address) && receiveFresh(address, offline_timeout);
}

void MY_HOME_LINK_Model_init() {
  my_home_link_model = new MY_HOME_LINK_Model();
  addModel(my_home_link_model);
}

#endif
