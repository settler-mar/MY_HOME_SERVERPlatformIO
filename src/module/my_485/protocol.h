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

// Канал 0 обозначает позицию шторы. Номера выходов реле начинаются с 1.
void MY_485_Model::publishControlState(uint8_t address, uint8_t output,
                                       const String& name, const String& value) {
  const uint16_t previous = publishing_state;
  publishing_state = (address << 8) | output;
  ModelSetLocalStart(name, value);
  publishing_state = previous;
}

void MY_485_Model::dataIn(const String &addr, const String &val) {
#if MY_485_CUSTOM_MODBUS_ENABLED
  if (customDispatchOtherTask(addr, val)) return;
  if (customRuntimeDataIn(addr, val)) return;
#endif
  auto trimmed = [&]() {
    String result = val;
    result.trim();
    return result;
  };

  for (RS485Device* dev = devices; dev; dev = dev->next) {
    if (dev->device_type == RS485_DEVICE_RELAY) {
#ifdef MY_485_NT18B07
      const String local_base = "l" + url + ".dev" + String(localNumber(dev));
      const String reset_base = url + ".dev" + String(localNumber(dev));
      for (uint8_t channel = 0; channel < dev->relay_channel_count; channel++) {
        const String suffix = ".output" + String(channel + 1);
        if (addr == local_base + suffix) {
          if (publishing_state == ((dev->address << 8) | (channel + 1))) return;
          int state;
          if (parseUInt(trimmed(), 0, 1, state) && nt18b07_request == NT18B07_REQUEST_NONE && mode == 0)
            relayStartWrite(dev->address, channel, state != 0);
          publishControlState(dev->address, channel + 1, reset_base + suffix,
                              (dev->relay_output_mask & (1U << channel)) ? "255" : "0");
          return;
        }
      }
      if (dev->mqtt_prefix.length() > 0) {
        const String topic_base = "m" + dev->mqtt_prefix;
        for (uint8_t channel = 0; channel < dev->relay_channel_count; channel++) {
          if (addr != topic_base + "/output/" + String(channel + 1)) continue;
          int state;
          if (parseUInt(trimmed(), 0, 1, state) && nt18b07_request == NT18B07_REQUEST_NONE && mode == 0)
            relayStartWrite(dev->address, channel, state != 0);
          return;
        }
      }
#endif
      continue;
    }
    if (dev->device_type != RS485_DEVICE_CURTAIN) continue;

    // Локальные адреса кнопок стартового экрана (виджет пишет сюда с префиксом "l").
    // Через секунду возвращаем виджет в 0 по WebSocket, чтобы нажатие было видно.
    const String local_base = "l" + url + ".dev" + String(localNumber(dev));
    const String reset_base = url + ".dev" + String(localNumber(dev));

    auto trigger = [&](const String& suffix, const char* action, uint8_t button) -> bool {
      if (addr != local_base + suffix) return false;
      if (trimmed() == "1") {
        queueCurtainCommand(dev->address, action);
        dev->curtain_button_since[button] = millis();
        if (dev->curtain_button_since[button] == 0)
          dev->curtain_button_since[button] = 1;
      }
      return true;
    };
    if (trigger(".open",  "OPEN",  0)) return;
    if (trigger(".close", "CLOSE", 1)) return;
    if (trigger(".stop",  "STOP",  2)) return;

    // Поле ввода позиции на стартовом экране (0..100 → SET_POS).
    if (addr == local_base + ".position") {
      if (publishing_state == (dev->address << 8)) return;
      int target;
      if (parseUInt(trimmed(), 0, 100, target))
        queueCurtainCommand(dev->address, "SET_POS", target);
      else
        publishControlState(dev->address, 0, reset_base + ".position",
                            String(curtainPosition(dev, dev->position)));
      return;
    }

    if (dev->mqtt_prefix.length() > 0) {
      const String topic_base = "m" + dev->mqtt_prefix;
      if (addr == topic_base + "/set") {
        String command = trimmed();
        command.toUpperCase();
        if (!queueCurtainCommand(dev->address, command))
          to_debug(2, "MY_485: Invalid curtain MQTT command", command);
        return;
      }
      if (addr == topic_base + "/set_position") {
        String positionValue = trimmed();
        int position;
        if (!parseUInt(positionValue, 0, 100, position) ||
            !queueCurtainCommand(dev->address, "SET_POS", position))
          to_debug(2, "MY_485: Invalid curtain MQTT position", positionValue);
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
    if (device_addr > 0 && pending_request.address == device_addr) clearPendingRequest();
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
      clearPendingRequest();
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
      if (pending_request.address == device_addr) clearPendingRequest();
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
  RS485Device* dev = findDevice(device_addr);
  if (dev && dev->device_type == RS485_DEVICE_CURTAIN) {
    parseCurtainState(dev, response);
    return;
  }
  updateDeviceLastSeen(device_addr);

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
  ModelSetLocalStart(url + ".dev" + String(localNumber(dev)) + "." + variable, value);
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
    // На общей линии после Modbus могут остаться двоичные байты.
    if ((uint8_t)c < 0x20 || (uint8_t)c > 0x7E) {
      input_buffer = "";
      continue;
    }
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
    const unsigned long timeout = pending_request.command == "STOP"
                                      ? max((unsigned long)response_timeout, 2500UL)
                                      : (unsigned long)response_timeout;
    if (now - pending_request.sent_at <= timeout) return;

    ++bus_timeouts;
    const RS485PendingRequest timed_out_request = pending_request;
    if (timed_out_request.control && timed_out_request.attempts < 2) {
      to_debug(2, "MY_485 retry", String(timed_out_request.address) + ":" + timed_out_request.command);
      bus_wait_ms += now - timed_out_request.sent_at;
      sendCommand(timed_out_request.address, timed_out_request.command,
                  timed_out_request.attempts + 1, true);
      return;
    }

    RS485Device* timed_out = findDevice(timed_out_request.address);
    if (timed_out) {
      timed_out->response_timeouts++;
      timed_out->missedPoll();
      if (timed_out->missed_responses >= 3 && timed_out->online) {
        timed_out->online = false;
        publishCurtainAvailability(timed_out);
      }
    }
    clearPendingRequest();
    // Короткое окно позволяет дочитать ответ, пришедший сразу после финального
    // тайм-аута, до отправки следующего запроса на тот же адрес.
    command_guard_until = now + 150UL;
    command_guard_active = true;
  }

  if (command_guard_active) {
    if ((int32_t)(now - command_guard_until) < 0) return;
    command_guard_active = false;
  }

  // STOP всегда опережает обычную команду и следующий фоновый опрос.
  if (hasQueuedStop()) {
    if (processQueuedCommand()) commands_since_poll++;
    return;
  }

  // Выбираем самое просроченное устройство (только текстовый протокол).
  RS485Device* selected = nullptr;
  unsigned long selected_overdue = 0;
  for (RS485Device* dev = devices; dev; dev = dev->next) {
    if (!dev->active ||
        (dev->device_type != RS485_DEVICE_AIR_CONTROL && dev->device_type != RS485_DEVICE_CURTAIN) ||
        !dev->retry.due(now, 0))
      continue;
    unsigned long interval = (unsigned long)polling_interval * 1000UL;
    // После 20 одинаковых ответов MOVING возвращаем обычный опрос.
    if (dev->device_type == RS485_DEVICE_CURTAIN && dev->moving && dev->online &&
        !dev->missed_responses && dev->unchanged_motion_polls < 20)
      interval = 500UL;
    const unsigned long elapsed = now - dev->last_poll;
    if (elapsed >= interval && (!selected || elapsed - interval > selected_overdue)) {
      selected = dev;
      selected_overdue = elapsed - interval;
    }
  }

  // После трёх обычных управляющих команд даём пройти одному просроченному
  // опросу. При отсутствии просроченного устройства очередь не задерживаем.
  if (command_queue_count > 0 && (commands_since_poll < 3 || !selected)) {
    if (processQueuedCommand()) {
      commands_since_poll++;
      return;
    }
  }
  if (!selected) return;

  selected->last_poll = now;
  commands_since_poll = 0;
  sendCommand(selected->address,
              selected->device_type == RS485_DEVICE_CURTAIN ? "GET_STATE" : "GET_DIAG");
}

#endif // MY_485_PROTOCOL_H
