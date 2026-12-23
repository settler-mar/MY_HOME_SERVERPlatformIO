#ifndef MY_485_RELAY_H
#define MY_485_RELAY_H

// Modbus RTU relay boards (1/2/4/8 channels).
// The register map used by the common modules is:
//   FC02 0000..      discrete inputs
//   FC01 0000..      coil/output state
//   FC05 0000..      single-coil write
//   broadcast FC10 0000 value 1: address = value

#ifdef MY_485_NT18B07

void MY_485_Model::subscribeRelayCommands(RS485Device* dev) {
  if (!dev || dev->device_type != RS485_DEVICE_RELAY || dev->mqtt_prefix.length() == 0) return;
  for (uint8_t channel = 0; channel < dev->relay_channel_count; channel++)
    subscribe_value("m" + dev->mqtt_prefix + "/output/" + String(channel + 1));
}

static void my485RelayTx(const uint8_t* payload, uint8_t length) {
  uint16_t crc = 0xFFFF;
  for (uint8_t pos = 0; pos < length; pos++) {
    crc ^= payload[pos];
    for (uint8_t bit = 0; bit < 8; bit++)
      crc = (crc & 1) ? (crc >> 1) ^ 0xA001 : crc >> 1;
  }
#ifdef MY_485_DE_PIN
  digitalWrite(MY_485_DE_PIN, HIGH);
  delayMicroseconds(100);
#endif
  MY_485_SERIAL.write(payload, length);
  MY_485_SERIAL.write((uint8_t)(crc & 0xFF));
  MY_485_SERIAL.write((uint8_t)(crc >> 8));
  MY_485_SERIAL.flush();
#ifdef MY_485_DE_PIN
  delayMicroseconds(100);
  digitalWrite(MY_485_DE_PIN, LOW);
#else
  delayMicroseconds(100);
#endif
}

void MY_485_Model::relayStartRead(uint8_t address, uint8_t function, uint8_t channel_count) {
#ifdef RS485_SHARED_BUS
  if (!lockSharedBus()) return;
#endif
  nt18b07SetBaud(MY_485_BAUDRATE);
  nt18b07DrainRx();
  RS485Device* dev = findDevice(address);
  if (dev && dev->kws303l) {
    const uint8_t param_index = MY485_KWS303L_SCAN_ORDER[dev->kws303l_scan_index];
    const MY485KWS303LParam& param = MY485_KWS303L_PARAMS[param_index];
    dev->kws303l_scan_index = (dev->kws303l_scan_index + 1) % MY485_KWS303L_SCAN_COUNT;
    uint8_t request[6] = {address, 0x03, (uint8_t)(param.reg >> 8),
                          (uint8_t)param.reg, 0x00, param.words};
    my485RelayTx(request, sizeof(request));
    nt18b07_request = NT18B07_REQUEST_KWS303L_READ;
    nt18b07_request_address = address;
    kws303l_request_param = param_index;
    kws303l_request_words = param.words;
    nt18b07_response_length = 0;
    nt18b07_expected_length = 5 + param.words * 2;
    nt18b07_request_started = millis();
    return;
  }
  if (channel_count != 1 && channel_count != 2 && channel_count != 4 && channel_count != 8)
    channel_count = 2;
  uint8_t request[6] = {address, function, 0x00, 0x00, 0x00, channel_count};
  my485RelayTx(request, sizeof(request));
  nt18b07_request = function == 0x02 ? NT18B07_REQUEST_RELAY_INPUTS : NT18B07_REQUEST_RELAY_OUTPUTS;
  nt18b07_request_address = address;
  nt18b07_response_length = 0;
  nt18b07_expected_length = 6;
  nt18b07_request_started = millis();
}

void MY_485_Model::relayStartWrite(uint8_t address, uint8_t channel, bool on) {
#ifdef RS485_SHARED_BUS
  if (!lockSharedBus()) return;
#endif
  nt18b07SetBaud(MY_485_BAUDRATE);
  nt18b07DrainRx();
  RS485Device* dev = findDevice(address);
  if (dev && dev->kws303l) {
    if (channel != 0) return;
    uint8_t request[6] = {address, 0x06, 0x00, 0x3F, 0x00, (uint8_t)(on ? 1 : 0)};
    my485RelayTx(request, sizeof(request));
    nt18b07_request = NT18B07_REQUEST_KWS303L_RELAY_WRITE;
    nt18b07_request_address = address;
    relay_pending_channel = 0;
    relay_pending_state = on;
    nt18b07_response_length = 0;
    nt18b07_expected_length = 8;
    nt18b07_request_started = millis();
    return;
  }
  uint8_t request[6] = {address, 0x05, 0x00, channel, (uint8_t)(on ? 0xFF : 0x00), 0x00};
  my485RelayTx(request, sizeof(request));
  nt18b07_request = NT18B07_REQUEST_RELAY_WRITE;
  nt18b07_request_address = address;
  relay_pending_channel = channel;
  relay_pending_state = on;
  nt18b07_response_length = 0;
  nt18b07_expected_length = 8;
  nt18b07_request_started = millis();
}

void MY_485_Model::relayStartSetAddress(uint8_t old_address, uint8_t new_address) {
#ifdef RS485_SHARED_BUS
  if (!lockSharedBus()) return;
#endif
  nt18b07DrainRx();
  // The relay modules accept address setup as a broadcast FC10 write.
  uint8_t request[9] = {0x00, 0x10, 0x00, 0x00, 0x00, 0x01, 0x02, 0x00, new_address};
  my485RelayTx(request, sizeof(request));
  nt18b07_request = NT18B07_REQUEST_RELAY_SET_ADDRESS;
  nt18b07_request_address = 0;
  relay_set_address_old = old_address;
  relay_set_address_new = new_address;
  nt18b07_response_length = 0;
  nt18b07_expected_length = 11;
  nt18b07_request_started = millis();
}

void MY_485_Model::relayPublishState(RS485Device* dev) {
  if (!dev) return;
  const String base = url + ".dev" + String(dev->address);
  ModelSetLocalStart(base + ".online", dev->online ? "255" : "0");
  for (uint8_t channel = 0; channel < dev->relay_channel_count; channel++) {
    ModelSetLocalStart(base + ".input" + String(channel + 1),
                      (dev->relay_input_mask & (1U << channel)) ? "1" : "0");
    ModelSetLocalStart(base + ".output" + String(channel + 1),
                      (dev->relay_output_mask & (1U << channel)) ? "1" : "0");
  }
  if (dev->kws303l) {
    for (uint8_t param_index = 0; param_index < MY485_KWS303L_PARAM_COUNT; param_index++) {
      if (!(dev->kws303l_valid_mask & (1U << param_index))) continue;
      const MY485KWS303LParam& param = MY485_KWS303L_PARAMS[param_index];
      const String value = String(dev->kws303l_values[param_index] * param.scale, 3);
      ModelSetLocalStart(base + "." + param.key, value);
      if (dev->mqtt_prefix.length() > 0)
        pub_value_retained("m" + dev->mqtt_prefix + "/meter/" + param.key, value);
    }
  }
  if (dev->mqtt_prefix.length() > 0) {
    pub_value("m" + dev->mqtt_prefix + "/inputs", String(dev->relay_input_mask));
    pub_value("m" + dev->mqtt_prefix + "/outputs", String(dev->relay_output_mask));
  }
}

void MY_485_Model::relayProcessResponse(uint8_t address, uint8_t function) {
  const uint8_t response_address = nt18b07_response[0];
  RS485Device* dev = findDevice(response_address);
  if (!dev) {
    dev = addDevice(response_address, RS485_DEVICE_RELAY,
                    "Relay " + String(response_address));
    if (dev) save();
  }
  if (!dev || dev->device_type != RS485_DEVICE_RELAY) return;
  if (dev->relay_channel_count != 1 && dev->relay_channel_count != 2 &&
      dev->relay_channel_count != 4 && dev->relay_channel_count != 8)
    dev->relay_channel_count = 2;
  dev->last_seen = millis();
  dev->missed_responses = 0;
  dev->retry.reset();
  dev->online = true;
  dev->active = true;
  if (dev->kws303l) {
    uint32_t raw_value = 0;
    for (uint8_t word = 0; word < kws303l_request_words; word++)
      raw_value = (raw_value << 16) |
                  ((uint16_t)nt18b07_response[3 + word * 2] << 8) |
                  nt18b07_response[4 + word * 2];
    dev->kws303l_values[kws303l_request_param] = raw_value;
    dev->kws303l_valid_mask |= 1U << kws303l_request_param;
    if (kws303l_request_param == 9)
      dev->relay_output_mask = raw_value ? 1 : 0;
  } else {
    const uint8_t bits = nt18b07_response[3] & ((1U << dev->relay_channel_count) - 1);
    if (function == 0x02) dev->relay_input_mask = bits;
    else                 dev->relay_output_mask = bits;
  }
  relayPublishState(dev);
}

void MY_485_Model::relayApplyAddressChange(uint8_t old_address, uint8_t new_address) {
  RS485Device* dev = findDevice(old_address);
  if (dev && dev->device_type == RS485_DEVICE_RELAY) {
    dev->address = new_address;
    if (dev->mqtt_prefix == "my_home/rs485/relay/" + String(old_address))
      dev->mqtt_prefix = "my_home/rs485/relay/" + String(new_address);
    dev->online = false;
    dev->last_seen = millis();
    save();
  } else if (!findDevice(new_address)) {
    dev = addDevice(new_address, RS485_DEVICE_RELAY, "Relay " + String(new_address));
    if (dev) save();
  }
}

RS485Device* MY_485_Model::relayNextDevice() {
  RS485Device* selected = nullptr;
  unsigned long selected_overdue = 0;
  const unsigned long now = millis();
  for (RS485Device* dev = devices; dev; dev = dev->next) {
    if (!dev->active || dev->device_type != RS485_DEVICE_RELAY) continue;
    const unsigned long elapsed = now - dev->last_poll;
    if (elapsed < dev->relay_poll_interval_ms || !dev->retry.due(now, 0)) continue;
    const unsigned long overdue = elapsed - dev->relay_poll_interval_ms;
    if (!selected || overdue > selected_overdue) {
      selected = dev;
      selected_overdue = overdue;
    }
  }
  return selected;
}

void MY_485_Model::relayStartScan() {
  relay_scan_active = true;
  relay_scan_address = 1;
  nt18b07_next_request = millis();
  mode = 0;
  pending_bind_address = 0;
  pending_bind_uid = "";
  status_message = "Relay scan started (addresses 1-254)";
}

#endif // MY_485_NT18B07

#endif // MY_485_RELAY_H
