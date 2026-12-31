#ifndef MY_485_BIND_H
#define MY_485_BIND_H

// Поток binding'а новых устройств RS-485 (curtain / air_control):
// широковещательный GET_ID → приём UID → SET_ID по выбранному адресу.
// Включается из my_485.h ПОСЛЕ объявления MY_485_Model.

void MY_485_Model::mode_waiting_for_new() {
  static unsigned long last_check = 0;
  const unsigned long now = millis();

  if (now - waiting_mode_start >= 90000UL) {
    mode = 0;
    pending_bind_uid = "";
    pending_bind_address = 0;
    status_message = "Bind mode expired";
    save();
    return;
  }

  if (pending_bind_address != 0) {
    if (bind_waiting_to_send) {
      if (now - pending_bind_since < 300UL) return;
      sendCommandBroadcast("SET_ID " + String(pending_bind_address) + " UID=" + pending_bind_uid);
      bind_waiting_to_send = false;
      pending_bind_since = millis();
    } else if (now - pending_bind_since > (unsigned long)response_timeout) {
      status_message = "Bind address assignment timeout";
      pending_bind_uid = "";
      pending_bind_address = 0;
    }
    return;
  }

  if (now - last_check < 2000) return;
  last_check = now;

  // Устройства без адреса отвечают на GET_ID broadcast своими UID/TYPE/FW.
  sendCommandBroadcast("GET_ID");
  status_message = "Waiting for new devices...";
}

bool MY_485_Model::validUid(const String& uid) {
  if (uid.length() == 0 || uid.length() > 32) return false;
  for (int i = 0; i < uid.length(); i++) {
    const char c = uid[i];
    const bool allowed = (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') ||
                         (c >= '0' && c <= '9') || c == '_' || c == '-';
    if (!allowed) return false;
  }
  return true;
}

void MY_485_Model::rememberDiscoveredDevice(const String& uid, uint8_t type, const String& firmware) {
  // Если UID уже в списке — обновим вместо дубликата.
  for (uint8_t i = 0; i < discovered_count; i++) {
    if (discovered_devices[i].uid == uid) {
      discovered_devices[i].device_type = type;
      discovered_devices[i].firmware = firmware;
      discovered_devices[i].last_seen = millis();
      return;
    }
  }

  if (discovered_count >= MAX_DISCOVERED_DEVICES) {
    status_message = "Bind device list is full";
    return;
  }

  RS485DiscoveredDevice& slot = discovered_devices[discovered_count++];
  slot.uid = uid;
  slot.device_type = type;
  slot.firmware = firmware;
  slot.last_seen = millis();
  status_message = "New RS-485 device found";
}

void MY_485_Model::handleBindResponse(const String& response, uint8_t response_address) {
  String id_value, type_value, uid, firmware;
  int id;
  if (!getResponseField(response, "ID",   id_value) ||
      !getResponseField(response, "TYPE", type_value) ||
      !getResponseField(response, "UID",  uid) ||
      !getResponseField(response, "FW",   firmware) ||
      !parseUInt(id_value, 0, 254, id) || !validUid(uid))
    return;

  uint8_t type;
  if      (type_value == "curtain")     type = RS485_DEVICE_CURTAIN;
  else if (type_value == "air_control") type = RS485_DEVICE_AIR_CONTROL;
  else                                  return;

  // Фаза 1: unbound slave объявил себя (ID=0 с broadcast-адреса).
  if (id == 0 && response_address == 0) {
    rememberDiscoveredDevice(uid, type, firmware);
    return;
  }

  // Фаза 2: slave подтвердил присвоенный адрес.
  if (!bind_waiting_to_send && pending_bind_address == id && response_address == id && pending_bind_uid == uid) {
    const String default_name = (type == RS485_DEVICE_CURTAIN ? "Curtain " : "Air Control ") + String(id);
    RS485Device* dev = addDevice((uint8_t)id, type, default_name);
    if (dev) {
      dev->uid = uid;
      dev->firmware = firmware;
      // Выходим из Waiting сразу — иначе очередь команд (калибровка) не
      // обрабатывается: pollNextDevice в mode==1 не вызывается.
      mode = 0;
      clearPendingRequest();
      command_queue_head = command_queue_tail = command_queue_count = 0;
      save();
      publishCurtainDiscovery(dev);
      status_message = "RS-485 device bound to address " + String(id);
      if (type == RS485_DEVICE_CURTAIN) startCurtainCalibration(dev);
    }
    // Убираем UID из списка discovered.
    for (uint8_t i = 0; i < discovered_count; i++) {
      if (discovered_devices[i].uid != uid) continue;
      for (uint8_t j = i + 1; j < discovered_count; j++)
        discovered_devices[j - 1] = discovered_devices[j];
      discovered_count--;
      discovered_devices[discovered_count] = RS485DiscoveredDevice();
      break;
    }
    pending_bind_uid = "";
    pending_bind_address = 0;
  }
}

bool MY_485_Model::assignDiscoveredDevice(const String& uid) {
  if (mode != 1 || pending_bind_address != 0 || !validUid(uid)) return false;
#if MY_485_CUSTOM_MODBUS_ENABLED
  if (custom_read.ownsBus() || custom_read.phase == CustomModbusRead::Phase::Noise) return false;
#endif

  bool discovered = false;
  for (uint8_t i = 0; i < discovered_count; i++) {
    if (discovered_devices[i].uid == uid) { discovered = true; break; }
  }
  if (!discovered) return false;

  uint8_t free_addr;
  if (!assignFreeAddress(&free_addr) || !lockSharedBus()) return false;
#if MY_485_CUSTOM_MODBUS_ENABLED
  if (custom_read.phase == CustomModbusRead::Phase::Queued) customReadCancel();
#endif

  pending_bind_uid = uid;
  pending_bind_address = free_addr;
  bind_waiting_to_send = true;
  // BIND_START будит слэйва, если его локальный 60-с таймер истёк. Между
  // BIND_START и SET_ID даём шине освободиться — slave успевает ответить на
  // 1-2 ранних команды (хвост GET_ID + сам BIND_START).
  sendCommandBroadcast("BIND_START");
  pending_bind_since = millis();
  status_message = "Assigning RS-485 address " + String(free_addr);
  return true;
}

#endif // MY_485_BIND_H
