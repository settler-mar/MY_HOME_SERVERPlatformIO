#pragma once

// Формат 6 сохраняет слот даже при удалении предыдущей строки.
struct __attribute__((packed)) MyHomeLinkStoredChannelV6 {
  MyHomeLinkStoredChannel channel;
  uint8_t slot;
  uint8_t code_suffix;
};

// Формат 7. За строкой идут три адреса. 0 — пусто, 1 — uint32 ID, иначе длина блока внешнего адреса.
struct __attribute__((packed)) MyHomeLinkStoredChannelV7 {
  uint32_t peer_id;
  uint8_t channel_id;
  uint8_t direction;
  uint8_t value_type;
  uint8_t slot;
  uint8_t code_suffix;
};

bool MY_HOME_LINK_Model::load() {
  backup_loaded = false;
  if (loadPath("/config/" + url + ".bin"))
    return true;
  if (loadPath("/config/" + url + ".bak")) {
    backup_loaded = true;
    status_message = "Link config restored from backup";
    return true;
  }
  for (uint8_t i = 0; i < MY_HOME_LINK_MAX_PEERS; i++) peers[i] = MyHomeLinkPeer();
  for (uint8_t i = 0; i < MY_HOME_LINK_MAX_CHANNELS; i++) channels[i] = MyHomeLinkChannel();
  return false;
}

bool MY_HOME_LINK_Model::loadPath(const String& path) {
  File file = FileFS.open(path, "r");
  if (!file) return false;
  uint16_t config_crc = 0xFFFF;
  auto readRecord = [&](void *record, size_t length) {
    uint8_t *data = (uint8_t *)record;
    if (file.read(data, length) != length) return false;
    config_crc = crc16Update(config_crc, data, length);
    return true;
  };
  MyHomeLinkStoredHeader header;
  uint16_t stored_crc;
  if (!readRecord(&header, sizeof(header)) ||
      header.magic != 0x4D484C43UL || header.version < 2 || header.version > 7 ||
      header.peer_count > MY_HOME_LINK_MAX_PEERS || header.channel_count > MY_HOME_LINK_MAX_CHANNELS ||
      !memchr(header.node_name, 0, sizeof(header.node_name)) ||
      file.read((uint8_t *)&stored_crc, sizeof(stored_crc)) != sizeof(stored_crc)) {
    status_message = "Link config requires re-pairing";
    return false;
  }

  uint32_t stored_revision = 1;
  if (header.version >= 6 && (!readRecord(&stored_revision, sizeof(stored_revision)) || !stored_revision))
    return false;
  for (uint8_t i = 0; i < MY_HOME_LINK_MAX_PEERS; i++) peers[i] = MyHomeLinkPeer();
  for (uint8_t i = 0; i < MY_HOME_LINK_MAX_CHANNELS; i++) channels[i] = MyHomeLinkChannel();
  for (uint8_t i = 0; i < header.peer_count; i++) {
    MyHomeLinkStoredPeer stored;
    if (!readRecord(&stored, sizeof(stored)) || !stored.node_id || stored.node_id == node_id ||
        findPeer(stored.node_id) || !hasKey(stored.key) || !memchr(stored.name, 0, sizeof(stored.name)))
      return false;
    MyHomeLinkPeer &peer = peers[i];
    peer.used = true;
    peer.node_id = stored.node_id;
    memcpy(peer.uid, stored.uid, sizeof(peer.uid));
    memcpy(peer.key, stored.key, sizeof(peer.key));
    copyText(peer.name, sizeof(peer.name), stored.name);
    peer.role = stored.role <= LINK_ROLE_ROOM_SENSOR ? stored.role : LINK_ROLE_GENERIC;
    peer.udp_enabled = (stored.flags & 1) != 0;
    peer.mqtt_enabled = (stored.flags & 2) != 0;
    peer.ip = ipToU32(IPAddress(stored.ip[0], stored.ip[1], stored.ip[2], stored.ip[3]));
  }

  // В форматах 2–5 поля идут в том же порядке. Недостающие поля остаются пустыми.
  size_t row_size = sizeof(MyHomeLinkStoredChannelV6);
  if (header.version == 2) row_size = sizeof(MyHomeLinkStoredChannelV2);
  if (header.version == 3) row_size = sizeof(MyHomeLinkStoredChannelV3);
  if (header.version == 4) row_size = sizeof(MyHomeLinkStoredChannelV4);
  if (header.version == 5) row_size = sizeof(MyHomeLinkStoredChannel);
  auto readAddress = [&](SignalAddress &target, size_t capacity) {
    uint8_t size;
    if (!readRecord(&size, 1)) return false;
    if (!size) return true;
    if (size == 1) {
      uint32_t id;
      char local[40];
      if (!readRecord(&id, sizeof(id)) || !LocalAddress::addressToLocal(id, local, sizeof(local)) ||
          strlen(local) >= capacity || LocalAddress::parseLocal(local, true) != id) return false;
      return target.setKnownId(id);
    }
    uint8_t data[3 + (14 * 63 + 7) / 8];
    SignalAddress packed;
    if (size > sizeof(data) || !readRecord(data, size) ||
        !packed.loadPacked(data, size) || packed.length() >= capacity) return false;
    String text = packed.text();
    if (text.length() != packed.length() || memchr(text.c_str(), 0, text.length())) return false;
    uint32_t id = LocalAddress::parseLocal(text.c_str(), true);
    if (id) return target.setKnownId(id);
    target = std::move(packed);
    return true;
  };
  auto importAddress = [](SignalAddress &target, const char *name, size_t capacity) {
    if (!memchr(name, 0, capacity)) return false;
    String text(name);
    return text.length() == strlen(name) && target.set(text);
  };
  for (uint8_t i = 0; i < header.channel_count; i++) {
    MyHomeLinkStoredChannelV7 row = {};
    MyHomeLinkStoredChannelV6 legacy = {};
    if (header.version == 7) {
      if (!readRecord(&row, sizeof(row))) return false;
    } else {
      legacy.slot = i;
      if (!readRecord(&legacy, row_size)) return false;
      row = {legacy.channel.peer_id, legacy.channel.channel_id, legacy.channel.direction,
             legacy.channel.value_type, legacy.slot, legacy.code_suffix};
    }
    if (row.slot >= MY_HOME_LINK_MAX_CHANNELS || channels[row.slot].used || row.code_suffix > 4)
      return false;
    MyHomeLinkChannel &channel = channels[row.slot];
    channel.used = true;
    channel.peer_id = row.peer_id;
    channel.channel_id = row.channel_id;
    channel.direction = row.direction;
    channel.value_type = row.value_type;
    channel.code_suffix = row.code_suffix;
    const MyHomeLinkStoredChannel &old = legacy.channel;
    if (header.version == 7) {
      if (!readAddress(channel.address, sizeof(old.address)) ||
          !readAddress(channel.bridge_address, sizeof(old.bridge_address)) ||
          !readAddress(channel.command_address, sizeof(old.command_address))) return false;
    } else if (!importAddress(channel.address, old.address, sizeof(old.address)) ||
               !importAddress(channel.bridge_address, old.bridge_address, header.version == 3 ? 40 : sizeof(old.bridge_address)) ||
               !importAddress(channel.command_address, old.command_address, sizeof(old.command_address))) return false;
  }
  if (file.position() != file.size() || config_crc != stored_crc) {
    status_message = "Link config CRC error";
    return false;
  }
  file.close();
  if (!prepareChannels(channels, header.version < 6)) return false;
  revision = stored_revision;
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
  resetRuntime();
  return true;
}

bool MY_HOME_LINK_Model::save(const MyHomeLinkChannel *table, uint32_t omit_peer,
                              const MyHomeLinkStoredHeader *settings,
                              const MyHomeLinkPeer *pending, int slot) {
  if (!table) table = channels;
  if (revision == UINT32_MAX) return false;
  uint32_t next_revision = revision + 1;
  MyHomeLinkStoredHeader header = {};
  if (settings) header = *settings;
  else {
    header.node_role = node_role;
    header.mqtt_backup = mqtt_backup ? 1 : 0;
    header.udp_port = udp_port;
    header.state_interval = state_interval;
    header.mqtt_interval = mqtt_interval;
    header.udp_failover_timeout = udp_failover_timeout;
    header.offline_timeout = offline_timeout;
    copyText(header.node_name, sizeof(header.node_name), node_name);
  }
  header.magic = 0x4D484C43UL;
  header.version = 7;
  for (uint8_t i = 0; i < MY_HOME_LINK_MAX_PEERS; i++)
    if (i == slot || (peers[i].used && peers[i].node_id != omit_peer)) header.peer_count++;
  for (uint8_t i = 0; i < MY_HOME_LINK_MAX_CHANNELS; i++)
    if (table[i].used) header.channel_count++;

  String path = "/config/" + url + ".bin";
  String temporary = "/config/" + url + ".tmp";
  String backup = "/config/" + url + ".bak";
  if (path.length() != url.length() + sizeof("/config/.bin") - 1 || temporary.length() != path.length() ||
      backup.length() != path.length()) return false;
  FileFS.remove(temporary);
  File file = FileFS.open(temporary, "w");
  if (!file) return false;
  uint16_t config_crc = 0xFFFF;
  auto writeRecord = [&](const void *record, size_t length) {
    const uint8_t *data = (const uint8_t *)record;
    if (file.write(data, length) != length) return false;
    config_crc = crc16Update(config_crc, data, length);
    return true;
  };
  if (!writeRecord(&header, sizeof(header)) ||
      file.write((const uint8_t *)&config_crc, sizeof(config_crc)) != sizeof(config_crc) ||
      !writeRecord(&next_revision, sizeof(next_revision))) return false;
  for (uint8_t i = 0; i < MY_HOME_LINK_MAX_PEERS; i++) {
    const MyHomeLinkPeer &peer = i == slot ? *pending : peers[i];
    if (!peer.used || peer.node_id == omit_peer) continue;
    MyHomeLinkStoredPeer stored = {};
    stored.node_id = peer.node_id;
    memcpy(stored.uid, peer.uid, sizeof(stored.uid));
    memcpy(stored.key, peer.key, sizeof(stored.key));
    copyText(stored.name, sizeof(stored.name), peer.name);
    stored.role = peer.role;
    stored.flags = (peer.udp_enabled ? 1 : 0) | (peer.mqtt_enabled ? 2 : 0);
    IPAddress peer_ip = u32ToIp(peer.ip);
    for (uint8_t j = 0; j < 4; j++) stored.ip[j] = peer_ip[j];
    if (!writeRecord(&stored, sizeof(stored))) return false;
  }
  size_t length = sizeof(header) + sizeof(config_crc) + sizeof(next_revision) +
                  header.peer_count * sizeof(MyHomeLinkStoredPeer);
  auto writeAddress = [&](const SignalAddress &address, size_t capacity) {
    if (address.length() >= capacity || address.packedSize() > 255) return false;
    uint32_t id = address.localId();
    uint8_t size = id ? 1 : address.packedSize();
    length += 1 + (id ? sizeof(id) : size);
    if (!writeRecord(&size, 1)) return false;
    if (id) return writeRecord(&id, sizeof(id));
    return !size || writeRecord(address.packedData(), size);
  };
  for (uint8_t i = 0; i < MY_HOME_LINK_MAX_CHANNELS; i++) {
    const MyHomeLinkChannel &channel = table[i];
    if (!channel.used) continue;
    MyHomeLinkStoredChannelV7 row = {channel.peer_id, channel.channel_id, channel.direction,
                                    channel.value_type, i, channel.code_suffix};
    if (!writeRecord(&row, sizeof(row)) ||
        !writeAddress(channel.address, sizeof(MyHomeLinkStoredChannel::address)) ||
        !writeAddress(channel.bridge_address, sizeof(MyHomeLinkStoredChannel::bridge_address)) ||
        !writeAddress(channel.command_address, sizeof(MyHomeLinkStoredChannel::command_address))) return false;
    length += sizeof(row);
  }
  if (!file.seek(sizeof(header)) ||
      file.write((const uint8_t *)&config_crc, sizeof(config_crc)) != sizeof(config_crc)) return false;
  file.flush();
  file.close();

  // Повторное чтение не меняет рабочие каналы.
  file = FileFS.open(temporary, "r");
  uint16_t stored_crc;
  if (!file || file.size() != length || file.read((uint8_t *)&header, sizeof(header)) != sizeof(header) ||
      file.read((uint8_t *)&stored_crc, sizeof(stored_crc)) != sizeof(stored_crc) ||
      stored_crc != config_crc) return false;
  uint16_t check_crc = crc16Update(0xFFFF, (const uint8_t *)&header, sizeof(header));
  uint8_t buffer[128];
  size_t remaining = length - sizeof(header) - sizeof(stored_crc);
  while (remaining) {
    size_t count = min(sizeof(buffer), remaining);
    if (file.read(buffer, count) != count) return false;
    check_crc = crc16Update(check_crc, buffer, count);
    remaining -= count;
  }
  file.close();
  if (check_crc != config_crc) return false;

  // После загрузки из .bak нельзя заменять его повреждённым .bin.
  if (FileFS.exists(path)) {
    if (backup_loaded) {
      if (!FileFS.remove(path)) return false;
    } else {
      if (FileFS.exists(backup) && !FileFS.remove(backup)) return false;
      if (!FileFS.rename(path, backup)) return false;
      backup_loaded = true;
    }
  }
  if (!FileFS.rename(temporary, path)) return false;
  backup_loaded = false;
  revision = next_revision;
  return true;
}
