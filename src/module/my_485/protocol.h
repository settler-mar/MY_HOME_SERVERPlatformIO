#ifndef MY_485_PROTOCOL_H
#define MY_485_PROTOCOL_H

// ASCII-протокол RS-485 для curtain / air_control: разбор входящих строк
// формата "<addr>:OK: KEY=VAL KEY=VAL ...", публикация полученных значений,
// циклический опрос GET_STATE/GET_DIAG. Modbus-ветка для NT18B07/NT38D01
// обслуживается в my_485/nt18b07.h.
// Включается из my_485.h ПОСЛЕ объявления MY_485_Model.

namespace {

// Извлечь значение по ключу "KEY=" из строки response. Границей значения
// является любой из перечисленных end_markers, либо пробел, либо конец
// строки. Пустое значение → false. Используется вместо расписанных вручную
// indexOf-блоков для каждого T=/H=/P=/ANGLE=/STATE=/ID=.
bool my485ExtractField(const String& response, const String& key,
                       String& out, std::initializer_list<const char*> extra_markers = {}) {
  const String token = key + "=";
  const int start = response.indexOf(token);
  if (start < 0) return false;
  const int value_start = start + token.length();

  int value_end = -1;
  const int space_end = response.indexOf(' ', value_start);
  if (space_end >= 0) value_end = space_end;
  for (const char* m : extra_markers) {
    const int me = response.indexOf(m, value_start);
    if (me >= 0 && (value_end < 0 || me < value_end)) value_end = me;
  }
  if (value_end < 0) value_end = response.length();
  if (value_end <= value_start) return false;

  out = response.substring(value_start, value_end);
  out.trim();
  return out.length() > 0;
}

} // namespace

// --------------------------- Входящие сообщения из UI/MQTT ---------------------------

void MY_485_Model::dataIn(String addr, String val) {
  val.trim();

  for (RS485Device* dev = devices; dev; dev = dev->next) {
    if (dev->device_type != RS485_DEVICE_CURTAIN) continue;

    // Локальные адреса кнопок стартового экрана (виджет пишет сюда с префиксом "l").
    // После срабатывания возвращаем виджет в 0, чтобы следующий клик снова триггерил.
    const String local_base = "l" + url + ".dev" + String(dev->address);
    const String reset_base = url + ".dev" + String(dev->address);

    auto trigger = [&](const String& suffix, const char* action) -> bool {
      if (addr != local_base + suffix) return false;
      if (val == "1") queueCurtainCommand(dev->address, action);
      ModelSetLocalStart(reset_base + suffix, "0");
      return true;
    };
    if (trigger(".open",  "OPEN"))  return;
    if (trigger(".close", "CLOSE")) return;
    if (trigger(".stop",  "STOP"))  return;

    // Поле ввода позиции на стартовом экране (0..100 → SET_POS).
    if (addr == local_base + ".position") {
      int target;
      if (parseUInt(val, 0, 100, target))
        queueCurtainCommand(dev->address, "SET_POS", target);
      else
        ModelSetLocalStart(reset_base + ".position", String(dev->position));
      return;
    }

    if (dev->mqtt_prefix.length() > 0) {
      const String topic_base = "m" + dev->mqtt_prefix;
      if (addr == topic_base + "/set") {
        val.toUpperCase();
        if (!queueCurtainCommand(dev->address, val))
          to_debug(2, "MY_485: Invalid curtain MQTT command", val);
        return;
      }
      if (addr == topic_base + "/set_position") {
        int position;
        if (!parseUInt(val, 0, 100, position) ||
            !queueCurtainCommand(dev->address, "SET_POS", position))
          to_debug(2, "MY_485: Invalid curtain MQTT position", val);
        return;
      }
    }
  }
}

// --------------------------- Разбор ответов slave ---------------------------

void MY_485_Model::processCommand(String cmd) {
  cmd.trim();
  if (cmd.length() == 0) return;

  // Опциональный префикс "<addr>:" в начале строки — адрес ответившего устройства.
  uint8_t device_addr = 0;
  if (cmd[0] >= '0' && cmd[0] <= '9') {
    int addr_end = 1;
    while (addr_end < cmd.length() && cmd[addr_end] >= '0' && cmd[addr_end] <= '9') addr_end++;
    if (addr_end < cmd.length() && cmd[addr_end] == ':') {
      int parsed_address;
      if (!parseUInt(cmd.substring(0, addr_end), 0, 254, parsed_address)) return;
      device_addr = (uint8_t)parsed_address;
      cmd = cmd.substring(addr_end + 1);
      cmd.trim();
    }
  }

  if (cmd.startsWith("OK:")) {
    if (device_addr > 0 && pending_address == device_addr) pending_address = 0;
    String data = cmd.substring(3);
    data.trim();

    // Проактивный announce от slave (ID=0 с broadcast, с полями TYPE/UID/FW)
    // автоматически включает mode=1 — bind по нажатию кнопки на моторе шторы.
    const bool is_announce = mode == 0 && device_addr == 0 &&
        data.indexOf("ID=0 ") >= 0 && data.indexOf("UID=") >= 0 &&
        (data.indexOf("TYPE=curtain") >= 0 || data.indexOf("TYPE=air_control") >= 0);
    if (is_announce) {
      mode = 1;
      waiting_mode_start = millis();
      discovered_count = 0;
      pending_bind_uid = "";
      pending_bind_address = 0;
      pending_address = 0;
      command_queue_head = command_queue_tail = command_queue_count = 0;
      status_message = "Auto-bind: device announced itself";
      save();
    }

    // В bind-режиме устройство привязывается только по UID-qualified SET_ID.
    if (mode == 1 && data.indexOf("ID=") >= 0) handleBindResponse(data, device_addr);
    else                                       handleDeviceResponse(data, device_addr);
    return;
  }

  if (cmd.startsWith("ERR:")) {
    to_debug(2, "MY_485 error", cmd);
    if (device_addr > 0) {
      if (pending_address == device_addr) pending_address = 0;
      updateDeviceLastSeen(device_addr);
      RS485Device* dev = findDevice(device_addr);
      if (dev) {
        String error_code;
        dev->error = getResponseField(cmd.substring(4), "CODE", error_code) ? error_code : "UNKNOWN";
        if (dev->device_type == RS485_DEVICE_CURTAIN) publishCurtainState(dev);
      }
    }
  }
}

void MY_485_Model::handleDeviceResponse(String response, uint8_t device_addr) {
  updateDeviceLastSeen(device_addr);

  RS485Device* dev = findDevice(device_addr);
  if (dev && dev->device_type == RS485_DEVICE_CURTAIN) {
    parseCurtainState(dev, response);
    return;
  }

  // Таблица полей air_control-ответа: ключ, имя переменной, список end-markers,
  // кроме пробела/конца строки. Проходим через один my485ExtractField вместо
  // пяти повторяющихся indexOf-блоков.
  struct Field { const char* key; const char* name; std::initializer_list<const char*> markers; };
  const Field float_fields[] = {
    {"T",     "temperature", {"H=", "P="}},
    {"H",     "humidity",    {"P=", "Gas="}},
    {"P",     "pressure",    {"mmHg", "Gas="}},
    {"ANGLE", "angle",       {}},
  };
  for (const Field& f : float_fields) {
    String raw;
    if (!my485ExtractField(response, f.key, raw, f.markers)) continue;
    float v;
    if (parseFloatStrict(raw, v))
      publishDeviceData(device_addr, f.name, String(v, 1));
  }

  // Угол клапана: уникальный тем, что ключ "ANGLE=" используется и для air angle,
  // поэтому ищем после "Valve target angle" / "VALVE_ANGLE=".
  if (response.indexOf("Valve target angle") >= 0 || response.indexOf("VALVE_ANGLE=") >= 0) {
    String raw;
    if (my485ExtractField(response, "ANGLE", raw)) {
      float valve_angle;
      if (parseFloatStrict(raw, valve_angle))
        publishDeviceData(device_addr, "valve_angle", String(valve_angle, 1));
    }
  }

  // STATE= — строковое значение, с опциональной границей по '('.
  String state_raw;
  if (my485ExtractField(response, "STATE", state_raw, {"("}))
    publishDeviceData(device_addr, "valve_state", state_raw);

  // ID устройства (ответ GET_ID).
  String id_raw;
  if (my485ExtractField(response, "ID", id_raw))
    publishDeviceData(device_addr, "device_id", id_raw);
}

void MY_485_Model::publishDeviceData(uint8_t device_addr, String variable, String value) {
  RS485Device* dev = findDevice(device_addr);
  if (!dev) return;
  ModelSetLocalStart(url + ".dev" + String(device_addr) + "." + variable, value);
  if (dev->mqtt_prefix.length() > 0)
    pub_value("m" + dev->mqtt_prefix + "/" + variable, value);
}

void MY_485_Model::processIncomingData() {
  if (!active) return;

#ifdef MY_485_SERIAL
  uint8_t bytes_processed = 0;
  while (MY_485_SERIAL.available() && bytes_processed < 64) {
    const char c = MY_485_SERIAL.read();
    bytes_processed++;

    if (c == '\n' || c == '\r') {
      if (!discard_input_line && input_buffer.length() > 0) processCommand(input_buffer);
      input_buffer = "";
      discard_input_line = false;
      continue;
    }
    if (discard_input_line) continue;
    if (input_buffer.length() < 192) {
      input_buffer += c;
    } else {
      input_buffer = "";
      discard_input_line = true;
    }
  }
#endif
}

// --------------------------- Цикл опроса (не NT18B07) ---------------------------

void MY_485_Model::pollNextDevice() {
  const unsigned long now = millis();

  // Таймаут предыдущего запроса.
  if (pending_address != 0) {
    if (now - pending_since <= (unsigned long)response_timeout) return;
    RS485Device* timed_out = findDevice(pending_address);
    if (timed_out) {
      if (timed_out->missed_responses < 255) timed_out->missed_responses++;
      if (timed_out->missed_responses >= 3 && timed_out->online) {
        timed_out->online = false;
        publishCurtainAvailability(timed_out);
      }
    }
    pending_address = 0;
  }

  processQueuedCommand();
  if (pending_address != 0) return;

  // Выбираем самое просроченное устройство (кроме NT18B07/NT38D01 — у них свой loop).
  RS485Device* selected = nullptr;
  unsigned long selected_overdue = 0;
  for (RS485Device* dev = devices; dev; dev = dev->next) {
    if (!dev->active ||
        dev->device_type == RS485_DEVICE_NT18B07 ||
        dev->device_type == RS485_DEVICE_NT38D01)
      continue;
    const unsigned long interval = (dev->device_type == RS485_DEVICE_CURTAIN && dev->moving)
                                       ? 500UL
                                       : (unsigned long)polling_interval * 1000UL;
    const unsigned long elapsed = now - dev->last_poll;
    if (elapsed >= interval && (!selected || elapsed - interval > selected_overdue)) {
      selected = dev;
      selected_overdue = elapsed - interval;
    }
  }
  if (!selected) return;

  selected->last_poll = now;
  sendCommand(selected->address,
              selected->device_type == RS485_DEVICE_CURTAIN ? "GET_STATE" : "GET_DIAG");
}

#endif // MY_485_PROTOCOL_H
