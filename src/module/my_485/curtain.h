#ifndef MY_485_CURTAIN_H
#define MY_485_CURTAIN_H

// Шторы RS-485: парсинг ответа, калибровка, очередь команд, MQTT state.
// Включается из my_485.h ПОСЛЕ объявления MY_485_Model.

int MY_485_Model::curtainPosition(RS485Device* dev, int position) {
  if (!dev || position < 0 || !dev->curtain_inverted) return position;
  return 100 - position;
}

String MY_485_Model::curtainState(RS485Device* dev) {
  if (!dev || !dev->curtain_inverted) return dev ? dev->state : "unknown";
  if (dev->state == "open") return "closed";
  if (dev->state == "closed") return "open";
  if (dev->state == "opening") return "closing";
  if (dev->state == "closing") return "opening";
  return dev->state;
}

bool MY_485_Model::parseCurtainState(RS485Device* dev, const String& response) {
  String position_value, target_value, state_value, moving_value;

  if (!getResponseField(response, "POS", position_value) ||
      !getResponseField(response, "TARGET", target_value) ||
      !getResponseField(response, "STATE", state_value) ||
      !getResponseField(response, "MOVING", moving_value))
    return false;

  int position, target_position, moving;
  if (!parseUInt(position_value, 0, 100, position) ||
      !parseUInt(target_value, 0, 100, target_position) ||
      !parseUInt(moving_value, 0, 1, moving))
    return false;

  const bool known_state = state_value == "open" || state_value == "closed" ||
                           state_value == "opening" || state_value == "closing" ||
                           state_value == "stopped" || state_value == "unknown";
  if (!known_state) return false;

  const bool state_consistent =
      !((moving == 1 && state_value != "opening" && state_value != "closing") ||
        (moving == 0 && (state_value == "opening" || state_value == "closing")) ||
        (state_value == "open"   && position != 100) ||
        (state_value == "closed" && position != 0));
  if (!state_consistent) return false;

  if (!moving || !dev->moving || position != dev->position ||
      target_position != dev->target_position || state_value != dev->state)
    dev->unchanged_motion_polls = 0;
  else if (dev->unchanged_motion_polls < 20)
    dev->unchanged_motion_polls++;
  dev->position = position;
  dev->target_position = target_position;
  dev->state = state_value;
  dev->moving = moving == 1;
  dev->error = "";
  publishCurtainState(dev);
  progressCurtainCalibration(dev);
  return true;
}

void MY_485_Model::startCurtainCalibration(RS485Device* dev) {
  if (!dev || dev->device_type != RS485_DEVICE_CURTAIN) return;
  dev->calibration_phase = 1;
  dev->calibration_since = millis();
  status_message = "Calibrating " + dev->name + ": full OPEN";
  queueCurtainCommand(dev->address, "OPEN");
}

void MY_485_Model::progressCurtainCalibration(RS485Device* dev) {
  if (!dev || dev->calibration_phase == 0) return;

  const String state = curtainState(dev);

  if (dev->calibration_phase == 1 && state == "open" && !dev->moving) {
    dev->calibration_phase = 2;
    dev->calibration_since = millis();
    status_message = "Calibrating " + dev->name + ": full CLOSE";
    queueCurtainCommand(dev->address, "CLOSE");
    return;
  }

  if (dev->calibration_phase == 2 && state == "closed" && !dev->moving) {
    dev->calibration_phase = 0;
    status_message = "Calibration finished for " + dev->name;
  }
}

void MY_485_Model::subscribeCurtainCommands(RS485Device* dev) {
  if (!dev || dev->device_type != RS485_DEVICE_CURTAIN || dev->mqtt_prefix.length() == 0) return;
  subscribe_value("m" + dev->mqtt_prefix + "/set");
  subscribe_value("m" + dev->mqtt_prefix + "/set_position");
}

void MY_485_Model::publishCurtainAvailability(RS485Device* dev) {
  if (!dev || dev->device_type != RS485_DEVICE_CURTAIN) return;
  ModelSendSocket(url + ".dev" + String(dev->address) + ".online",
                  dev->online ? "255" : "0");
  if (dev->mqtt_prefix.length() == 0) return;
  pub_value("m" + dev->mqtt_prefix + "/availability", dev->online ? "online" : "offline");
}

void MY_485_Model::publishCurtainState(RS485Device* dev) {
  if (!dev || dev->device_type != RS485_DEVICE_CURTAIN) return;

  const String socket_base = url + ".dev" + String(dev->address);
  if (dev->position >= 0)
    ModelSendSocket(socket_base + ".position",
                    String(curtainPosition(dev, dev->position)));
  ModelSendSocket(socket_base + ".state", curtainState(dev));
  publishCurtainAvailability(dev);

  if (dev->mqtt_prefix.length() == 0) return;

  StaticJsonDocument<192> state_json;
  if (dev->position >= 0)
    state_json["position"] = curtainPosition(dev, dev->position);
  if (dev->target_position >= 0)
    state_json["target_position"] = curtainPosition(dev, dev->target_position);
  state_json["state"]  = curtainState(dev);
  state_json["moving"] = dev->moving;
  if (dev->error.length() > 0)   state_json["error"] = dev->error;

  String payload;
  serializeJson(state_json, payload);
  pub_value("m" + dev->mqtt_prefix + "/state", payload);
  if (dev->position >= 0)
    pub_value("m" + dev->mqtt_prefix + "/position",
              String(curtainPosition(dev, dev->position)));
}

bool MY_485_Model::controlCurtain(uint8_t address, const String& action, int position) {
  RS485Device* dev = findDevice(address);
  if (!dev || dev->device_type != RS485_DEVICE_CURTAIN || pending_address != 0)
    return false;

  String physical_action = action;
  if (dev->curtain_inverted) {
    if (physical_action == "OPEN") physical_action = "CLOSE";
    else if (physical_action == "CLOSE") physical_action = "OPEN";
  }

  if (physical_action == "OPEN" || physical_action == "CLOSE" || physical_action == "STOP") {
    sendCommand(address, physical_action, 1, true);
    return true;
  }
  if (action == "SET_POS" && position >= 0 && position <= 100) {
    sendCommand(address, "SET_POS " + String(curtainPosition(dev, position)), 1, true);
    return true;
  }
  return false;
}

bool MY_485_Model::queueCurtainCommand(uint8_t address, const String& action, int position) {
  RS485Device* dev = findDevice(address);
  if (!dev || dev->device_type != RS485_DEVICE_CURTAIN) return false;

  uint8_t queued_action = RS485_CURTAIN_NONE;
  if      (action == "OPEN")  queued_action = RS485_CURTAIN_OPEN;
  else if (action == "CLOSE") queued_action = RS485_CURTAIN_CLOSE;
  else if (action == "STOP")  queued_action = RS485_CURTAIN_STOP;
  else if (action == "SET_POS" && position >= 0 && position <= 100)
    queued_action = RS485_CURTAIN_SET_POSITION;
  if (queued_action == RS485_CURTAIN_NONE) return false;

  auto rejectFull = [&]() { ++queue_full; return false; };
  if (queued_action == RS485_CURTAIN_STOP) {
    const bool stop_in_flight = pending_request.address == address &&
                                pending_request.control &&
                                pending_request.command == "STOP";
    RS485CurtainCommand reordered[MAX_QUEUED_COMMANDS];
    uint8_t reordered_count = 0;

    // Сначала сохраняем STOP других устройств, затем новый STOP, затем обычные
    // команды. Команды движения этого адреса до STOP уже устарели.
    for (uint8_t i = 0; i < command_queue_count; i++) {
      const RS485CurtainCommand& current =
          command_queue[(command_queue_head + i) % MAX_QUEUED_COMMANDS];
      if (current.action != RS485_CURTAIN_STOP || current.address == address) continue;
      if (reordered_count >= MAX_QUEUED_COMMANDS) return rejectFull();
      reordered[reordered_count++] = current;
    }
    if (!stop_in_flight) {
      if (reordered_count >= MAX_QUEUED_COMMANDS) return rejectFull();
      reordered[reordered_count].address = address;
      reordered[reordered_count].action = RS485_CURTAIN_STOP;
      reordered[reordered_count].position = -1;
      reordered_count++;
    }
    for (uint8_t i = 0; i < command_queue_count; i++) {
      const RS485CurtainCommand& current =
          command_queue[(command_queue_head + i) % MAX_QUEUED_COMMANDS];
      if (current.action == RS485_CURTAIN_STOP) continue;
      if (current.address == address) continue;
      if (reordered_count >= MAX_QUEUED_COMMANDS) return rejectFull();
      reordered[reordered_count++] = current;
    }

    for (uint8_t i = 0; i < MAX_QUEUED_COMMANDS; i++)
      command_queue[i] = i < reordered_count ? reordered[i] : RS485CurtainCommand();
    command_queue_head = 0;
    command_queue_count = reordered_count;
    command_queue_tail = reordered_count % MAX_QUEUED_COMMANDS;
    return true;
  }

  if (command_queue_count >= MAX_QUEUED_COMMANDS) return rejectFull();

  RS485CurtainCommand& queued = command_queue[command_queue_tail];
  queued.address = address;
  queued.action = queued_action;
  queued.position = position;
  command_queue_tail = (command_queue_tail + 1) % MAX_QUEUED_COMMANDS;
  command_queue_count++;
  return true;
}

bool MY_485_Model::hasQueuedStop() {
  for (uint8_t i = 0; i < command_queue_count; i++) {
    if (command_queue[(command_queue_head + i) % MAX_QUEUED_COMMANDS].action == RS485_CURTAIN_STOP)
      return true;
  }
  return false;
}

bool MY_485_Model::processQueuedCommand() {
  if (command_queue_count == 0 || pending_address != 0) return false;

  uint8_t selected = 0;
  for (uint8_t i = 0; i < command_queue_count; i++) {
    if (command_queue[(command_queue_head + i) % MAX_QUEUED_COMMANDS].action == RS485_CURTAIN_STOP) {
      selected = i;
      break;
    }
  }
  const RS485CurtainCommand queued =
      command_queue[(command_queue_head + selected) % MAX_QUEUED_COMMANDS];

  RS485CurtainCommand remaining[MAX_QUEUED_COMMANDS];
  uint8_t remaining_count = 0;
  for (uint8_t i = 0; i < command_queue_count; i++) {
    if (i == selected) continue;
    remaining[remaining_count++] =
        command_queue[(command_queue_head + i) % MAX_QUEUED_COMMANDS];
  }
  for (uint8_t i = 0; i < MAX_QUEUED_COMMANDS; i++)
    command_queue[i] = i < remaining_count ? remaining[i] : RS485CurtainCommand();
  command_queue_head = 0;
  command_queue_count = remaining_count;
  command_queue_tail = remaining_count % MAX_QUEUED_COMMANDS;

  switch (queued.action) {
    case RS485_CURTAIN_OPEN:         return controlCurtain(queued.address, "OPEN");
    case RS485_CURTAIN_CLOSE:        return controlCurtain(queued.address, "CLOSE");
    case RS485_CURTAIN_STOP:         return controlCurtain(queued.address, "STOP");
    case RS485_CURTAIN_SET_POSITION: return controlCurtain(queued.address, "SET_POS", queued.position);
    default:                         return false;
  }
}

void MY_485_Model::processCurtainButtonFeedback() {
  const char* suffixes[] = {".open", ".close", ".stop"};
  const unsigned long now = millis();
  for (RS485Device* dev = devices; dev; dev = dev->next) {
    if (dev->device_type != RS485_DEVICE_CURTAIN) continue;
    for (uint8_t button = 0; button < 3; button++) {
      if (dev->curtain_button_since[button] == 0 ||
          now - dev->curtain_button_since[button] < 1000UL)
        continue;
      dev->curtain_button_since[button] = 0;
      ModelSendSocket(url + ".dev" + String(dev->address) + suffixes[button], "0", true);
    }
  }
}

#endif // MY_485_CURTAIN_H
