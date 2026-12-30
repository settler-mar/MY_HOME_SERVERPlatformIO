#ifndef MY_485_NT18B07_H
#define MY_485_NT18B07_H

// Поллер температурных датчиков NT18B07 / NT38D01: Modbus RTU транспорт,
// поиск по шине, auto-baud, применение смены адреса, обработка кадров.
// Включается из my_485.h ПОСЛЕ объявления MY_485_Model.
//
// Весь блок активен только при MY_485_NT18B07.

#ifdef MY_485_NT18B07

// --------------------------- Modbus RTU транспорт ---------------------------

uint16_t MY_485_Model::nt18b07Crc(const uint8_t* data, uint8_t length) {
  uint16_t crc = 0xFFFF;
  for (uint8_t pos = 0; pos < length; pos++) {
    crc ^= data[pos];
    for (uint8_t bit = 0; bit < 8; bit++)
      crc = (crc & 1) ? (crc >> 1) ^ 0xA001 : crc >> 1;
  }
  return crc;
}

static inline void nt18b07DrainRx(uint8_t max_bytes = 64) {
  while (max_bytes-- && MY_485_SERIAL.available()) MY_485_SERIAL.read();
}

void MY_485_Model::nt18b07SetBaud(uint32_t baudrate) {
  if (nt18b07_current_baud == baudrate) return;
  nt18b07DrainRx();
  MY_485_SERIAL.end();
#if defined(MY_485_RX_PIN) && defined(MY_485_TX_PIN)
  MY_485_SERIAL.begin(baudrate, SERIAL_8N1, MY_485_RX_PIN, MY_485_TX_PIN);
#else
  MY_485_SERIAL.begin(baudrate, SERIAL_8N1);
#endif
  nt18b07_current_baud = baudrate;
  delay(2);
  to_debug(3, "MY_485 serial speed", String(baudrate));
}

// Приватный хелпер: один путь TX для всех трёх Start* методов. Вызывающий
// заполняет payload[0..5] (адрес, функция, регистр, значение) — функция
// дописывает CRC в [6..7], переключает DE_PIN на передачу, шлёт кадр и
// возвращает линию в приём.
static inline void nt18b07TxModbusFrame(uint8_t payload[8]) {
  uint16_t crc = 0xFFFF;
  for (uint8_t pos = 0; pos < 6; pos++) {
    crc ^= payload[pos];
    for (uint8_t bit = 0; bit < 8; bit++)
      crc = (crc & 1) ? (crc >> 1) ^ 0xA001 : crc >> 1;
  }
  payload[6] = crc & 0xFF;
  payload[7] = crc >> 8;

#ifdef MY_485_DE_PIN
  digitalWrite(MY_485_DE_PIN, HIGH);
  delayMicroseconds(100);
#endif
  MY_485_SERIAL.write(payload, 8);
  // Без MY_485_DE_PIN направление переключается автоматически — всё равно ждём
  // полного выхода кадра из UART, иначе быстрый ответ NT38D01 попадёт в момент,
  // когда RS-485 передатчик ESP ещё удерживает линию.
  MY_485_SERIAL.flush();
#ifdef MY_485_DE_PIN
  delayMicroseconds(100);
  digitalWrite(MY_485_DE_PIN, LOW);
#else
  delayMicroseconds(100);
#endif
}

uint32_t MY_485_Model::nt18b07BaudForAddress(uint8_t address) {
  if (nt18b07_baud_override != 0 && address == nt18b07_request_address) {
    uint32_t baudrate = nt18b07_baud_override;
    nt18b07_baud_override = 0;
    return baudrate;
  }
  RS485Device* dev = findDevice(address);
  if (dev && dev->device_type == RS485_DEVICE_NT38D01)
    return dev->temperature_baudrate != 0 ? dev->temperature_baudrate : nt38d01ProtocolProfile().baudrate;
  if (nt18b07_full_scan && nt18b07_scan_baud_phase < NT18B07_FULL_SCAN_BAUD_COUNT)
    return NT18B07_FULL_SCAN_BAUDS[nt18b07_scan_baud_phase];
  return MY_485_BAUDRATE;
}

void MY_485_Model::nt18b07StartRead(uint8_t address, uint8_t first_channel, uint8_t channel_count) {
#ifdef RS485_SHARED_BUS
  if (!lockSharedBus()) return;
#endif
  const uint32_t baudrate = nt18b07BaudForAddress(address);
  nt18b07SetBaud(baudrate);
  // Межкадровая пауза Modbus RTU: на 4800 бод 3.5 символа ≈ 8 мс. При
  // переключении 9600/4800 даём шине устояться.
  if (baudrate == nt38d01ProtocolProfile().baudrate) delay(10);
  nt18b07DrainRx();

  uint8_t request[8] = {address, 0x03, 0x00, first_channel, 0x00, channel_count, 0, 0};
  nt18b07TxModbusFrame(request);

  nt18b07_request = NT18B07_REQUEST_TEMPERATURES;
  nt18b07_request_address = address;
  nt18b07_first_channel = first_channel;
  nt18b07_channel_count = channel_count;
  nt18b07_response_length = 0;
  nt18b07_expected_length = 5 + channel_count * 2;
  nt18b07_request_started = millis();
}

void MY_485_Model::applyAddressChange(uint8_t old_address, uint8_t new_address) {
  RS485Device* dev = findDevice(old_address);
  if (findDevice(new_address) || otherBusOwner(new_address)) return;
#ifdef LOCAL_ADDRESS_ID
  if (!LocalAddress::busSlots.allows(new_address, dev ? int(dev->slot) : -1)) return;
#endif
  if (dev) {
    removeNT18B07Discovery(dev);
    dev->address = new_address;
    dev->last_seen = millis();
    dev->online = false;
    dev->missed_responses = 0;
    dev->retry.reset();
    publishNT18B07Discovery(dev);
  } else {
    dev = addDevice(new_address, RS485_DEVICE_NT18B07, "NT18B07 " + String(new_address));
  }
  if (dev) save();
}

void MY_485_Model::nt18b07StartSetAddress(uint8_t old_address, uint8_t new_address,
                                          uint16_t address_register) {
#ifdef RS485_SHARED_BUS
  if (!lockSharedBus()) return;
#endif
  nt18b07SetBaud(nt18b07BaudForAddress(old_address));
  nt18b07DrainRx();

  uint8_t request[8] = {old_address, 0x06,
                        (uint8_t)(address_register >> 8), (uint8_t)address_register,
                        0x00, new_address, 0, 0};
  nt18b07TxModbusFrame(request);

  nt18b07_request = NT18B07_REQUEST_SET_ADDRESS;
  nt18b07_request_address = old_address;
  nt18b07_assigned_address = new_address;
  nt18b07_set_address_old = old_address;
  nt18b07_set_address_new = new_address;
  nt18b07_set_address_verify_tries = 3;
  nt18b07_address_register = address_register;
  nt18b07_response_length = 0;
  nt18b07_expected_length = 8;
  nt18b07_request_started = millis();
}

void MY_485_Model::nt18b07StartConfigureAddress(uint8_t old_address, uint8_t new_address,
                                                uint16_t address_register) {
#ifdef RS485_SHARED_BUS
  if (!lockSharedBus()) return;
#endif
  // NT18B07 has an independent automatic-report register at 0x00FD. Disable
  // it before changing the address; for NT38D01, 0x00FD is the address itself.
  if (address_register == NT18B07_ADDRESS_REGISTER) {
    nt18b07_auto_report_old = old_address;
    nt18b07_auto_report_new = new_address;
    nt18b07_address_register = address_register;
    nt18b07SetBaud(nt18b07BaudForAddress(old_address));
    nt18b07DrainRx();

    uint8_t request[8] = {old_address, 0x06,
                          (uint8_t)(NT18B07_AUTO_REPORT_REGISTER >> 8),
                          (uint8_t)NT18B07_AUTO_REPORT_REGISTER,
                          0x00, 0x00, 0, 0};
    nt18b07TxModbusFrame(request);
    nt18b07_request = NT18B07_REQUEST_SET_AUTO_REPORT;
    nt18b07_request_address = old_address;
    nt18b07_response_length = 0;
    nt18b07_expected_length = 8;
    nt18b07_request_started = millis();
    return;
  }
  nt18b07StartSetAddress(old_address, new_address, address_register);
}

void MY_485_Model::nt18b07StartSetBaud(uint8_t address, uint32_t baudrate) {
#ifdef RS485_SHARED_BUS
  if (!lockSharedBus()) return;
#endif
  // NT38D01: регистр 0x00FE, 2 = 4800, 3 = 9600.
  const uint8_t baud_value = baudrate == 9600 ? 3 : 2;
  nt18b07SetBaud(nt18b07BaudForAddress(address));
  nt18b07DrainRx();

  uint8_t request[8] = {address, 0x06,
                        (uint8_t)(NT38D01_BAUD_REGISTER >> 8),
                        (uint8_t)NT38D01_BAUD_REGISTER,
                        0x00, baud_value, 0, 0};
  nt18b07TxModbusFrame(request);

  nt18b07_request = NT18B07_REQUEST_SET_BAUD;
  nt18b07_request_address = address;
  nt18b07_assigned_baud = baudrate;
  nt18b07_response_length = 0;
  nt18b07_expected_length = 8;
  nt18b07_request_started = millis();
}

// --------------------------- Выбор устройства ---------------------------

uint8_t MY_485_Model::nt18b07FirstFreeAddress() {
#ifdef LOCAL_ADDRESS_ID
  if (!slotsValid || !LocalAddress::busSlots.available()) return 0;
#endif
  if (device_count >= MAX_CONFIG_DEVICES) return 0;
  for (uint16_t address = 2; address <= 247; address++) {
#ifdef LOCAL_ADDRESS_ID
    if (LocalAddress::busSlots.find(address) >= 0) continue;
#endif
    if (!findDevice(address) && !otherBusOwner(address) && !addressPending(address)) return address;
  }
  return 0;
}

RS485Device* MY_485_Model::nt18b07NextDevice() {
  RS485Device* selected = nullptr;
  unsigned long selected_overdue = 0;
  unsigned long now = millis();
  for (RS485Device* dev = devices; dev; dev = dev->next) {
    if (!dev->active ||
        (dev->device_type != RS485_DEVICE_NT18B07 && dev->device_type != RS485_DEVICE_NT38D01))
      continue;
    unsigned long elapsed = now - dev->last_poll;
    if (elapsed < dev->temperature_poll_interval_ms || !dev->retry.due(now, 0)) continue;
    unsigned long overdue = elapsed - dev->temperature_poll_interval_ms;
    if (!selected || overdue > selected_overdue) {
      selected = dev;
      selected_overdue = overdue;
    }
  }
  return selected;
}

// --------------------------- Обработка ответов ---------------------------

void MY_485_Model::nt18b07ProcessTemperatures(uint8_t address) {
  if (nt18b07_response[1] != 0x03 || nt18b07_response[2] != nt18b07_channel_count * 2) return;
  RS485Device* existing_device = findDevice(address);
  const bool scan_nt38_baud = nt18b07_full_scan && nt18b07_current_baud != MY_485_BAUDRATE;

  if (address == 1 && nt18b07_factory_address_mode && !existing_device && !scan_nt38_baud && !otherBusOwner(1)) {
    uint8_t target = nt18b07FirstFreeAddress();
    if (target) {
      nt18b07_pending_address = target;
      to_debug(2, "MY_485 NT18B07 assigning address", String(target));
    }
    return;
  }

  RS485Device* dev = existing_device;
  if (!dev) {
    const uint8_t detected_type = scan_nt38_baud ? RS485_DEVICE_NT38D01 : RS485_DEVICE_NT18B07;
    const String prefix = detected_type == RS485_DEVICE_NT38D01 ? "NT38D01 " : "NT18B07 ";
    dev = addDevice(address, detected_type, prefix + String(address));
    if (!dev) return;
    save();
  }
  if (dev->device_type != RS485_DEVICE_NT18B07 && dev->device_type != RS485_DEVICE_NT38D01) return;

  // Автодобавленный датчик сразу входит в циклический опрос; UI пока не умеет
  // отключать NT18B0x вручную, поэтому active=false после скана не оставляем.
  dev->active = true;
  if (dev->temperature_enabled_mask == 0) dev->temperature_enabled_mask = 1;
  dev->last_seen = millis();
  dev->missed_responses = 0;
  dev->retry.reset();
  if (!dev->online) {
    dev->online = true;
    ModelSetLocalStart(url + ".dev" + String(localNumber(dev)) + ".online", 255);
  }

  for (uint8_t item = 0; item < nt18b07_channel_count; item++) {
    const uint8_t channel = nt18b07_first_channel + item;
    if (channel >= dev->temperature_channel_count) break;
    const uint8_t pos = 3 + item * 2;
    const int16_t raw = (int16_t)(((uint16_t)nt18b07_response[pos] << 8) | nt18b07_response[pos + 1]);
    const bool channel_valid = raw != (int16_t)0xF555;
    if (!channel_valid) {
      // A single bad channel value is a transient bus/sensor error. Keep the
      // last good value and declare loss only after three consecutive failures.
      if (dev->temperature_missed[channel] < 3)
        dev->temperature_missed[channel]++;
      if (dev->temperature_missed[channel] >= 3) {
        dev->temperature_valid[channel] = false;
        dev->temperature_sample_count[channel] = 0;
        dev->temperature_sample_next[channel] = 0;
      }
      continue;
    }

    dev->temperature_missed[channel] = 0;
    const uint8_t sample = dev->temperature_sample_next[channel];
    dev->temperature_samples[channel][sample] = raw;
    dev->temperature_sample_next[channel] = (sample + 1) % 3;
    if (dev->temperature_sample_count[channel] < 3)
      dev->temperature_sample_count[channel]++;

    int32_t filtered = 0;
    for (uint8_t i = 0; i < dev->temperature_sample_count[channel]; i++)
      filtered += dev->temperature_samples[channel][i];
    filtered = (filtered + dev->temperature_sample_count[channel] / 2) /
               dev->temperature_sample_count[channel];

    const bool changed = dev->temperature_valid[channel] != true ||
                         dev->temperatures[channel] != filtered;
    dev->temperature_valid[channel] = true;
    dev->temperatures[channel] = (int16_t)filtered;
    if (!(dev->temperature_enabled_mask & (1U << channel))) continue;
    const String value = String((filtered + dev->temperature_corrections[channel]) / 10.0f, 1);
    const String local_address = url + ".dev" + String(localNumber(dev)) + ".temperature" + String(channel + 1);
    // Refresh every valid sample for sensor health, but send a WS update only
    // when the filtered temperature actually changes.
    if (changed)
      ModelSetLocalStart(local_address, value);
    else
      ModelRefreshLocalStart(local_address, value);
    const unsigned long now = millis();
    const bool heartbeat_due = dev->temperature_last_mqtt_publish[channel] == 0 ||
                               now - dev->temperature_last_mqtt_publish[channel] >=
                               MY_485_SENSOR_MQTT_HEARTBEAT_MS;
    // A disconnected MQTT broker must not consume a publish attempt or move
    // the heartbeat timer. Local control continues independently.
#ifdef MQTT_CLIENT
    if (dev->mqtt_prefix.length() && (changed || heartbeat_due) && mqtt_connect) {
#else
    if (dev->mqtt_prefix.length() && (changed || heartbeat_due)) {
#endif
      pub_value_retained("m" + dev->mqtt_prefix + "/temperature/" + String(channel + 1), value);
      dev->temperature_last_mqtt_publish[channel] = now;
    }
  }
}

void MY_485_Model::nt18b07FinishRequest(bool timeout) {
  ++bus_requests;
  bus_wait_ms += millis() - nt18b07_request_started;
  if (timeout) ++bus_timeouts;
  const NT18B07Request completed = nt18b07_request;
  const uint8_t completed_address = nt18b07_request_address;
  const bool relay_address_request = completed == NT18B07_REQUEST_RELAY_SET_ADDRESS;
  bool valid_frame = !timeout && nt18b07_response_length == nt18b07_expected_length &&
                     (relay_address_request ? nt18b07_response[0] == relay_set_address_new
                                             : nt18b07_response[0] == completed_address);
  const bool relay_short_frame = completed == NT18B07_REQUEST_RELAY_INPUTS ||
                                 completed == NT18B07_REQUEST_RELAY_OUTPUTS;
  if (relay_short_frame && valid_frame && nt18b07_response_length == 5) {
    valid_frame = (nt18b07Crc(nt18b07_response, 3) & 0xFF) == nt18b07_response[4];
  } else if (relay_short_frame && valid_frame) {
    const uint16_t received = nt18b07_response[4] |
                              ((uint16_t)nt18b07_response[5] << 8);
    valid_frame = nt18b07Crc(nt18b07_response, 4) == received;
  } else if (valid_frame) {
    const uint16_t received = nt18b07_response[nt18b07_expected_length - 2] |
                              ((uint16_t)nt18b07_response[nt18b07_expected_length - 1] << 8);
    valid_frame = nt18b07Crc(nt18b07_response, nt18b07_expected_length - 2) == received;
  }
  nt18b07_request = NT18B07_REQUEST_NONE;
  nt18b07_next_request = millis() + 25;

  if (nt18b07_set_address_verify_tries && (findDevice(nt18b07_set_address_new) ||
      otherBusOwner(nt18b07_set_address_new))) {
    nt18b07_set_address_verify_tries = 0;
    status_message = "Address conflict";
    return;
  }
  if (completed == NT18B07_REQUEST_TEMPERATURES) {
    // Verify-after-set-address: подтверждаем, что устройство откликнулось по новому адресу.
    if (nt18b07_set_address_verify_tries > 0 &&
        completed_address == nt18b07_set_address_new &&
        nt18b07_set_address_new != 0) {
      if (valid_frame) {
        applyAddressChange(nt18b07_set_address_old, nt18b07_set_address_new);
        nt18b07_set_address_verify_tries = 0;
        nt18b07_next_factory_probe = millis() + MY_485_NT18B07_PROBE_INTERVAL_MS;
        to_debug(2, "MY_485 NT18B07 address assigned (verified)", String(nt18b07_set_address_new));
        return;
      }
      if (--nt18b07_set_address_verify_tries > 0) {
        nt18b07StartRead(nt18b07_set_address_new, 0, 1);
        return;
      }
      to_debug(2, "MY_485 NT18B07 address change failed", "verify timeout");
      nt18b07_set_address_new = 0;
      nt18b07_set_address_old = 0;
      return;
    }

    RS485Device* dev = findDevice(completed_address);
    if (valid_frame) {
      if (dev && dev->device_type == RS485_DEVICE_NT38D01 &&
          dev->temperature_baudrate != nt18b07_current_baud) {
        dev->temperature_baudrate = nt18b07_current_baud;
        save();
      }
      nt18b07_baud_retry = false;
      nt18b07ProcessTemperatures(completed_address);
#if MY_485_NT38D01_AUTO_BAUD_UPGRADE
      if (dev && dev->device_type == RS485_DEVICE_NT38D01 &&
          nt18b07_current_baud == 4800 && !dev->temperature_baud_upgrade_attempted) {
        dev->temperature_baud_upgrade_attempted = true;
        nt18b07StartSetBaud(completed_address, 9600);
        to_debug(2, "MY_485 NT38D01 trying baud upgrade", "4800->9600");
      }
#endif
    } else if (!nt18b07_boot_scan && dev && dev->device_type == RS485_DEVICE_NT38D01 &&
               !nt18b07_baud_retry) {
      const uint32_t alternate_baud = nt38d01AlternateBaud(nt18b07_current_baud);
      if (alternate_baud != nt18b07_current_baud) {
        nt18b07_baud_retry = true;
        nt18b07_baud_override = alternate_baud;
        nt18b07StartRead(completed_address, nt18b07_first_channel, nt18b07_channel_count);
        return;
      }
    } else if (!nt18b07_boot_scan && dev &&
               (dev->device_type == RS485_DEVICE_NT18B07 || dev->device_type == RS485_DEVICE_NT38D01)) {
      dev->missedPoll();
      if (dev->missed_responses >= 3 && dev->online) {
        dev->online = false;
        ModelSetLocalStart(url + ".dev" + String(localNumber(dev)) + ".online", 0);
      }
    }
    return;
  }

  if (completed == NT18B07_REQUEST_SET_BAUD) {
    const bool baud_ack = valid_frame && nt18b07_response[1] == 0x06 &&
                          nt18b07_response[2] == 0x00 && nt18b07_response[3] == 0xFE &&
                          nt18b07_response[5] == 0x03;
    if (baud_ack) {
      RS485Device* dev = findDevice(completed_address);
      if (dev) {
        dev->temperature_baudrate = nt18b07_assigned_baud;
        save();
      }
      nt18b07SetBaud(nt18b07_assigned_baud);
      to_debug(2, "MY_485 NT38D01 baud upgraded", String(nt18b07_assigned_baud));
    } else {
      to_debug(2, "MY_485 NT38D01 baud upgrade failed", "keeping 4800");
    }
    return;
  }

  if (completed == NT18B07_REQUEST_SET_AUTO_REPORT) {
    const bool report_ack = valid_frame && nt18b07_response[1] == 0x06 &&
                            nt18b07_response[2] == (uint8_t)(NT18B07_AUTO_REPORT_REGISTER >> 8) &&
                            nt18b07_response[3] == (uint8_t)NT18B07_AUTO_REPORT_REGISTER &&
                            nt18b07_response[5] == 0x00;
    if (report_ack) {
      nt18b07StartSetAddress(nt18b07_auto_report_old, nt18b07_auto_report_new,
                             NT18B07_ADDRESS_REGISTER);
      return;
    }
    to_debug(2, "MY_485 NT18B07 automatic reporting disable failed", "invalid response");
    return;
  }

  if (completed == NT18B07_REQUEST_SET_ADDRESS) {
    const bool addr_ack = valid_frame && nt18b07_response[1] == 0x06 &&
                          nt18b07_response[2] == (uint8_t)(nt18b07_address_register >> 8) &&
                          nt18b07_response[3] == (uint8_t)nt18b07_address_register &&
                          nt18b07_response[5] == nt18b07_assigned_address;
    if (addr_ack) {
      applyAddressChange(completed_address, nt18b07_assigned_address);
      nt18b07_address_register_retry = false;
      nt18b07_set_address_verify_tries = 0;
      nt18b07_next_factory_probe = millis() + MY_485_NT18B07_PROBE_INTERVAL_MS;
      to_debug(2, "MY_485 NT18B07 address assigned", String(nt18b07_assigned_address));
      return;
    }
    // Some NT38D01 revisions do not return a write echo. Verify the actual
    // state at the new address instead.
    nt18b07_address_register_retry = false;
    to_debug(2, "MY_485 NT18B07 address change pending verify",
             "len=" + String(nt18b07_response_length));
    if (nt18b07_set_address_verify_tries > 0 && nt18b07_set_address_new > 0)
      nt18b07StartRead(nt18b07_set_address_new, 0, 1);
  }

  if (completed == NT18B07_REQUEST_RELAY_INPUTS ||
      completed == NT18B07_REQUEST_RELAY_OUTPUTS ||
      completed == NT18B07_REQUEST_KWS303L_READ) {
    if (valid_frame) {
      relayProcessResponse(nt18b07_response[0],
                           completed == NT18B07_REQUEST_RELAY_INPUTS ? 0x02 :
                           (completed == NT18B07_REQUEST_KWS303L_READ ? 0x03 : 0x01));
      if (completed == NT18B07_REQUEST_RELAY_INPUTS) {
        RS485Device* relay = findDevice(nt18b07_response[0]);
        relayStartRead(nt18b07_response[0], 0x01, relay ? relay->relay_channel_count : 2);
      }
    } else if (completed_address != 0) {
      RS485Device* dev = findDevice(completed_address);
      if (dev && dev->device_type == RS485_DEVICE_RELAY && !relay_scan_active) {
        dev->missedPoll();
        if (dev->missed_responses >= 3 && dev->online) {
          dev->online = false;
          ModelSetLocalStart(url + ".dev" + String(localNumber(dev)) + ".online", 0);
        }
      }
    }
    return;
  }

  if (completed == NT18B07_REQUEST_RELAY_WRITE) {
    if (valid_frame) {
      RS485Device* dev = findDevice(completed_address);
      if (dev) {
        if (relay_pending_state) dev->relay_output_mask |= 1U << relay_pending_channel;
        else                     dev->relay_output_mask &= ~(1U << relay_pending_channel);
        dev->last_poll = millis();
        relayPublishState(dev);
      }
    }
    return;
  }

  if (completed == NT18B07_REQUEST_KWS303L_RELAY_WRITE) {
    if (valid_frame) {
      RS485Device* dev = findDevice(completed_address);
      if (dev && dev->kws303l) {
        if (relay_pending_state) dev->relay_output_mask |= 1U;
        else                     dev->relay_output_mask &= (uint8_t)~1U;
        dev->last_poll = millis();
        relayPublishState(dev);
      }
    }
    return;
  }

  if (completed == NT18B07_REQUEST_RELAY_SET_ADDRESS) {
    if (valid_frame && nt18b07_response[0] == relay_set_address_new &&
        !findDevice(relay_set_address_new) && !otherBusOwner(relay_set_address_new)) {
      relayApplyAddressChange(relay_set_address_old, relay_set_address_new);
      status_message = "Relay address changed to " + String(relay_set_address_new);
    } else {
      status_message = "Relay address change failed";
    }
    relay_set_address_old = 0;
    relay_set_address_new = 0;
    return;
  }
}

// --------------------------- Планировщик сканов ---------------------------

void MY_485_Model::nt18b07StartFullScan() {
  if (nt18b07_request != NT18B07_REQUEST_NONE) {
    nt18b07_request = NT18B07_REQUEST_NONE;
    nt18b07_response_length = 0;
  }
  nt18b07_pending_address = 0;
  nt18b07_scan_address = 1;
  nt18b07_boot_scan = true;
  nt18b07_full_scan = true;
  nt18b07_scan_baud_phase = 0;
  nt18b07_next_request = millis();
  nt18b07_next_factory_probe = 0;
  clearPendingRequest();
  mode = 0;
  pending_bind_address = 0;
  pending_bind_uid = "";
  status_message = "Full RS-485 scan started (addresses 1-254)";
}

void MY_485_Model::nt18b07ScheduleNext() {
  // Explicit relay scan is kept separate from the temperature scan because
  // relay boards answer FC02/FC01 rather than the FC03 temperature query.
  if (relay_scan_active) {
    while (relay_scan_address <= 254) {
      const uint8_t address = (uint8_t)relay_scan_address++;
      if (otherBusOwner(address) || addressPending(address)) continue;
      RS485Device* known = findDevice(address);
      if (!known || known->device_type == RS485_DEVICE_RELAY) {
        relayStartRead(address, 0x02);
        return;
      }
    }
    relay_scan_active = false;
    status_message = "Relay scan complete";
  }

  // 1. Отложенный set-address из discovery цикла.
  if (nt18b07_pending_address) {
    const uint8_t target = nt18b07_pending_address;
    nt18b07_pending_address = 0;
    // Factory discovery identifies this branch as an NT18B07, whose address
    // register is 0x00FE (0x00FD is automatic reporting).
    if (!findDevice(1) && !findDevice(target) && !otherBusOwner(target) && !otherBusOwner(1) && !addressPending(target))
      nt18b07StartConfigureAddress(1, target, NT18B07_ADDRESS_REGISTER);
    return;
  }

  // 2. Boot/full scan: пробегаем диапазон адресов.
  if (nt18b07_boot_scan) {
    const uint16_t scan_last_address = nt18b07_full_scan ? 254 : MY_485_NT18B07_SCAN_LAST_ADDR;
    while (nt18b07_scan_address <= scan_last_address) {
      const uint8_t address = (uint8_t)nt18b07_scan_address++;
      if (otherBusOwner(address) || addressPending(address)) continue;
      RS485Device* known = findDevice(address);
      if (nt18b07_full_scan || !known || known->device_type == RS485_DEVICE_NT18B07 ||
          known->device_type == RS485_DEVICE_NT38D01) {
        const bool scan_phase_nt38 = nt18b07_full_scan &&
                                     (nt18b07_scan_baud_phase > 0 ||
                                      NT18B07_FULL_SCAN_BAUDS[0] != MY_485_BAUDRATE);
        const uint8_t scan_channels = scan_phase_nt38 ? 1 :
                                      (known && known->device_type == RS485_DEVICE_NT38D01 ? 1 : NT18B07_CHANNEL_COUNT);
        nt18b07StartRead(address, 0, scan_channels);
        return;
      }
    }
    nt18b07_boot_scan = false;
    if (nt18b07_full_scan) {
      if (nt18b07_scan_baud_phase + 1 < NT18B07_FULL_SCAN_BAUD_COUNT) {
        nt18b07_scan_baud_phase++;
        nt18b07_scan_address = 1;
        nt18b07_boot_scan = true;
        nt18b07_next_request = millis();
        return;
      }
      nt18b07_full_scan = false;
      String bauds;
      for (uint8_t i = 0; i < NT18B07_FULL_SCAN_BAUD_COUNT; i++) {
        if (i) bauds += "/";
        bauds += String(NT18B07_FULL_SCAN_BAUDS[i]);
      }
      status_message = "Full RS-485 scan complete (" + bauds + ")";
      save();
    }
    nt18b07_next_factory_probe = millis();
  }

  // 3. Пинг заводского адреса 1 (на случай подключения свежего NT18B0x).
  if ((int32_t)(millis() - nt18b07_next_factory_probe) >= 0 && !findDevice(1) && !otherBusOwner(1) && !addressPending(1)) {
    nt18b07_next_factory_probe = millis() + MY_485_NT18B07_PROBE_INTERVAL_MS;
    nt18b07StartRead(1);
    return;
  }

  // 4. Штатный цикл: берём самое просроченное устройство.
  RS485Device* dev = nt18b07NextDevice();
  RS485Device* relay = relayNextDevice();
  if (relay && (!dev || (long)(millis() - relay->last_poll) - (long)relay->relay_poll_interval_ms >
                             (long)(millis() - dev->last_poll) - (long)dev->temperature_poll_interval_ms)) {
    relay->last_poll = millis();
    relayStartRead(relay->address, 0x02, relay->relay_channel_count);
    return;
  }
  if (!dev) {
    nt18b07_next_request = millis() + 250;
    return;
  }
  uint8_t first_channel = 0;
  while (first_channel < dev->temperature_channel_count &&
         !(dev->temperature_enabled_mask & (1U << first_channel)))
    first_channel++;
  uint8_t last_channel = dev->temperature_channel_count - 1;
  while (last_channel > first_channel && !(dev->temperature_enabled_mask & (1U << last_channel)))
    last_channel--;
  dev->last_poll = millis();
  nt18b07StartRead(dev->address, first_channel, last_channel - first_channel + 1);
}

bool MY_485_Model::nt18b07Loop() {
  // Фаза ожидания ответа: читаем из UART и ищем валидный Modbus RTU кадр.
  if (nt18b07_request != NT18B07_REQUEST_NONE) {
    while (MY_485_SERIAL.available() && nt18b07_response_length < sizeof(nt18b07_response))
      nt18b07_response[nt18b07_response_length++] = MY_485_SERIAL.read();
    // При переключении 9600/4800 в буфере могут остаться мусорные байты —
    // поэтому ищем кадр с любого offset, а не только с нулевого.
    const bool relay_request = nt18b07_request == NT18B07_REQUEST_RELAY_INPUTS ||
                               nt18b07_request == NT18B07_REQUEST_RELAY_OUTPUTS;
    const bool kws303l_read = nt18b07_request == NT18B07_REQUEST_KWS303L_READ;
    const uint8_t minimum_frame_length = relay_request ? 5 : nt18b07_expected_length;
    for (uint8_t offset = 0;
         offset + minimum_frame_length <= nt18b07_response_length;
         offset++) {
      uint8_t* candidate = nt18b07_response + offset;
      const bool read_request = nt18b07_request == NT18B07_REQUEST_TEMPERATURES || kws303l_read;
      const bool relay_read = relay_request;
      uint8_t expected_function = 0x06;
      if (read_request) expected_function = 0x03;
      else if (relay_read) expected_function = nt18b07_request == NT18B07_REQUEST_RELAY_INPUTS ? 0x02 : 0x01;
      else if (nt18b07_request == NT18B07_REQUEST_RELAY_SET_ADDRESS) expected_function = 0x10;
      else if (nt18b07_request == NT18B07_REQUEST_RELAY_WRITE) expected_function = 0x05;
      if (candidate[0] != nt18b07_request_address || candidate[1] != expected_function)
        if (!(nt18b07_request == NT18B07_REQUEST_RELAY_SET_ADDRESS &&
              candidate[0] == relay_set_address_new && candidate[1] == 0x10)) continue;
      if (read_request && candidate[2] != (kws303l_read ? kws303l_request_words * 2 :
                                                        nt18b07_channel_count * 2))
        continue;
      if (relay_read && candidate[2] != 1) continue;
      if (nt18b07_request == NT18B07_REQUEST_RELAY_WRITE &&
          (candidate[2] != 0 || candidate[3] != relay_pending_channel ||
           candidate[4] != (relay_pending_state ? 0xFF : 0) || candidate[5] != 0))
        continue;
      if (nt18b07_request == NT18B07_REQUEST_KWS303L_RELAY_WRITE &&
          (candidate[2] != 0 || candidate[3] != 0x3F ||
           candidate[4] != 0 || candidate[5] != (relay_pending_state ? 1 : 0)))
        continue;
      uint8_t candidate_length = nt18b07_expected_length;
      if (relay_read) {
        // Relay revisions seen on the bus sometimes omit a zero high CRC byte.
        bool crc_ok = false;
        for (uint8_t length : { (uint8_t)6, (uint8_t)5 }) {
          if (offset + length > nt18b07_response_length) continue;
          const uint16_t received = length == 6
              ? candidate[4] | ((uint16_t)candidate[5] << 8) : candidate[4];
          const uint16_t calculated = nt18b07Crc(candidate, length - 2);
          if (calculated == received || (length == 5 && (calculated & 0xFF) == received)) {
            candidate_length = length;
            crc_ok = true;
            break;
          }
        }
        if (!crc_ok) continue;
      } else {
        const uint16_t received = candidate[nt18b07_expected_length - 2] |
                                  ((uint16_t)candidate[nt18b07_expected_length - 1] << 8);
        if (nt18b07Crc(candidate, nt18b07_expected_length - 2) != received) continue;
      }
      memmove(nt18b07_response, candidate, candidate_length);
      nt18b07_response_length = candidate_length;
      nt18b07_expected_length = candidate_length;
      nt18b07FinishRequest(false);
      return true;
    }
    if (millis() - nt18b07_request_started >= MY_485_NT18B07_RESPONSE_TIMEOUT_MS)
      nt18b07FinishRequest(true);
    return true;
  }

  // Нет активного запроса: пытаемся запланировать следующий.
  if (pending_address != 0 || mode != 0 || hasQueuedStop()) return false;
  if ((int32_t)(millis() - nt18b07_next_request) >= 0) {
    nt18b07ScheduleNext();
    return nt18b07_request != NT18B07_REQUEST_NONE;
  }
  return false;
}

#endif // MY_485_NT18B07

#endif // MY_485_NT18B07_H
