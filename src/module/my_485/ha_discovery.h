#ifndef MY_485_HA_DISCOVERY_H
#define MY_485_HA_DISCOVERY_H

// Home Assistant discovery для устройств RS-485 (NT18B07/NT38D01, curtain,
// air control). Файл включается из my_485.h ПОСЛЕ объявления MY_485_Model.

void MY_485_Model::publishCurtainDiscovery(RS485Device* dev) {
#if defined(HA_DISCOVERY) && defined(MQTT_CLIENT)
  if (!dev || dev->device_type != RS485_DEVICE_CURTAIN ||
      dev->mqtt_prefix.length() == 0) return;

  DynamicJsonDocument discovery(1024);
  discovery["name"] = dev->name;
  discovery["command_topic"] = dev->mqtt_prefix + "/set";
  discovery["position_topic"] = dev->mqtt_prefix + "/position";
  discovery["set_position_topic"] = dev->mqtt_prefix + "/set_position";
  discovery["state_topic"] = dev->mqtt_prefix + "/state";
  discovery["value_template"] = "{{ value_json.state }}";
  discovery["json_attributes_topic"] = dev->mqtt_prefix + "/state";
  discovery["availability_topic"] = dev->mqtt_prefix + "/availability";
  discovery["payload_available"] = "online";
  discovery["payload_not_available"] = "offline";
  discovery["payload_open"] = "OPEN";
  discovery["payload_close"] = "CLOSE";
  discovery["payload_stop"] = "STOP";
  discovery["position_open"] = 100;
  discovery["position_closed"] = 0;
  discovery["my_home_code"] = url + ".dev" + String(localNumber(dev)) + ".position";
  discovery["my_home_parent"] = url + ".dev" + String(localNumber(dev));
  haDiscoveryRemoveLegacy("cover", "my_home_curtain_" + String(localNumber(dev)));
  haDiscoveryPublish("cover", "rs485_curtain_" + String(localNumber(dev)), discovery,
                     "rs485_" + String(localNumber(dev)), dev->name);
#endif
}

void MY_485_Model::publishAirControlDiscovery(RS485Device* dev) {
#if defined(HA_DISCOVERY) && defined(MQTT_CLIENT)
  if (!dev || dev->device_type != RS485_DEVICE_AIR_CONTROL ||
      dev->mqtt_prefix.length() == 0) return;

  const String variables[] = {
    "temperature", "humidity", "pressure", "angle", "valve_angle", "valve_state"
  };
  const String names[] = {
    "Temperature", "Humidity", "Pressure", "Angle", "Valve angle", "Valve state"
  };
  const String units[] = {
    "°C", "%", "mmHg", "°", "°", ""
  };
  const String deviceClasses[] = {
    "temperature", "humidity", "pressure", "", "", ""
  };

  for (byte i = 0; i < COUNT(variables); i++) {
    String objectId = "rs485_air_" + String(localNumber(dev)) + "_" + variables[i];
    DynamicJsonDocument discovery(768);
    discovery["name"] = dev->name + " " + names[i];
    discovery["state_topic"] = dev->mqtt_prefix + "/" + variables[i];
    discovery["state_class"] = "measurement";
    if (units[i].length() > 0)
      discovery["unit_of_measurement"] = units[i];
    if (deviceClasses[i].length() > 0)
      discovery["device_class"] = deviceClasses[i];
    discovery["my_home_code"] = url + ".dev" + String(localNumber(dev)) + "." + variables[i];
    discovery["my_home_parent"] = url + ".dev" + String(localNumber(dev));
    haDiscoveryPublish("sensor", objectId, discovery,
                       "rs485_" + String(localNumber(dev)), dev->name);
  }
#endif
}

void MY_485_Model::removeAirControlDiscovery(RS485Device* dev) {
#if defined(HA_DISCOVERY) && defined(MQTT_CLIENT)
  if (!dev || dev->device_type != RS485_DEVICE_AIR_CONTROL) return;
  const String variables[] = {
    "temperature", "humidity", "pressure", "angle", "valve_angle", "valve_state"
  };
  for (byte i = 0; i < COUNT(variables); i++)
    haDiscoveryRemove("sensor", "rs485_air_" + String(localNumber(dev)) + "_" + variables[i]);
#endif
}

#ifdef MY_485_NT18B07
void MY_485_Model::publishNT18B07Discovery(RS485Device* dev) {
#if defined(HA_DISCOVERY) && defined(MQTT_CLIENT)
  if (!dev || (dev->device_type != RS485_DEVICE_NT18B07 && dev->device_type != RS485_DEVICE_NT38D01) ||
      dev->mqtt_prefix.length() == 0) return;
  uint8_t channel_count = dev->device_type == RS485_DEVICE_NT38D01 ? 1 : NT18B07_CHANNEL_COUNT;
  for (uint8_t channel = 1; channel <= channel_count; channel++) {
    DynamicJsonDocument discovery(640);
    discovery["name"] = dev->name + " channel " + String(channel);
    discovery["state_topic"] = dev->mqtt_prefix + "/temperature/" + String(channel);
    discovery["device_class"] = "temperature";
    discovery["state_class"] = "measurement";
    discovery["unit_of_measurement"] = "°C";
    discovery["my_home_code"] = url + ".dev" + String(localNumber(dev)) + ".temperature" + String(channel);
    discovery["my_home_parent"] = url + ".dev" + String(localNumber(dev));
    haDiscoveryPublish("sensor", "rs485_nt18b07_" + String(localNumber(dev)) + "_" + String(channel), discovery,
                       "rs485_" + String(localNumber(dev)), dev->name);
  }
#endif
}

void MY_485_Model::removeNT18B07Discovery(RS485Device* dev) {
#if defined(HA_DISCOVERY) && defined(MQTT_CLIENT)
  if (!dev || (dev->device_type != RS485_DEVICE_NT18B07 && dev->device_type != RS485_DEVICE_NT38D01)) return;
  uint8_t channel_count = dev->device_type == RS485_DEVICE_NT38D01 ? 1 : NT18B07_CHANNEL_COUNT;
  for (uint8_t channel = 1; channel <= channel_count; channel++)
    haDiscoveryRemove("sensor", "rs485_nt18b07_" + String(localNumber(dev)) + "_" + String(channel));
#endif
}
#endif

void MY_485_Model::removeCurtainDiscovery(RS485Device* dev) {
#if defined(HA_DISCOVERY) && defined(MQTT_CLIENT)
  if (!dev || dev->device_type != RS485_DEVICE_CURTAIN) return;
  haDiscoveryRemove("cover", "rs485_curtain_" + String(localNumber(dev)));
  haDiscoveryRemoveLegacy("cover", "my_home_curtain_" + String(localNumber(dev)));
#endif
}

// Публикует discovery+state для всех штор. Отдельно от haDiscovery(), т.к.
// вызывается при реконнекте MQTT без прохода по остальным типам устройств.
void MY_485_Model::publishAllCurtainDiscovery() {
  for (RS485Device* dev = devices; dev; dev = dev->next) {
    if (dev->device_type == RS485_DEVICE_CURTAIN) {
      publishCurtainDiscovery(dev);
      publishCurtainState(dev);
    } else if (dev->device_type == RS485_DEVICE_NT18B07 || dev->device_type == RS485_DEVICE_NT38D01) {
#ifdef MY_485_NT18B07
      publishNT18B07Discovery(dev);
#endif
    } else if (dev->device_type == RS485_DEVICE_AIR_CONTROL) {
      publishAirControlDiscovery(dev);
    }
  }
}

void MY_485_Model::haDiscovery(bool remove) {
#if MY_485_CUSTOM_MODBUS_ENABLED
  customRuntimeDiscovery(remove);
#endif
  for (RS485Device* dev = devices; dev; dev = dev->next) {
    if (dev->device_type == RS485_DEVICE_CURTAIN) {
      if (remove) removeCurtainDiscovery(dev);
      else { publishCurtainDiscovery(dev); publishCurtainState(dev); }
    } else if (dev->device_type == RS485_DEVICE_NT18B07 || dev->device_type == RS485_DEVICE_NT38D01) {
#ifdef MY_485_NT18B07
      if (remove) removeNT18B07Discovery(dev);
      else        publishNT18B07Discovery(dev);
#endif
    } else if (dev->device_type == RS485_DEVICE_AIR_CONTROL) {
      if (remove) removeAirControlDiscovery(dev);
      else        publishAirControlDiscovery(dev);
    }
  }
}

#endif // MY_485_HA_DISCOVERY_H
