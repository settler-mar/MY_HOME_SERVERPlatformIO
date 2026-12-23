#ifndef MY_485_HTTP_H
#define MY_485_HTTP_H

// HTTP-хендлеры: /my_485 (список/команды) и /my_485_device, /my_485_nt38d01,
// /my_485_curtain, /my_485_air_control (детальная страница устройства).
// Включается из my_485.h ПОСЛЕ объявления MY_485_Model.

namespace {

// SPA-url детальной страницы для устройства нужного типа. Используется и в
// списке на главной, и внутри одного и того же ответа дважды.
String my485DetailUrl(const String& base, uint8_t device_type) {
  switch (device_type) {
    case RS485_DEVICE_NT38D01:     return "#" + base + "_nt38d01:id=";
    case RS485_DEVICE_RELAY:       return "#" + base + "_relay:id=";
    case RS485_DEVICE_NT18B07:     return "#" + base + "_device:id=";
    case RS485_DEVICE_CURTAIN:     return "#" + base + "_curtain:id=";
    default:                       return "#" + base + "_air_control:id=";
  }
}

// Отправить JSON и закрыть запрос. Все HTTP-хендлеры этого модуля заканчиваются
// одинаково, выносим в один помощник.
bool my485SendJson(DynamicJsonDocument& root) {
  String out;
  serializeJson(root, out);
  server.send(200, "text/html", out);
  return true;
}

bool my485SendErr(DynamicJsonDocument& root, const char* err) {
  root["err"] = err;
  return my485SendJson(root);
}

} // namespace

// --------------------------- /my_485_device (deталь) ---------------------------

bool MY_485_Model::config_http_device() {
  DynamicJsonDocument root(6144);
  if (!server.hasArg("id"))
    return my485SendErr(root, "Device address is missing");

  const int addr_value = StringToInt(server.arg("id"));
  const uint8_t addr = addr_value >= 1 && addr_value <= 254 ? (uint8_t)addr_value : 0;
  RS485Device* dev = findDevice(addr);
  if (!dev)
    return my485SendErr(root, "RS-485 device not found");

  if (server.uri() == "/" + url + "_device" &&
      dev->device_type != RS485_DEVICE_NT18B07 && dev->device_type != RS485_DEVICE_NT38D01)
    root["err"] = "Device is not a temperature module";

  // --- Команды ---
  if (server.hasArg("command")) {
    const byte command = StringToInt(server.arg("command"));

#ifdef MY_485_NT18B07
    if (command == 8 && dev->device_type == RS485_DEVICE_RELAY) {
      const int new_address = server.hasArg("new_address") ? StringToInt(server.arg("new_address")) : 0;
      if (new_address < 1 || new_address > 247 || new_address == addr ||
          findDevice((uint8_t)new_address) != nullptr ||
          nt18b07_request != NT18B07_REQUEST_NONE || mode != 0) {
        root["err"] = "Address is invalid, busy, or already registered";
      } else {
        relayStartSetAddress(addr, (uint8_t)new_address);
        root["msg"] = "Relay address change started; keep only this relay connected";
      }
    } else if (command == 8 && (dev->device_type == RS485_DEVICE_NT18B07 || dev->device_type == RS485_DEVICE_NT38D01)) {
      const int new_address = server.hasArg("new_address") ? StringToInt(server.arg("new_address")) : 0;
      if (new_address < 1 || new_address > 254 || new_address == addr ||
          findDevice((uint8_t)new_address) != nullptr ||
          nt18b07_request != NT18B07_REQUEST_NONE || nt18b07_pending_address != 0 || mode != 0) {
        root["err"] = "Address is invalid, busy, or already registered";
      } else {
        nt18b07_address_register_retry = false;
        const uint16_t address_register = dev->device_type == RS485_DEVICE_NT18B07
                                            ? NT18B07_ADDRESS_REGISTER
                                            : NT38D01_ADDRESS_REGISTER;
        nt18b07StartConfigureAddress(addr, (uint8_t)new_address, address_register);
        root["msg"] = "Address change started; keep only this device connected";
      }
    }
#endif

    if (command == 10 && dev->device_type == RS485_DEVICE_RELAY &&
        server.hasArg("channel") && server.hasArg("state")) {
#ifdef MY_485_NT18B07
      const int channel = StringToInt(server.arg("channel"));
      const int state = StringToInt(server.arg("state"));
      if (channel < 1 || channel > dev->relay_channel_count || (state != 0 && state != 1) ||
          nt18b07_request != NT18B07_REQUEST_NONE || mode != 0)
        root["err"] = "Invalid relay channel, state, or RS-485 bus is busy";
      else {
        relayStartWrite(addr, (uint8_t)(channel - 1), state != 0);
        root["msg"] = "Relay channel command sent";
      }
#else
      root["err"] = "Relay support is disabled in firmware";
#endif
    }

    if (command == 2) {
      removeDevice(addr);
      save();
      root["msg"] = "Device removed";
      root["href"] = "#" + url;
      root["back"] = name;
      return my485SendJson(root);
    }

    if (command == 4 && server.hasArg("action")) {
      String action = server.arg("action");
      action.toUpperCase();
      const int position = server.hasArg("set_position") ? StringToInt(server.arg("set_position")) : -1;
      if (queueCurtainCommand(addr, action, position))
        root["msg"] = "Curtain command accepted";
      else
        root["err"] = "Invalid curtain command, unknown device, or command queue is full";
    }

    if (command == 5) {
      const int type_value = server.hasArg("device_type") ? StringToInt(server.arg("device_type")) : dev->device_type;
      if (type_value < 0 || type_value > RS485_DEVICE_RELAY) {
        root["err"] = "Unsupported device type";
      } else {
        if (dev->device_type == RS485_DEVICE_CURTAIN && type_value != RS485_DEVICE_CURTAIN)
          removeCurtainDiscovery(dev);
#ifdef MY_485_NT18B07
        if ((dev->device_type == RS485_DEVICE_NT18B07 || dev->device_type == RS485_DEVICE_NT38D01) &&
            type_value != RS485_DEVICE_NT18B07 && type_value != RS485_DEVICE_NT38D01)
          removeNT18B07Discovery(dev);
#endif
        dev->device_type = (uint8_t)type_value;
        if (dev->device_type == RS485_DEVICE_NT18B07 || dev->device_type == RS485_DEVICE_NT38D01) {
          dev->temperature_channel_count = dev->device_type == RS485_DEVICE_NT38D01 ? NT38D01_CHANNEL_COUNT : NT18B07_CHANNEL_COUNT;
          dev->temperature_enabled_mask &= (1U << dev->temperature_channel_count) - 1;
          if (dev->temperature_enabled_mask == 0) dev->temperature_enabled_mask = 1;
        }
        if (server.hasArg("name"))        dev->name = server.arg("name");
        if (server.hasArg("mqtt_prefix")) dev->mqtt_prefix = server.arg("mqtt_prefix");
        if (dev->device_type == RS485_DEVICE_CURTAIN && server.hasArg("curtain_inverted"))
          dev->curtain_inverted = StringToInt(server.arg("curtain_inverted")) != 0;
        if ((dev->device_type == RS485_DEVICE_NT18B07 || dev->device_type == RS485_DEVICE_NT38D01) &&
            server.hasArg("baudrate")) {
          const uint32_t selected_baudrate = StringToInt(server.arg("baudrate"));
          if (selected_baudrate == 0 || selected_baudrate == 4800 || selected_baudrate == 9600)
            dev->temperature_baudrate = selected_baudrate;
        } else if (dev->device_type == RS485_DEVICE_RELAY) {
          if (server.hasArg("channel_count")) {
            const int count = StringToInt(server.arg("channel_count"));
            if (count == 1 || count == 2 || count == 4 || count == 8)
              dev->relay_channel_count = (uint8_t)count;
            else
              root["err"] = "Relay channel count must be 1, 2, 4, or 8";
          }
          if (dev->relay_channel_count != 1 && dev->relay_channel_count != 2 &&
              dev->relay_channel_count != 4 && dev->relay_channel_count != 8)
            dev->relay_channel_count = 2;
          if (dev->relay_poll_interval_ms == 0) dev->relay_poll_interval_ms = 1000;
#ifdef MY_485_NT18B07
          subscribeRelayCommands(dev);
#endif
        }
        if (dev->device_type == RS485_DEVICE_CURTAIN) {
          subscribeCurtainCommands(dev);
          publishCurtainDiscovery(dev);
        } else if (dev->device_type == RS485_DEVICE_NT18B07 || dev->device_type == RS485_DEVICE_NT38D01) {
#ifdef MY_485_NT18B07
          publishNT18B07Discovery(dev);
#endif
        }
        save();
        root["msg"] = "Device saved";
      }
    }
  }

  // --- Параметры температурных каналов ---
  if (server.hasArg("save_temperature") &&
      (dev->device_type == RS485_DEVICE_NT18B07 || dev->device_type == RS485_DEVICE_NT38D01)) {
    const uint8_t available_mask = (1U << dev->temperature_channel_count) - 1;
    const uint8_t channel_mask = StringToInt(server.arg("channel_mask")) & available_mask;
    int parsed_poll_seconds = 0;
    const bool valid_poll_interval = server.hasArg("poll_interval") &&
                                     parseUInt(server.arg("poll_interval"),
                                               TEMPERATURE_POLL_INTERVAL_MIN_SECONDS,
                                               TEMPERATURE_POLL_INTERVAL_MAX_SECONDS,
                                               parsed_poll_seconds);
    const uint32_t poll_seconds = valid_poll_interval ? (uint32_t)parsed_poll_seconds : 0;
    bool valid_settings = channel_mask != 0 && valid_poll_interval;
    int16_t corrections[RS485_MAX_TEMPERATURE_CHANNELS] = {};
    for (uint8_t channel = 0; channel < dev->temperature_channel_count; channel++) {
      const String field = "correction_" + String(channel + 1);
      float correction;
      if (!server.hasArg(field) || !parseFloatStrict(server.arg(field), correction) ||
          correction < -50.0f || correction > 50.0f) {
        valid_settings = false;
        break;
      }
      corrections[channel] = (int16_t)roundf(correction * 10.0f);
    }
    if (valid_settings) {
      dev->temperature_enabled_mask = channel_mask;
      dev->temperature_poll_interval_ms = poll_seconds * 1000UL;
      dev->last_poll = 0;
      for (uint8_t channel = 0; channel < dev->temperature_channel_count; channel++) {
        dev->temperature_corrections[channel] = corrections[channel];
        dev->temperature_valid[channel] = false;
      }
      save();
      root["msg"] = "Temperature settings saved";
    } else {
      root["err"] = "Select at least one channel; polling interval must be 1-3600 seconds and corrections -50.0 to 50.0 C";
    }
  }

  // --- Данные устройства ---
  root["id"] = addr;
  root["address"] = addr;
  root["device_type"] = dev->device_type;
  root["device_type_text"] = deviceTypeName(dev->device_type);
  root["name"] = dev->name;
  root["uid"] = dev->uid;
  root["firmware"] = dev->firmware;
  root["mqtt_prefix"] = dev->mqtt_prefix;
  root["active"] = dev->active;
  root["online"] = dev->online;
  root["last_seen"] = (millis() - dev->last_seen) / 1000;
  if (dev->device_type == RS485_DEVICE_CURTAIN) {
    root["missed_responses"] = dev->missed_responses;
    root["response_timeouts"] = dev->response_timeouts;
    root["unchanged_motion_polls"] = dev->unchanged_motion_polls;
  }
  root["curtain_inverted"] = dev->curtain_inverted ? 1 : 0;
  root["position"] = curtainPosition(dev, dev->position);
  root["target_position"] = curtainPosition(dev, dev->target_position);
  root["state"] = curtainState(dev);
  root["moving"] = dev->moving;
  root["error"] = dev->error;
  root["channel_count"] = dev->temperature_channel_count;
  root["baudrate"] = dev->temperature_baudrate;
  root["channel_mask"] = dev->temperature_enabled_mask;
  root["poll_interval"] = dev->temperature_poll_interval_ms / 1000UL;
  root["relay_channel_count"] = dev->relay_channel_count;
  root["channel_count"] = dev->relay_channel_count;
  root["relay_input_mask"] = dev->relay_input_mask;
  root["relay_output_mask"] = dev->relay_output_mask;
  root["relay_poll_interval"] = dev->relay_poll_interval_ms / 1000UL;
  for (uint8_t channel = 0; channel < dev->relay_channel_count; channel++) {
    root["input" + String(channel + 1)] = (dev->relay_input_mask & (1U << channel)) ? "ON" : "OFF";
    root["output" + String(channel + 1)] = (dev->relay_output_mask & (1U << channel)) ? "ON" : "OFF";
  }
  JsonArray relay_channels = root.createNestedArray("relay_channels");
  for (uint8_t channel = 0; channel < dev->relay_channel_count; channel++) {
    JsonObject relay_channel = relay_channels.createNestedObject();
    relay_channel["channel"] = channel + 1;
    relay_channel["input"] = (dev->relay_input_mask & (1U << channel)) ? 1 : 0;
    relay_channel["output"] = (dev->relay_output_mask & (1U << channel)) ? 1 : 0;
  }

  JsonArray temperature_channels = root.createNestedArray("temperature_channels");
  for (uint8_t channel = 0; channel < dev->temperature_channel_count; channel++) {
    const String key = "temperature_" + String(channel + 1);
    const String correction_key = "correction_" + String(channel + 1);
    root[correction_key] = String(dev->temperature_corrections[channel] / 10.0f, 1);
    JsonObject channel_data = temperature_channels.createNestedObject();
    channel_data["channel"] = channel + 1;
    channel_data["enabled"] = (dev->temperature_enabled_mask & (1U << channel)) ? "yes" : "no";
    channel_data["correction"] = root[correction_key];
    const bool have_value =
        (dev->device_type == RS485_DEVICE_NT18B07 || dev->device_type == RS485_DEVICE_NT38D01) &&
        (dev->temperature_enabled_mask & (1U << channel)) && dev->temperature_valid[channel];
    if (have_value) {
      root[key] = String((dev->temperatures[channel] + dev->temperature_corrections[channel]) / 10.0f, 1);
      channel_data["raw"] = String(dev->temperatures[channel] / 10.0f, 1);
      channel_data["value"] = root[key];
    } else {
      root[key] = "-";
      channel_data["raw"] = "-";
      channel_data["value"] = "-";
    }
  }
  root["href"] = "#" + url;
  root["back"] = name;
  return my485SendJson(root);
}

// --------------------------- /my_485 (список/команды) ---------------------------

bool MY_485_Model::config_http(String url_) {
  if (url_ == "/" + url + "_device"   || url_ == "/" + url + "_nt38d01" ||
      url_ == "/" + url + "_relay"   || url_ == "/" + url + "_curtain"  ||
      url_ == "/" + url + "_air_control")
    return config_http_device();
  if (url_ != "/" + url) return false;

  DynamicJsonDocument root(8352);

  // --- Команды ---
  if (server.hasArg("command")) {
    const byte command = StringToInt(server.arg("command"));

    if (command == 0) {
      // Переключение режима.
      if (server.hasArg("mode"))
        mode = StringToInt(server.arg("mode")) == 1 ? 1 : 0;
      else
        mode = (mode == 0) ? 1 : 0;

      clearPendingRequest();
      command_queue_head = command_queue_tail = command_queue_count = 0;
#ifdef MY_485_NT18B07
      // Любой переход режима гасит зависший full-scan / in-flight запрос.
      nt18b07_full_scan = false;
      nt18b07_boot_scan = false;
      nt18b07_request = NT18B07_REQUEST_NONE;
      nt18b07_response_length = 0;
      nt18b07_pending_address = 0;
      nt18b07_baud_retry = false;
      nt18b07_baud_override = 0;
      relay_scan_active = false;
      nt18b07_next_request = millis();
#endif
      pending_bind_uid = "";
      pending_bind_address = 0;
      if (mode == 1) {
        waiting_mode_start = millis();
        discovered_count = 0;
        status_message = "Waiting for new devices...";
      } else {
        status_message = "Normal operation";
      }
      save();
      root["msg"] = mode == 1 ? "Mode: Waiting for new devices" : "Mode: Normal operation";
      root["refresh"] = true;
    }
    // Команды 1 и 3 — ручное добавление устройства; раньше это были две почти
    // идентичные ветки, оставляем один путь.
    else if ((command == 1 || command == 3) &&
             server.hasArg("address") && server.hasArg("device_type")) {
      const int addr_value = StringToInt(server.arg("address"));
      const int type_value = StringToInt(server.arg("device_type"));
      if (addr_value < 1 || addr_value > 254 || type_value < 0 || type_value > RS485_DEVICE_RELAY) {
        root["err"] = "Address must be 1-254 and device type must be supported";
      } else {
        const uint8_t addr = (uint8_t)addr_value;
        const uint8_t type = (uint8_t)type_value;
        String name_str = server.arg("name");
        if (name_str.length() == 0) name_str = "Device " + String(addr);
        if (addDevice(addr, type, name_str)) {
          save();
          root["msg"] = "Device added";
        } else {
          root["err"] = "Device with this address already exists";
        }
      }
    }
    else if (command == 2 && server.hasArg("address")) {
      removeDevice(StringToInt(server.arg("address")));
      save();
      root["msg"] = "Device removed";
    }
    else if (command == 4 && server.hasArg("address") && server.hasArg("action")) {
      const int addr_value = StringToInt(server.arg("address"));
      const uint8_t addr = addr_value >= 1 && addr_value <= 254 ? (uint8_t)addr_value : 0;
      String action = server.arg("action");
      action.toUpperCase();
      const int position = server.hasArg("set_position") ? StringToInt(server.arg("set_position")) : -1;
      if (queueCurtainCommand(addr, action, position))
        root["msg"] = "Curtain command accepted";
      else
        root["err"] = "Invalid curtain command, unknown device, or command queue is full";
    }
    else if (command == 6) {
      if (server.hasArg("uid") && assignDiscoveredDevice(server.arg("uid")))
        root["msg"] = "RS-485 address assignment started";
      else
        root["err"] = "Device UID not found or bind is busy";
    }
#ifdef MY_485_NT18B07
    else if (command == 7) {
      nt18b07StartFullScan();
      root["msg"] = "Full RS-485 scan started (addresses 1-254)";
      root["refresh"] = true;
    }
    else if (command == 9) {
      nt18b07_factory_address_mode = server.hasArg("factory_address_mode") &&
                                     StringToInt(server.arg("factory_address_mode")) != 0;
      root["msg"] = nt18b07_factory_address_mode
                       ? "Factory address assignment mode enabled"
                       : "Factory address assignment mode disabled";
    }
    else if (command == 10) {
      relayStartScan();
      root["msg"] = "Relay scan started (addresses 1-254)";
      root["refresh"] = true;
    }
#endif
  }

  // --- Сохранение настроек шины ---
  if (server.hasArg("save_settings")) {
    const RetrySchedule previous_retry = retrySchedule;
    const int previous_timeout = response_timeout, previous_interval = polling_interval;
    if (!readRetrySettings()) return true;
    const int new_response_timeout = StringToInt(server.arg("response_timeout"));
    const int new_polling_interval = StringToInt(server.arg("polling_interval"));
    if (new_response_timeout >= 100 && new_response_timeout <= 10000)
      response_timeout = new_response_timeout;
    if (new_polling_interval >= 1 && new_polling_interval <= 3600)
      polling_interval = new_polling_interval;
    if (save()) {
      root["msg"] = "Settings saved";
    } else {
      retrySchedule = previous_retry;
      response_timeout = previous_timeout;
      polling_interval = previous_interval;
      root["err"] = "Failed to save RS-485 settings";
    }
  }
  if (server.hasArg("save_devices")) {
    if (saveDevicesFromHttp()) root["msg"] = "Device list saved";
    else                       root["err"] = "Invalid or duplicate RS-485 device address";
  }

  // --- Параметры шины ---
  root["mode"] = mode;
  root["mode_text"] = mode == 0 ? "Normal operation" : "Waiting for new devices";
#ifdef MY_485_SERIAL
  root["serial_port"] = "MY_485_SERIAL (defined in hkl_ea8.h)";
  root["baudrate"] = MY_485_BAUDRATE;
#else
  root["serial_port"] = "Not configured";
  root["baudrate"] = "Not configured";
#endif
  root["response_timeout"] = response_timeout;
  root["polling_interval"] = polling_interval;
  saveRetrySettings(root);
  root["bus_requests"] = bus_requests;
  root["bus_timeouts"] = bus_timeouts;
  root["bus_wait_ms"] = bus_wait_ms;
  root["queue_full"] = queue_full;
  root["queue_depth"] = command_queue_count;
  root["status_message"] = status_message;
  root["device_count"] = device_count;

  // --- Параллельные массивы для старой UI-таблицы ---
  JsonArray device_addresses = root.createNestedArray("device");
  JsonArray device_types     = root.createNestedArray("device_device_type");
  JsonArray device_names     = root.createNestedArray("device_name");
  JsonArray device_prefixes  = root.createNestedArray("device_mqtt_prefix");
  JsonArray device_hrefs     = root.createNestedArray("device_href");
  JsonArray device_href_names= root.createNestedArray("device_href_name");
  for (RS485Device* d = devices; d; d = d->next) {
    device_addresses.add(d->address);
    device_types.add(d->device_type);
    device_names.add(d->name);
    device_prefixes.add(d->mqtt_prefix);
    device_hrefs.add(my485DetailUrl(url, d->device_type) + String(d->address));
    device_href_names.add("open");
  }

  // --- Список устройств (структурированный) ---
  JsonArray devices_arr = root.createNestedArray("devices");
  for (RS485Device* d = devices; d; d = d->next) {
    JsonObject dev_obj = devices_arr.createNestedObject();
    dev_obj["address"]          = d->address;
    dev_obj["device_type"]      = d->device_type;
    dev_obj["device_type_text"] = deviceTypeName(d->device_type);
    dev_obj["name"]             = d->name;
    dev_obj["uid"]              = d->uid;
    dev_obj["firmware"]         = d->firmware;
    dev_obj["mqtt_prefix"]      = d->mqtt_prefix;
    dev_obj["active"]           = d->active;
    dev_obj["online"]           = d->online;
    dev_obj["last_seen"]        = String((millis() - d->last_seen) / 1000) + " s";
    dev_obj["href"]             = my485DetailUrl(url, d->device_type) + String(d->address);
    dev_obj["href_name"]        = "open";
    if (d->device_type == RS485_DEVICE_CURTAIN) {
      dev_obj["position"]        = d->position;
      dev_obj["target_position"] = d->target_position;
      dev_obj["state"]           = d->state;
      dev_obj["moving"]          = d->moving;
      dev_obj["error"]           = d->error;
      dev_obj["summary"]         = d->state + " · " + String(d->position) + "%";
    } else if (d->device_type == RS485_DEVICE_NT18B07 || d->device_type == RS485_DEVICE_NT38D01) {
      String summary = "No enabled data";
      for (uint8_t channel = 0; channel < d->temperature_channel_count; channel++) {
        if ((d->temperature_enabled_mask & (1U << channel)) && d->temperature_valid[channel]) {
          summary = "CH" + String(channel + 1) + " " +
                    String((d->temperatures[channel] + d->temperature_corrections[channel]) / 10.0f, 1) +
                    " °C · " + String(d->temperature_poll_interval_ms / 1000UL) + " s";
          break;
        }
      }
      dev_obj["summary"] = summary;
    } else if (d->device_type == RS485_DEVICE_RELAY) {
      dev_obj["summary"] = "IN=" + String(d->relay_input_mask) +
                             " OUT=" + String(d->relay_output_mask);
    } else {
      dev_obj["summary"] = "Air control";
    }
  }

  // --- Discovered (режим ожидания новых устройств) ---
  JsonArray discovered_arr = root.createNestedArray("discovered_devices");
  for (uint8_t i = 0; i < discovered_count; i++) {
    JsonObject discovered = discovered_arr.createNestedObject();
    discovered["uid"]         = discovered_devices[i].uid;
    discovered["device_type"] = discovered_devices[i].device_type;
    discovered["firmware"]    = discovered_devices[i].firmware;
    discovered["last_seen"]   = (millis() - discovered_devices[i].last_seen) / 1000;
  }
  root["pending_bind_uid"]     = pending_bind_uid;
  root["pending_bind_address"] = pending_bind_address;
  root["pending_address"] = pending_request.address;
  root["pending_command"] = pending_request.command;
  root["pending_sent_ms"] = pending_request.sent_at;
  root["pending_attempts"] = pending_request.attempts;

  return my485SendJson(root);
}

#endif // MY_485_HTTP_H
