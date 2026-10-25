#ifndef MY_485_CURTAIN_H
#define MY_485_CURTAIN_H

// Шторы RS-485: парсинг ответа, калибровка, очередь команд, MQTT state.
// Включается из my_485.h ПОСЛЕ объявления MY_485_Model.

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

  if (dev->calibration_phase == 1 && dev->state == "open" && !dev->moving) {
    dev->calibration_phase = 2;
    dev->calibration_since = millis();
    status_message = "Calibrating " + dev->name + ": full CLOSE";
    queueCurtainCommand(dev->address, "CLOSE");
    return;
  }

  if (dev->calibration_phase == 2 && dev->state == "closed" && !dev->moving) {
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
  if (!dev || dev->device_type != RS485_DEVICE_CURTAIN || dev->mqtt_prefix.length() == 0) return;
  pub_value("m" + dev->mqtt_prefix + "/availability", dev->online ? "online" : "offline");
}

void MY_485_Model::publishCurtainState(RS485Device* dev) {
  if (!dev || dev->device_type != RS485_DEVICE_CURTAIN || dev->mqtt_prefix.length() == 0) return;

  StaticJsonDocument<192> state_json;
  if (dev->position >= 0)        state_json["position"] = dev->position;
  if (dev->target_position >= 0) state_json["target_position"] = dev->target_position;
  state_json["state"]  = dev->state;
  state_json["moving"] = dev->moving;
  state_json["last_seen"] = dev->last_seen;
  if (dev->error.length() > 0)   state_json["error"] = dev->error;

  String payload;
  serializeJson(state_json, payload);
  pub_value("m" + dev->mqtt_prefix + "/state", payload);
  if (dev->position >= 0)
    pub_value("m" + dev->mqtt_prefix + "/position", String(dev->position));
  publishCurtainAvailability(dev);
}

bool MY_485_Model::controlCurtain(uint8_t address, const String& action, int position) {
  RS485Device* dev = findDevice(address);
  if (!dev || dev->device_type != RS485_DEVICE_CURTAIN || pending_address != 0)
    return false;

  if (action == "OPEN" || action == "CLOSE" || action == "STOP") {
    sendCommand(address, action);
    return true;
  }
  if (action == "SET_POS" && position >= 0 && position <= 100) {
    sendCommand(address, "SET_POS " + String(position));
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
  if (queued_action == RS485_CURTAIN_NONE || command_queue_count >= MAX_QUEUED_COMMANDS)
    return false;

  RS485CurtainCommand& queued = command_queue[command_queue_tail];
  queued.address = address;
  queued.action = queued_action;
  queued.position = position;
  command_queue_tail = (command_queue_tail + 1) % MAX_QUEUED_COMMANDS;
  command_queue_count++;
  return true;
}

void MY_485_Model::processQueuedCommand() {
  if (command_queue_count == 0 || pending_address != 0) return;

  RS485CurtainCommand queued = command_queue[command_queue_head];
  command_queue[command_queue_head] = RS485CurtainCommand();
  command_queue_head = (command_queue_head + 1) % MAX_QUEUED_COMMANDS;
  command_queue_count--;

  switch (queued.action) {
    case RS485_CURTAIN_OPEN:         controlCurtain(queued.address, "OPEN"); break;
    case RS485_CURTAIN_CLOSE:        controlCurtain(queued.address, "CLOSE"); break;
    case RS485_CURTAIN_STOP:         controlCurtain(queued.address, "STOP"); break;
    case RS485_CURTAIN_SET_POSITION: controlCurtain(queued.address, "SET_POS", queued.position); break;
    default: break;
  }
}

#endif // MY_485_CURTAIN_H
