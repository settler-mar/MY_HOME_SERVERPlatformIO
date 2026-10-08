#ifndef MY_HOME_LINK_H
#define MY_HOME_LINK_H

#include <WiFiUdp.h>
#include <ArduinoJson.h>

#ifndef MY_HOME_LINK_MAX_PEERS
#define MY_HOME_LINK_MAX_PEERS 16
#endif

#ifndef MY_HOME_LINK_MAX_CHANNELS
#define MY_HOME_LINK_MAX_CHANNELS 32
#endif

#ifndef MY_HOME_LINK_MAX_DISCOVERED
#define MY_HOME_LINK_MAX_DISCOVERED 12
#endif

#ifndef MY_HOME_LINK_PACKET_SIZE
#define MY_HOME_LINK_PACKET_SIZE 128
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
  char name[24];
  uint8_t role;
  IPAddress ip;
  uint32_t last_udp_seen;
  uint32_t last_mqtt_seen;
  uint32_t last_udp_boot;
  uint32_t last_mqtt_boot;
  uint32_t last_udp_sequence;
  uint32_t last_mqtt_sequence;
  uint32_t last_applied_boot;
  uint32_t last_applied_sequence;
  uint32_t last_tx;
  uint32_t last_mqtt_tx;
  uint16_t failover_count;
  uint8_t active_transport;
  uint8_t udp_recovery_count;
  bool compatible;
  bool online;

  MyHomeLinkPeer()
      : used(false), udp_enabled(true), mqtt_enabled(true), node_id(0), role(LINK_ROLE_GENERIC),
        ip(0, 0, 0, 0), last_udp_seen(0), last_mqtt_seen(0), last_udp_boot(0),
        last_mqtt_boot(0), last_udp_sequence(0), last_mqtt_sequence(0),
        last_applied_boot(0), last_applied_sequence(0), last_tx(0), last_mqtt_tx(0),
        failover_count(0), active_transport(LINK_TRANSPORT_NONE),
        udp_recovery_count(0), compatible(true), online(false) {
    memset(uid, 0, sizeof(uid));
    name[0] = 0;
  }
};

struct MyHomeLinkChannel {
  bool used;
  uint32_t peer_id;
  uint8_t channel_id;
  uint8_t direction; // 0 = receive, 1 = transmit
  uint8_t value_type;
  char address[48];
  char value[24];
  bool has_value;
  uint32_t last_update;

  MyHomeLinkChannel()
      : used(false), peer_id(0), channel_id(0), direction(0), value_type(LINK_VALUE_INT32),
        has_value(false), last_update(0) {
    address[0] = 0;
    value[0] = 0;
  }
};

struct MyHomeLinkDiscovered {
  bool used;
  uint32_t node_id;
  uint8_t uid[6];
  char name[24];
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
  char address[48];
};

class MY_HOME_LINK_Model : public BaseModule {
public:
  MY_HOME_LINK_Model();
  void loopFast();
  void loopSecond();
  void dataIn(String addr, String val);
  bool config_http(String url);
  void val(JsonDocument &root);

private:
  static const uint16_t MAGIC = 0x4D48;
  static const uint8_t PROTOCOL_VERSION = 1;
  static const uint8_t HEADER_SIZE = 26;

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
  IPAddress last_local_ip;
  String status_message;
  String baseJson = "/pages_base/my_home_link.json";

  void configJson();
  bool load();
  bool save();
  bool saveChannelFromHttp();
  bool removeChannelFromHttp();
  void resetRuntime();
  void ensureUdp();
  IPAddress localIp();
  void processUdp();
  void processFrame(const uint8_t *data, size_t length, const IPAddress &remote_ip, uint8_t transport);
  size_t buildFrame(uint8_t type, uint32_t receiver, uint16_t schema,
                    const uint8_t *payload, size_t payload_length, uint8_t *out);
  bool decodeHeader(const uint8_t *data, size_t length, uint8_t &type, uint32_t &sender,
                    uint32_t &receiver, uint16_t &schema, uint32_t &frame_boot,
                    uint32_t &frame_sequence, uint16_t &payload_length);
  void sendUdp(const IPAddress &ip, const uint8_t *data, size_t length);
  void sendDiscovery(uint8_t type, const IPAddress &ip, uint32_t receiver = 0);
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
  void putU16(uint8_t *data, size_t offset, uint16_t value);
  void putU32(uint8_t *data, size_t offset, uint32_t value);
  uint16_t getU16(const uint8_t *data, size_t offset);
  uint32_t getU32(const uint8_t *data, size_t offset);
  uint32_t parseU32(const String &value);
  void copyText(char *target, size_t target_size, const String &value);
  void copyText(char *target, size_t target_size, const char *value);
  String ipToString(const IPAddress &ip);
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

String MY_HOME_LINK_Model::ipToString(const IPAddress &ip) {
  return String(ip[0]) + "." + String(ip[1]) + "." + String(ip[2]) + "." + String(ip[3]);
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
  if (role == LINK_ROLE_BOILER_OWNER) return "Boiler owner";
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
      udp_failover_timeout(10), offline_timeout(20), mqtt_backup(true),
      pairing_open(false), udp_started(false), publishing_remote(false),
      pairing_until(0), last_discovery(0), last_local_ip(0, 0, 0, 0),
      status_message("Waiting for network") {
  name = "MY_HOME Link";
  url = "my_home_link";
  makeUid();
  node_id = makeNodeId();
  boot_id = node_id ^ micros();
#ifdef ESP32
  boot_id ^= esp_random();
#endif
  copyText(node_name, sizeof(node_name), config.name.length() ? config.name : String("MY_HOME"));
  configJson();
  load();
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
  DynamicJsonDocument json(8192);
  if (deserializeJson(json, source)) return;
  source.close();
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
    peers[i].udp_recovery_count = 0;
  }
}

bool MY_HOME_LINK_Model::load() {
  File file = FileFS.open("/config/" + url + ".bin", "r");
  if (!file) return false;
  MyHomeLinkStoredHeader header;
  if (file.read((uint8_t *)&header, sizeof(header)) != sizeof(header) ||
      header.magic != 0x4D484C43UL || header.version != 1 ||
      header.peer_count > MY_HOME_LINK_MAX_PEERS ||
      header.channel_count > MY_HOME_LINK_MAX_CHANNELS) {
    file.close();
    return false;
  }
  copyText(node_name, sizeof(node_name), header.node_name);
  node_role = header.node_role <= LINK_ROLE_ROOM_SENSOR ? header.node_role : LINK_ROLE_GENERIC;
  mqtt_backup = header.mqtt_backup != 0;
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
    MyHomeLinkPeer &peer = peers[i];
    peer.used = stored.node_id != 0 && stored.node_id != node_id;
    peer.node_id = stored.node_id;
    memcpy(peer.uid, stored.uid, sizeof(peer.uid));
    copyText(peer.name, sizeof(peer.name), stored.name);
    peer.role = stored.role <= LINK_ROLE_ROOM_SENSOR ? stored.role : LINK_ROLE_GENERIC;
    peer.udp_enabled = (stored.flags & 1) != 0;
    peer.mqtt_enabled = (stored.flags & 2) != 0;
    peer.ip = IPAddress(stored.ip[0], stored.ip[1], stored.ip[2], stored.ip[3]);
  }
  for (uint8_t i = 0; i < header.channel_count; i++) {
    MyHomeLinkStoredChannel stored;
    if (file.read((uint8_t *)&stored, sizeof(stored)) != sizeof(stored)) {
      file.close();
      return false;
    }
    MyHomeLinkChannel &channel = channels[i];
    channel.used = findPeer(stored.peer_id) && stored.channel_id > 0 && stored.direction <= 1 &&
                   stored.value_type <= LINK_VALUE_TEXT && stored.address[0] == 'l';
    channel.peer_id = stored.peer_id;
    channel.channel_id = stored.channel_id;
    channel.direction = stored.direction;
    channel.value_type = stored.value_type;
    copyText(channel.address, sizeof(channel.address), stored.address);
  }
  file.close();
  resetRuntime();
  return true;
}

bool MY_HOME_LINK_Model::save() {
  MyHomeLinkStoredHeader header = {};
  header.magic = 0x4D484C43UL;
  header.version = 1;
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

  File file = FileFS.open("/config/" + url + ".bin", "w");
  if (!file) return false;
  if (file.write((const uint8_t *)&header, sizeof(header)) != sizeof(header)) {
    file.close();
    return false;
  }
  for (uint8_t i = 0; i < MY_HOME_LINK_MAX_PEERS; i++) {
    if (!peers[i].used) continue;
    MyHomeLinkStoredPeer stored = {};
    stored.node_id = peers[i].node_id;
    memcpy(stored.uid, peers[i].uid, sizeof(stored.uid));
    copyText(stored.name, sizeof(stored.name), peers[i].name);
    stored.role = peers[i].role;
    stored.flags = (peers[i].udp_enabled ? 1 : 0) | (peers[i].mqtt_enabled ? 2 : 0);
    for (uint8_t j = 0; j < 4; j++) stored.ip[j] = peers[i].ip[j];
    if (file.write((const uint8_t *)&stored, sizeof(stored)) != sizeof(stored)) {
      file.close();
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
    if (file.write((const uint8_t *)&stored, sizeof(stored)) != sizeof(stored)) {
      file.close();
      return false;
    }
  }
  file.close();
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
                                      const uint8_t *payload, size_t payload_length, uint8_t *out) {
  if (payload_length + HEADER_SIZE > MY_HOME_LINK_PACKET_SIZE) return 0;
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
  putU16(out, 24, crc16(out, length, true));
  return length;
}

bool MY_HOME_LINK_Model::decodeHeader(const uint8_t *data, size_t length, uint8_t &type,
                                      uint32_t &sender, uint32_t &receiver, uint16_t &schema,
                                      uint32_t &frame_boot, uint32_t &frame_sequence,
                                      uint16_t &payload_length) {
  if (length < HEADER_SIZE || length > MY_HOME_LINK_PACKET_SIZE) return false;
  if (getU16(data, 0) != MAGIC || data[2] != PROTOCOL_VERSION) return false;
  payload_length = getU16(data, 22);
  if ((size_t)payload_length + HEADER_SIZE != length) return false;
  if (getU16(data, 24) != crc16(data, length, true)) return false;
  type = data[3];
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
    existing->ip = ip;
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
    peers[i].ip = ip;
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
  save();
  sendDiscovery(LINK_PACKET_PAIR_REQUEST, item->ip, item->node_id);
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
    if (peer) peer->ip = remote_ip;
    if (type == LINK_PACKET_DISCOVER && (pairing_open || peer)) {
      sendDiscovery(LINK_PACKET_DISCOVER_REPLY, remote_ip, sender);
    }
    return;
  }

  if (type == LINK_PACKET_PAIR_REQUEST) {
    if (!pairing_open) return;
    MyHomeLinkPeer *peer = addPeer(sender, payload, remote_name, role, remote_ip);
    if (!peer) return;
    save();
    sendDiscovery(LINK_PACKET_PAIR_ACK, remote_ip, sender);
    status_message = "Device paired";
    return;
  }

  if (type == LINK_PACKET_PAIR_ACK) {
    MyHomeLinkPeer *peer = findPeer(sender);
    if (!peer) return;
    peer->ip = remote_ip;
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

uint16_t MY_HOME_LINK_Model::channelSchema(uint32_t peer_id, uint8_t direction) {
  uint16_t schema = 0xFFFF;
  for (uint16_t id = 1; id <= 255; id++) {
    MyHomeLinkChannel *channel = findChannel(peer_id, (uint8_t)id, direction);
    if (!channel) continue;
    uint8_t item[2] = {channel->channel_id, channel->value_type};
    for (uint8_t i = 0; i < 2; i++) {
      schema ^= (uint16_t)item[i] << 8;
      for (uint8_t bit = 0; bit < 8; bit++)
        schema = (schema & 0x8000) ? (uint16_t)((schema << 1) ^ 0x1021) : (uint16_t)(schema << 1);
    }
  }
  return schema;
}

size_t MY_HOME_LINK_Model::buildStatePayload(uint32_t peer_id, uint8_t *out, size_t max_length) {
  if (max_length < 1) return 0;
  size_t offset = 1;
  uint8_t count = 0;
  for (uint16_t id = 1; id <= 255; id++) {
    MyHomeLinkChannel *channel = findChannel(peer_id, (uint8_t)id, 1);
    if (!channel) continue;
    if (!channel->has_value) {
      String value = getLocalVal(String(channel->address));
      if (value.length()) {
        copyText(channel->value, sizeof(channel->value), value);
        channel->has_value = true;
      }
    }
    if (!channel->has_value || offset + 3 > max_length) continue;
    out[offset++] = channel->channel_id;
    out[offset++] = channel->value_type;
    out[offset++] = 1; // valid

    if (channel->value_type == LINK_VALUE_BOOL) {
      if (offset + 1 > max_length) return 0;
      out[offset++] = StringToInt(String(channel->value)) != 0 ? 1 : 0;
    } else if (channel->value_type == LINK_VALUE_TEXT) {
      size_t length = min((size_t)23, strlen(channel->value));
      if (offset + 1 + length > max_length) return 0;
      out[offset++] = (uint8_t)length;
      memcpy(out + offset, channel->value, length);
      offset += length;
    } else {
      if (offset + 4 > max_length) return 0;
      int32_t value = channel->value_type == LINK_VALUE_CENTI
                          ? (int32_t)roundf(StringToFloat(String(channel->value)) * 100.0f)
                          : (int32_t)strtol(channel->value, nullptr, 10);
      putU32(out, offset, (uint32_t)value);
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
    } else if (value_type == LINK_VALUE_TEXT) {
      if (offset + 1 > payload_length) return false;
      uint8_t length = payload[offset++];
      if (length > 23 || offset + length > payload_length) return false;
      offset += length;
    } else if (value_type == LINK_VALUE_INT32 || value_type == LINK_VALUE_CENTI) {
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
    String value;
    if (value_type == LINK_VALUE_BOOL) {
      value = payload[offset++] ? "255" : "0";
    } else if (value_type == LINK_VALUE_TEXT) {
      uint8_t length = payload[offset++];
      char text[24];
      memcpy(text, payload + offset, length);
      text[length] = 0;
      offset += length;
      value = text;
    } else {
      int32_t raw = (int32_t)getU32(payload, offset);
      offset += 4;
      value = value_type == LINK_VALUE_CENTI ? String((float)raw / 100.0f, 2) : String(raw);
    }
    channel->last_update = millis();
    if (!quality) continue;
    if (channel->has_value && value == channel->value) continue;
    copyText(channel->value, sizeof(channel->value), value);
    channel->has_value = true;
    publishing_remote = true;
    String address = String(channel->address);
    if (address.startsWith("l") && address.length() > 1)
      ModelSetLocalStart(address.substring(1), value);
    publishing_remote = false;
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
  if (transport == LINK_TRANSPORT_UDP) {
    peer.last_udp_seen = now;
    peer.last_udp_boot = frame_boot;
    peer.last_udp_sequence = frame_sequence;
  } else {
    peer.last_mqtt_seen = now;
    peer.last_mqtt_boot = frame_boot;
    peer.last_mqtt_sequence = frame_sequence;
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

  bool newer = peer.last_applied_boot != frame_boot || frame_sequence > peer.last_applied_sequence;
  if (apply && newer) {
    applyStatePayload(peer.node_id, payload, payload_length);
    peer.last_applied_boot = frame_boot;
    peer.last_applied_sequence = frame_sequence;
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
  if (transport == LINK_TRANSPORT_UDP) peer->ip = remote_ip;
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
    if (!peer.used) continue;
    bool udp_due = peer.udp_enabled && now - peer.last_tx >= (uint32_t)state_interval * 1000UL;
    bool mqtt_due = mqtt_backup && peer.mqtt_enabled &&
                    now - peer.last_mqtt_tx >= (uint32_t)mqtt_interval * 1000UL;
    if (!udp_due && !mqtt_due) continue;
    size_t payload_length = buildStatePayload(peer.node_id, payload, sizeof(payload));
    if (!payload_length) continue;
    size_t frame_length = buildFrame(LINK_PACKET_STATE, peer.node_id,
                                     channelSchema(peer.node_id, 1), payload,
                                     payload_length, packet);
    if (!frame_length) continue;
    if (udp_due) {
      sendUdp(peer.ip, packet, frame_length);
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
    ModelSetLocalStart(prefix + ".transport", transportName(peer.active_transport));
    ModelSetLocalStart(prefix + ".compatible", peer.compatible ? "255" : "0");
  }
}

void MY_HOME_LINK_Model::maintainPeers() {
  uint32_t now = millis();
  for (uint8_t i = 0; i < MY_HOME_LINK_MAX_PEERS; i++) {
    MyHomeLinkPeer &peer = peers[i];
    if (!peer.used) continue;
    uint32_t newest = max(peer.last_udp_seen, peer.last_mqtt_seen);
    bool online = newest && now - newest <= (uint32_t)offline_timeout * 1000UL;
    if (online != peer.online) {
      peer.online = online;
      if (!online) peer.active_transport = LINK_TRANSPORT_NONE;
      publishPeerStatus(peer, true);
    }
    bool udp_fresh = peer.last_udp_seen && now - peer.last_udp_seen <= (uint32_t)udp_failover_timeout * 1000UL;
    bool mqtt_fresh = peer.last_mqtt_seen && now - peer.last_mqtt_seen <= (uint32_t)offline_timeout * 1000UL;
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
    if (!channel.used || channel.direction != 1 || addr != channel.address) continue;
    if (!channel.has_value || val != channel.value) {
      copyText(channel.value, sizeof(channel.value), val);
      channel.has_value = true;
      channel.last_update = millis();
    }
  }
}

bool MY_HOME_LINK_Model::saveChannelFromHttp() {
  uint32_t peer_id = parseU32(server.arg("peer_id"));
  int channel_id = StringToInt(server.arg("channel_id"));
  int direction = StringToInt(server.arg("direction"));
  int value_type = StringToInt(server.arg("value_type"));
  String address = server.arg("address");
  if (!findPeer(peer_id) || channel_id < 1 || channel_id > 255 || direction < 0 || direction > 1 ||
      value_type < 0 || value_type > 3 || !address.startsWith("l") || address.length() >= sizeof(channels[0].address))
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
  channel->used = true;
  channel->peer_id = peer_id;
  channel->channel_id = (uint8_t)channel_id;
  channel->direction = (uint8_t)direction;
  channel->value_type = (uint8_t)value_type;
  copyText(channel->address, sizeof(channel->address), address);
  return save();
}

bool MY_HOME_LINK_Model::removeChannelFromHttp() {
  uint32_t peer_id = parseU32(server.arg("peer_id"));
  int channel_id = StringToInt(server.arg("channel_id"));
  int direction = StringToInt(server.arg("direction"));
  MyHomeLinkChannel *channel = findChannel(peer_id, (uint8_t)channel_id, (uint8_t)direction);
  if (!channel) return false;
  *channel = MyHomeLinkChannel();
  return save();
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
      if (saveChannelFromHttp()) root["msg"] = "Channel saved";
      else root["err"] = "Invalid channel configuration";
    } else if (command == 5) {
      if (removeChannelFromHttp()) root["msg"] = "Channel removed";
      else root["err"] = "Channel not found";
    }
  }

  if (server.hasArg("save_settings")) {
    if (server.hasArg("node_name")) copyText(node_name, sizeof(node_name), server.arg("node_name"));
    node_role = constrain(StringToInt(server.arg("node_role")), 0, 3);
    state_interval = constrain(StringToInt(server.arg("state_interval")), 1, 3600);
    mqtt_interval = constrain(StringToInt(server.arg("mqtt_interval")), 1, 3600);
    udp_failover_timeout = constrain(StringToInt(server.arg("udp_failover_timeout")), 3, 3600);
    offline_timeout = constrain(StringToInt(server.arg("offline_timeout")), (int)udp_failover_timeout, 7200);
    mqtt_backup = server.hasArg("mqtt_backup") && StringToInt(server.arg("mqtt_backup")) != 0;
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
    item["ip"] = ipToString(peer.ip);
    item["online"] = peer.online;
    item["transport"] = transportName(peer.active_transport);
    item["compatible"] = peer.compatible;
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

  JsonArray channel_array = root.createNestedArray("channels");
  for (uint8_t i = 0; i < MY_HOME_LINK_MAX_CHANNELS; i++) {
    if (!channels[i].used) continue;
    JsonObject item = channel_array.createNestedObject();
    item["channel_id"] = channels[i].channel_id;
    item["peer_id"] = String(channels[i].peer_id);
    item["direction"] = channels[i].direction;
    item["direction_text"] = channels[i].direction ? "Transmit" : "Receive";
    item["value_type"] = channels[i].value_type;
    item["address"] = channels[i].address;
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
  status["type"] = "out.text";
  status["val"] = status_message;
  JsonObject peers_value = values.createNestedObject();
  peers_value["code"] = url + ".peers";
  peers_value["type"] = "out.text";
  uint8_t count = 0;
  for (uint8_t i = 0; i < MY_HOME_LINK_MAX_PEERS; i++) if (peers[i].used) count++;
  peers_value["val"] = count;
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

void MY_HOME_LINK_Model_init() {
  addModel(new MY_HOME_LINK_Model());
}

#endif
