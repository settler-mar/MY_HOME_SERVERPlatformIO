#ifndef MY_HOME_LINK_EDIT_H
#define MY_HOME_LINK_EDIT_H

static bool linkNumber(const String &text, uint32_t limit, uint32_t &value) {
  if (!text.length()) return false;
  value = 0;
  for (size_t i = 0; i < text.length(); i++) {
    uint8_t digit = text[i] - '0';
    if (digit > 9 || digit > limit || value > (limit - digit) / 10) return false;
    value = value * 10 + digit;
  }
  return true;
}

static bool sameLinkRoute(const MyHomeLinkChannel &a, const MyHomeLinkChannel &b) {
  return a.used && b.used && a.peer_id == b.peer_id && a.channel_id == b.channel_id &&
         a.direction == b.direction && a.value_type == b.value_type &&
         a.address == b.address && a.bridge_address == b.bridge_address &&
         a.command_address == b.command_address;
}

String MY_HOME_LINK_Model::channelCode(const MyHomeLinkChannel &channel, uint8_t slot) {
  if (channel.code_suffix == 4 || channel.address[0] != 'l')
    return url + ".channel." + String(slot);
  String code = channel.address.text().substring(1);
  if (channel.code_suffix) {
    code += channel.code_suffix == 1 ? ".rx" : channel.code_suffix == 2 ? ".tx" : ".io";
    code.replace("BOILER_TRANSPORT", "boiler_transport");
  }
  return code;
}

bool MY_HOME_LINK_Model::prepareChannels(MyHomeLinkChannel *table, bool legacy) {
  for (uint8_t i = 0; i < MY_HOME_LINK_MAX_CHANNELS; i++) {
    MyHomeLinkChannel &c = table[i];
    if (!c.used || c.address[0] != 'l') continue;
    const String address = c.address.text();
    if (address.length() != c.address.length()) return false;
    const char *canonical = LocalAddress::canonicalAlias(address.c_str());
    if (canonical != address.c_str() && !c.address.set(canonical)) return false;
  }
  for (uint8_t i = 0; i < MY_HOME_LINK_MAX_CHANNELS; i++) {
    MyHomeLinkChannel &c = table[i];
    if (!c.used) continue;
    if (!c.channel_id || c.value_type > LINK_VALUE_BOOL || c.direction > 2 ||
        !c.address[1] || (c.peer_id && (!findPeer(c.peer_id) || c.direction == 2))) return false;
#if MY_HOME_LINK_MQTT_ONLY_CHANNELS
    if (c.address[0] != 'l' && c.address[0] != 'm') return false;
    if (!c.peer_id && (!c.bridge_address[0] || (c.direction != 1 && c.address[0] != 'l') ||
        (c.direction == 2 && !c.command_address[0]))) return false;
#else
    if (!c.peer_id || c.address[0] != 'l' || c.bridge_address[0] || c.command_address[0]) return false;
#endif
    String local = c.address.text();
    if (local.length() != c.address.length()) return false;
    for (const SignalAddress *route : {&c.address, &c.bridge_address, &c.command_address}) {
      if (route->empty()) continue;
      if (route != &c.address && !route->mqtt()) return false;
      String text = route->text();
      if (text.length() != route->length() || text.length() < 2 || text.startsWith("mmh/link/")) return false;
      for (size_t k = 1; k < text.length(); k++)
        if ((uint8_t)text[k] < 32 || (text[0] == 'l' && text[k] == ' ')) return false;
    }
    size_t bytes = HEADER_SIZE + MAC_SIZE + 1;
    bool shared = false;
    for (uint8_t j = 0; j < MY_HOME_LINK_MAX_CHANNELS; j++) {
      const MyHomeLinkChannel &other = table[j];
      if (!other.used) continue;
      if (other.peer_id == c.peer_id && other.direction == c.direction) {
        if (i != j && c.channel_id == other.channel_id) return false;
        bytes += other.value_type == LINK_VALUE_BOOL ? 4 : other.value_type == LINK_VALUE_CENTI ? 5 : 7;
      }
      if (i == j || c.address[0] != 'l') continue;
      if (other.address == c.address) {
        if (other.value_type != c.value_type || (other.direction != 1 && c.direction != 1)) return false;
        if (other.direction != c.direction && other.peer_id == c.peer_id) shared = true;
      }
    }
    if (c.peer_id && bytes > MY_HOME_LINK_PACKET_SIZE) return false;
    if (legacy || c.code_suffix == 255) {
      bool suffix = c.direction == 2 || (legacy && shared) ||
                    local.startsWith("lboiler_transport") || local.startsWith("lfloor_heating.");
      c.code_suffix = c.address[0] != 'l' ? 4 : suffix ? c.direction + 1 : 0;
    }
    if (c.code_suffix > 4 || (c.code_suffix && c.code_suffix < 4 && c.code_suffix != c.direction + 1))
      return false;
  }
  // Сначала учитываем закреплённые коды. Новый маршрут получает свободный код.
  for (uint8_t i = 0; i < MY_HOME_LINK_MAX_CHANNELS; i++) {
    MyHomeLinkChannel &c = table[i];
    if (!c.used) continue;
    bool added = table != channels && !sameLinkRoute(c, channels[i]);
    for (;;) {
      String code = channelCode(c, i);
      if (!code.length() || (code.startsWith("my_home_link.") && c.code_suffix != 4)) return false;
      bool collision = false;
      for (uint8_t j = 0; j < MY_HOME_LINK_MAX_CHANNELS; j++) {
        const MyHomeLinkChannel &other = table[j];
        if (i == j || !other.used) continue;
        if (other.direction != 1 && other.address[0] == 'l' &&
            (code == other.address.text().substring(1) + ".quality" ||
             c.address.matches(other.address.text() + ".quality"))) return false;
        if (table != channels && j > i && !sameLinkRoute(other, channels[j])) continue;
        if (code == channelCode(other, j)) collision = true;
      }
      if (!collision) break;
      if (!added || c.code_suffix == 4) return false;
      c.code_suffix = c.code_suffix ? 4 : c.direction + 1;
    }
  }
  return true;
}

// После восстановления .bak номер записи может повториться.
String MY_HOME_LINK_Model::revisionToken() {
  return String(boot_id) + "-" + String(revision);
}

bool MY_HOME_LINK_Model::linkRevision() {
  String token = revisionToken();
  return token.length() && server.arg("link_revision") == token;
}

bool MY_HOME_LINK_Model::editChannels(uint8_t command, int *error) {
  if (error) *error = 400;
  status_message = "Invalid channel request";
  if (!linkRevision()) {
    if (error) *error = 409;
    status_message = "Link configuration changed. Reload the page";
    return false;
  }
  MyHomeLinkChannel staged[MY_HOME_LINK_MAX_CHANNELS];
  uint32_t occupied = 0, seen = 0, deleted = 0, count = 1, omit_peer = 0;
  bool batch = command == 7;
  if (batch) {
    if (!linkNumber(server.arg("row_count"), MY_HOME_LINK_MAX_CHANNELS, count) ||
        !linkNumber(server.arg("deleted_mask"), 0xFFFFFF, deleted) ||
        server.arg("operation") != (count ? "replace" : "clear") || (!count && !deleted)) return false;
  }
  for (uint8_t i = 0; i < MY_HOME_LINK_MAX_CHANNELS; i++) {
    if (!channels[i].used) continue;
    occupied |= 1UL << i;
    if (!batch) {
      const MyHomeLinkChannel &old = channels[i];
      MyHomeLinkChannel &c = staged[i];
      c.used = true;
      c.peer_id = old.peer_id;
      c.channel_id = old.channel_id;
      c.direction = old.direction;
      c.value_type = old.value_type;
      c.code_suffix = old.code_suffix;
      c.address = old.address;
      c.bridge_address = old.bridge_address;
      c.command_address = old.command_address;
      if (!sameLinkRoute(c, old)) return false;
    }
  }
  if (command == 3) {
    if (!linkNumber(server.arg("node_id"), UINT32_MAX, omit_peer) || !omit_peer || !findPeer(omit_peer))
      return false;
    for (const auto &c : staged)
      if (c.used && c.peer_id == omit_peer) {
        status_message = "Remove linked channels first";
        return false;
      }
    count = 0;
  }
  int pos = 0;
  bool valid = true;
  auto field = [&](const char *name) -> String {
    if (!batch) return server.arg(name);
    while (pos < server.args()) {
      String key = server.argName(pos);
      int index = pos++;
      if (key == "command" || key == "link_revision" || key == "row_count" ||
          key == "deleted_mask" || key == "operation") continue;
      if (key == name) return server.arg(index);
      break;
    }
    valid = false;
    return String();
  };
  for (uint8_t row = 0; row < count; row++) {
    String slot_text = batch ? field("channel_slot") : server.arg("slot");
    String action = batch ? field("channel_action") : server.arg("operation");
    if (!batch && command == 4 && !action.length()) action = "add";
    if (!batch && command == 5) action = "delete";
    uint32_t slot = 0, peer, id, dir, type;
    bool add = action == "add";
    if (add) {
      if (slot_text != "new" && (batch || slot_text.length())) return false;
      while (slot < MY_HOME_LINK_MAX_CHANNELS && (channels[slot].used || staged[slot].used)) slot++;
      if (slot == MY_HOME_LINK_MAX_CHANNELS) return false;
    } else {
      if (action != "edit" && !(batch && action == "keep") && command != 5) return false;
      if (!linkNumber(slot_text, MY_HOME_LINK_MAX_CHANNELS - 1, slot) ||
          !channels[slot].used || ((seen | deleted) & (1UL << slot))) return false;
      seen |= 1UL << slot;
    }
    if (!linkNumber(field(batch ? "channel" : "peer_id"), UINT32_MAX, peer) ||
        !linkNumber(field(batch ? "channel_channel_id" : "channel_id"), 255, id) || !id ||
        !linkNumber(field(batch ? "channel_direction" : "direction"), 2, dir)) return false;
    const MyHomeLinkChannel &old = channels[slot];
    if (add && findChannel(peer, id, dir)) return false;
    if (!add && (peer != old.peer_id || id != old.channel_id || dir != old.direction)) return false;
    MyHomeLinkChannel &c = staged[slot];
    c = MyHomeLinkChannel();
    if (command == 5) continue;
    if (!linkNumber(field(batch ? "channel_value_type" : "value_type"), LINK_VALUE_BOOL, type)) return false;
    String address = field(batch ? "channel_address" : "address");
    if (!batch && server.arg("source_type") == "1") address = "m" + server.arg("ha_topic");
    String bridge, target;
#if MY_HOME_LINK_MQTT_ONLY_CHANNELS
    bridge = field(batch ? "channel_bridge_address" : "bridge_address");
    target = field(batch ? "channel_command_address" : "command_address");
#endif
    if (!valid || address.length() < 2 || address.length() >= sizeof(MyHomeLinkStoredChannel::address) ||
        bridge.length() >= sizeof(MyHomeLinkStoredChannel::bridge_address) || target.length() >= sizeof(MyHomeLinkStoredChannel::command_address) ||
        strlen(address.c_str()) != address.length() || (bridge.length() && strlen(bridge.c_str()) != bridge.length()) ||
        (target.length() && strlen(target.c_str()) != target.length())) return false;
    c.used = true;
    c.peer_id = peer;
    c.channel_id = id;
    c.direction = dir;
    c.value_type = type;
    if (!c.address.set(LocalAddress::canonicalAlias(address.c_str())) || !c.bridge_address.set(bridge) || !c.command_address.set(target)) return false;
    bool same = sameLinkRoute(c, old);
    if (!same && action == "keep") return false;
    c.code_suffix = same ? old.code_suffix : 255;
  }
  if (batch && (seen | deleted) != occupied) return false;
  if (batch) {
    int columns = MY_HOME_LINK_MQTT_ONLY_CHANNELS ? 9 : 7;
    if (server.args() != 5 + columns * (int)count) return false;
  }
  if (!prepareChannels(staged, false)) return false;
  uint32_t changed = 0;
  for (uint8_t i = 0; i < MY_HOME_LINK_MAX_CHANNELS; i++) {
    if (!channels[i].used && !staged[i].used) continue;
    if (!sameLinkRoute(channels[i], staged[i]) || channels[i].code_suffix != staged[i].code_suffix)
      changed |= 1UL << i;
  }
  if (!changed && !omit_peer && revision > 1 && !backup_loaded) {
    status_message = "Link configuration unchanged";
    return true;
  }
  if (!save(staged, omit_peer)) {
    if (error) *error = 500;
    status_message = "Failed to save Link configuration";
    return false;
  }
  {
#ifdef ESP32
    std::lock_guard<std::recursive_mutex> lock(channel_mutex);
#endif
    for (uint8_t i = 0; i < MY_HOME_LINK_MAX_CHANNELS; i++) {
      if (changed & (1UL << i)) channels[i] = std::move(staged[i]);
    }
    if (omit_peer) removePeer(omit_peer);
  }
  mqttRequestTopics();
  status_message = "Link configuration saved";
  return true;
}
#endif
