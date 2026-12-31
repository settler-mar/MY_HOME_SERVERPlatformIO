#ifndef HA_DISCOVERY_MODULE_H
#define HA_DISCOVERY_MODULE_H


/**
 * ha_discovery module.  Home Assistant MQTT discovery payloads.
 *
 * Parameters:
 *   HA_DISCOVERY_MAX_ENTITIES    — enables this module (required)
 *   HA_DISCOVERY_MODULE_H        — string (default: #ifndef HA_DISCOVERY_MAX_ENTITIES) (optional)
 *
 * @generated-doc — regenerate with `python3 dev_tool/add_module_docs.py`
 */

#ifndef HA_DISCOVERY_MAX_ENTITIES
#define HA_DISCOVERY_MAX_ENTITIES 32
#endif
struct HA_Discovery_Entity
{
  String component;
  String object_id;
  String name;
};

class HA_Discovery_Model : public BaseModule
{
public:
  HA_Discovery_Model();
  void loop();
  bool config_http(String url);
  void publish(String component, String object_id, JsonDocument &payload,
               String device_id = "", String device_name = "");
  bool remove(String component, String object_id);
  void removeLegacy(String component, String object_id);
  void publishAll();
  void removeAll();
  bool isEnabled() { return enabled; }

private:
  struct PublicationRule
  {
    bool found;
    bool enabled;
    String target;
    String code;
    String name;
    String group;
    String group_id;
    String group_name;
    String component;
  };

  boolean configJson();
  boolean load();
  boolean save(bool new_enabled, const String &new_prefix, JsonArrayConst publications,
               const String &toggle = "", bool disable = false);
  String discoveryTopic(String component, String object_id);
  String gatewayId();
  String gatewayName();
  int findEntity(String component, String object_id);
  int findEntityByKey(String key);
  bool entityDisabled(String key);
  PublicationRule findPublicationRule(String component, String object_id, JsonDocument &payload);
  bool topicMatches(JsonDocument &payload, String code);
  bool pathSelected(JsonVariant paths, String code, String parent, const String &owner, String &component);
  bool codeMatches(String rule_code, String code, String parent);
  void registerEntity(String component, String object_id, String name);
  void disableEntity(String key);
  void enableEntity(String key);

  bool enabled = true;
  String discovery_prefix = "homeassistant";
  bool mqtt_was_connected = false;
  HA_Discovery_Entity entities[HA_DISCOVERY_MAX_ENTITIES];
  String disabled_entities[HA_DISCOVERY_MAX_ENTITIES];
  uint16_t entity_count = 0;
  uint16_t disabled_count = 0;
  DynamicJsonDocument publications_doc = DynamicJsonDocument(4096);
  bool publications_doc_valid = false;
  bool settings_recovered = false;
  bool settings_valid = true;
};

HA_Discovery_Model* ha_discovery_model = nullptr;

HA_Discovery_Model::HA_Discovery_Model()
{
  name = "Home Assistant Discovery";
  url = "ha_discovery";
  configJson();
  load();
}

boolean HA_Discovery_Model::configJson()
{
  // Шаблон страницы сам по себе тривиален — не зависим от /pages_base/ha_discovery.json,
  // чтобы меню не ломалось, если FS-образ ещё не обновлён.
  DynamicJsonDocument JSON(512);
  JSON["type"] = "ha_discovery";
  JSON["title"] = name;
  JSON["url"] = "/" + url;
  JSON["sub-menu"] = "/nav_config.json";

  File configFile = FileFS.open("/pages/" + url + ".json", "w");
  if (!configFile)
    return false;
  serializeJson(JSON, configFile);
  configFile.close();
  return true;
}

boolean HA_Discovery_Model::load()
{
  DynamicJsonDocument root(4096);
  String path = "/config/" + url + ".json";
  if (!loadJsonFile(path, root, &settings_recovered))
  {
    settings_valid = !FileFS.exists(path) && !FileFS.exists(path + ".bak");
    if (!settings_valid) to_debug(3, "HA Discovery config", "Invalid file");
    return false;
  }
  if (!root["publications"].isNull() && !publications_doc.set(root["publications"]))
  {
    settings_valid = false;
    to_debug(3, "HA Discovery config", "Invalid publications");
    return false;
  }
  publications_doc_valid = publications_doc.is<JsonArray>();
  enabled = root["enabled"] | true;
  loadStr(discovery_prefix, "prefix", root);
  discovery_prefix.trim();
  while (discovery_prefix.endsWith("/"))
    discovery_prefix.remove(discovery_prefix.length() - 1);
  if (discovery_prefix.length() == 0)
    discovery_prefix = "homeassistant";
  if (root.containsKey("disabled_entities"))
  {
    JsonArray disabled = root["disabled_entities"];
    for (JsonVariant item : disabled)
    {
      if (disabled_count >= HA_DISCOVERY_MAX_ENTITIES)
        break;
      String key = item.as<String>();
      if (key.length() > 0)
        disabled_entities[disabled_count++] = key;
    }
  }
  return true;
}

boolean HA_Discovery_Model::save(bool new_enabled, const String &new_prefix, JsonArrayConst publications,
                                 const String &toggle, bool disable)
{
  DynamicJsonDocument settings(4096);
  settings["enabled"] = new_enabled;
  settings["prefix"] = new_prefix;
  JsonArray disabled = settings.createNestedArray("disabled_entities");
  for (uint16_t i = 0; i < disabled_count; i++)
    if (disabled_entities[i] != toggle)
      disabled.add(disabled_entities[i]);
  if (disable && toggle.length()) disabled.add(toggle);
  if (!publications.isNull())
    settings["publications"].set(publications);
  else
    settings.createNestedArray("publications");
  if (settings.overflowed() || !saveJsonFileAtomic("/config/" + url + ".json", settings, StorageOther, settings_recovered))
    return false;
  settings_recovered = false;
  return true;
}

String HA_Discovery_Model::gatewayId()
{
  String id = GetMacAddressL();
  id.toLowerCase();
  if (id.length() == 0)
    id = getChipId();
  return id;
}

String HA_Discovery_Model::gatewayName()
{
  String id = gatewayId();
  if (id.length() > 6)
    id = id.substring(id.length() - 6);
  return "MY_HOME ESP " + id;
}

String HA_Discovery_Model::discoveryTopic(String component, String object_id)
{
  return discovery_prefix + "/" + component + "/my_home_" + gatewayId() + "_" + object_id + "/config";
}

int HA_Discovery_Model::findEntity(String component, String object_id)
{
  for (uint16_t i = 0; i < entity_count; i++)
  {
    if (entities[i].component == component && entities[i].object_id == object_id)
      return i;
  }
  return -1;
}

int HA_Discovery_Model::findEntityByKey(String key)
{
  for (uint16_t i = 0; i < entity_count; i++)
    if (key == entities[i].component + "/" + entities[i].object_id)
      return i;
  return -1;
}

bool HA_Discovery_Model::entityDisabled(String key)
{
  for (uint16_t i = 0; i < disabled_count; i++)
  {
    if (disabled_entities[i] == key)
      return true;
  }
  return false;
}

bool HA_Discovery_Model::topicMatches(JsonDocument &payload, String code)
{
  if (code.length() == 0)
    return false;
  const char* fields[] = {
    "state_topic",
    "command_topic",
    "position_topic",
    "set_position_topic",
    "json_attributes_topic",
    "availability_topic"
  };
  for (byte i = 0; i < COUNT(fields); i++)
  {
    if (!payload.containsKey(fields[i]))
      continue;
    String topic = payload[fields[i]].as<String>();
    if (topic == code || topic.endsWith("/" + code) || topic.endsWith("." + code))
      return true;
  }
  return false;
}

bool HA_Discovery_Model::codeMatches(String rule_code, String code, String parent)
{
  if (rule_code.length() == 0)
    return false;
  if (rule_code == code || rule_code == parent)
    return true;
  if (code.startsWith(rule_code + "."))
    return true;
  return false;
}

bool HA_Discovery_Model::pathSelected(JsonVariant paths, String code, String parent, const String &owner, String &component)
{
  if (!paths.is<JsonArray>())
    return false;
  JsonArray arr = paths.as<JsonArray>();
  String short_code = code;
  if (parent.length() > 0 && short_code.startsWith(parent + "."))
    short_code = short_code.substring(parent.length() + 1);
  for (JsonVariant item : arr)
  {
    String path = HA_PublicationAddress::text(item["path"], owner);
    if (path == code || path == short_code)
    {
      component = item["component"].as<String>();
      return true;
    }
  }
  return false;
}

HA_Discovery_Model::PublicationRule HA_Discovery_Model::findPublicationRule(String component, String object_id,
                                                                           JsonDocument &payload)
{
  PublicationRule result;
  result.found = false;
  result.enabled = true;
  result.target = "";
  result.code = "";
  result.name = "";
  result.group = "";
  result.group_id = "";
  result.group_name = "";
  result.component = "";

  if (!publications_doc_valid)
    return result;

  String code = payload["my_home_code"].as<String>();
  String parent = payload["my_home_parent"].as<String>();
  if (code.length() == 0)
    code = object_id;

  JsonArray arr = publications_doc.as<JsonArray>();
  for (JsonVariant item : arr)
  {
    String target = item["target"].as<String>();
    String rule_code = HA_PublicationAddress::text(item["code"]);
    if (target.length() == 0)
      target = "path";
    if (rule_code.length() == 0)
      continue;

    bool match = false;
    String rule_mqtt = item["mqtt"].as<String>();
    if (target == "path")
    {
      match = rule_code == code || rule_code == object_id || topicMatches(payload, rule_code) ||
              (rule_mqtt.length() > 0 && topicMatches(payload, rule_mqtt));
      if (match)
        result.component = item["component"].as<String>();
    }
    else if (target == "device")
      match = codeMatches(rule_code, code, parent);
    else if (target == "device_paths")
    {
      if (codeMatches(rule_code, code, parent))
      {
        match = true;
        if (!pathSelected(item["paths"], code, parent, rule_code, result.component))
          result.enabled = false;
      }
    }

    if (!match)
      continue;

    result.found = true;
    result.target = target;
    result.code = rule_code;
    result.name = item["name"].as<String>();
    result.group = item["group"].as<String>();
    result.group_id = item["group_id"].as<String>();
    result.group_name = item["group_name"].as<String>();
    if (item.containsKey("enabled") && !item["enabled"])
      result.enabled = false;
    return result;
  }
  return result;
}

void HA_Discovery_Model::registerEntity(String component, String object_id, String name)
{
  int index = findEntity(component, object_id);
  if (index < 0)
  {
    if (entity_count >= HA_DISCOVERY_MAX_ENTITIES)
      return;
    index = entity_count++;
    entities[index].component = component;
    entities[index].object_id = object_id;
  }
  entities[index].name = name.length() > 0 ? name : object_id;
}

void HA_Discovery_Model::disableEntity(String key)
{
  if (entityDisabled(key) || disabled_count >= HA_DISCOVERY_MAX_ENTITIES)
    return;
  disabled_entities[disabled_count++] = key;
}

void HA_Discovery_Model::enableEntity(String key)
{
  for (uint16_t i = 0; i < disabled_count; i++)
  {
    if (disabled_entities[i] != key)
      continue;
    for (uint16_t j = i + 1; j < disabled_count; j++)
      disabled_entities[j - 1] = disabled_entities[j];
    disabled_entities[--disabled_count] = "";
    return;
  }
}

void HA_Discovery_Model::publish(String component, String object_id, JsonDocument &payload,
                                 String device_id, String device_name)
{
  if (component.length() == 0 || object_id.length() == 0)
    return;

  String original_component = component;
  PublicationRule rule = findPublicationRule(component, object_id, payload);
  if (rule.component.length() > 0)
    component = rule.component;
  String key = component + "/" + object_id;
  registerEntity(component, object_id, payload["name"].as<String>());
  if (rule.found && rule.name.length() > 0)
    payload["name"] = rule.name;

  if (!settings_valid || !mqtt_connect || start_init)
    return;
  if (!enabled || entityDisabled(key) || (rule.found && !rule.enabled))
  {
    remove(component, object_id);
    if (component != original_component)
      remove(original_component, object_id);
    return;
  }

  if (component != original_component)
    remove(original_component, object_id);

  if (!payload.containsKey("unique_id"))
    payload["unique_id"] = "my_home_" + gatewayId() + "_" + object_id;

  bool group_with_gateway = device_id.length() == 0;
  if (rule.found)
  {
    if (rule.group == "esp")
    {
      group_with_gateway = true;
      device_id = gatewayId();
      device_name = gatewayName();
    }
    else if (rule.group == "separate")
    {
      group_with_gateway = false;
      device_id = rule.code.length() > 0 ? rule.code : object_id;
      if (rule.name.length() > 0)
        device_name = rule.name;
    }
    else if (rule.group == "custom")
    {
      group_with_gateway = false;
      device_id = rule.group_id.length() > 0 ? rule.group_id : rule.group_name;
      if (device_id.length() == 0)
        device_id = rule.code.length() > 0 ? rule.code : object_id;
      device_name = rule.group_name.length() > 0 ? rule.group_name : device_id;
    }
  }

  if (group_with_gateway)
  {
    device_id = gatewayId();
    if (device_name.length() == 0)
      device_name = gatewayName();
  }

  payload.remove("my_home_code");
  payload.remove("my_home_parent");

  if (!payload.containsKey("device"))
  {
    if (device_id.length() == 0)
      device_id = gatewayId();
    if (device_name.length() == 0)
      device_name = payload["name"].as<String>();
    if (device_name.length() == 0)
      device_name = gatewayName();

    JsonObject device = payload.createNestedObject("device");
    JsonArray identifiers = device.createNestedArray("identifiers");
    identifiers.add("my_home_" + gatewayId() + "_" + device_id);
    device["name"] = device_name;
    device["manufacturer"] = "MY_HOME";
  }

  String data;
  serializeJson(payload, data);
  mqtt_pub_retained(discoveryTopic(component, object_id), data);
}

bool HA_Discovery_Model::remove(String component, String object_id)
{
  if (component.length() == 0 || object_id.length() == 0)
    return false;
  if (!settings_valid || !mqtt_connect || start_init)
    return false;
  return mqttPublish(discoveryTopic(component, object_id), "", true);
}

void HA_Discovery_Model::removeLegacy(String component, String object_id)
{
  if (!settings_valid || !mqtt_connect || start_init || component.length() == 0 || object_id.length() == 0)
    return;
  mqtt_pub_retained(discovery_prefix + "/" + component + "/" + object_id + "/config", "");
}

void HA_Discovery_Model::publishAll()
{
  entity_count = 0;
  haDiscoveryModel(_firstModel, false);
}

void HA_Discovery_Model::removeAll()
{
  if (!settings_valid || !mqtt_connect || start_init)
    return;
  for (uint16_t i = 0; i < entity_count; i++)
    remove(entities[i].component, entities[i].object_id);
  haDiscoveryModel(_firstModel, true);
}

void HA_Discovery_Model::loop()
{
  if (!mqtt_connect)
  {
    mqtt_was_connected = false;
    return;
  }
  if (!mqtt_was_connected && !start_init)
  {
    mqtt_was_connected = true;
    publishAll();
  }
}

bool HA_Discovery_Model::config_http(String url_)
{
  if (url_ != "/" + url)
    return false;

  String response_message;
  String response_error;
  if (!settings_valid)
    response_error = "Invalid HA Discovery config";
  else if (server.hasArg("save_settings"))
  {
    bool new_enabled = server.hasArg("enabled") && StringToInt(server.arg("enabled")) == 1;
    String new_prefix = server.arg("prefix");
    new_prefix.trim();
    while (new_prefix.endsWith("/"))
      new_prefix.remove(new_prefix.length() - 1);
    if (new_prefix.length() == 0)
      new_prefix = "homeassistant";

    bool update = server.hasArg("publications");
    DynamicJsonDocument updated_publications(update ? 4096 : 0);
    if (update && (deserializeJson(updated_publications, server.arg("publications")) ||
        !HA_PublicationAddress::normalize(updated_publications.as<JsonVariant>(), false) ||
        updated_publications.overflowed()))
      response_error = "Invalid publications JSON";
    else if (!save(new_enabled, new_prefix, update ? updated_publications.as<JsonArrayConst>() : publications_doc.as<JsonArrayConst>()))
      response_error = "Failed to save settings";
    else
    {
      if (enabled && (!new_enabled || new_prefix != discovery_prefix))
        removeAll();
      enabled = new_enabled;
      discovery_prefix = new_prefix;
      if (update)
      {
        publications_doc = std::move(updated_publications);
        publications_doc_valid = true;
      }
      if (enabled)
        publishAll();
      response_message = "Settings saved";
    }
  }
  else if (server.hasArg("command") && StringToInt(server.arg("command")) == 1)
  {
    publishAll();
    response_message = "Home Assistant Discovery published";
  }
  else if (server.hasArg("command") && StringToInt(server.arg("command")) == 2 && server.hasArg("key"))
  {
    String key = server.arg("key");
    int index = findEntityByKey(key);
    if (index >= 0)
    {
      bool disable = !entityDisabled(key);
      if ((disable && disabled_count >= HA_DISCOVERY_MAX_ENTITIES) ||
          !save(enabled, discovery_prefix, publications_doc.as<JsonArrayConst>(), key, disable))
        response_error = "Failed to save settings";
      else
      {
        if (!disable)
          enableEntity(key);
        else
        {
          disableEntity(key);
          remove(entities[index].component, entities[index].object_id);
        }
        response_message = disable ? "Entity disabled" : "Entity enabled";
        publishAll();
      }
    }
    else
    {
      response_error = "Entity not found";
    }
  }

  if (entity_count == 0)
    publishAll();

  String publications = "[";
  bool render_ok = publications.length() == 1;
  if (publications_doc_valid && render_ok)
  {
    DynamicJsonDocument rule_doc(4096);
    bool first = true;
    for (JsonVariantConst rule : publications_doc.as<JsonArrayConst>())
    {
      rule_doc.clear();
      if (!rule_doc.set(rule) || !HA_PublicationAddress::toText(rule_doc.as<JsonVariant>()) || rule_doc.overflowed())
      {
        render_ok = false;
        break;
      }
      size_t before = publications.length(), length = measureJson(rule_doc);
      if ((!first && !SignalStore::append(publications, ",", 1)) ||
          serializeJson(rule_doc, publications) != length ||
          publications.length() != before + length + (first ? 0 : 1))
      {
        render_ok = false;
        break;
      }
      first = false;
    }
  }
  if (!render_ok || !SignalStore::append(publications, "]", 1))
  {
    server.send(500, "application/json; charset=utf-8", "{\"err\":\"Failed to render publications\"}");
    return true;
  }

  DynamicJsonDocument chunk_doc(512);
  JsonObject root = chunk_doc.to<JsonObject>();
  if (response_message.length())
    root["msg"] = response_message;
  if (response_error.length())
    root["err"] = response_error;
  root["enabled"] = enabled;
  root["prefix"] = discovery_prefix;
  root["mqtt_connected"] = mqtt_connect;
  String out;
  serializeJson(root, out);
  if (out.endsWith("}"))
    out.remove(out.length() - 1);
  out += ",\"entities\":[";
  server.setContentLength(CONTENT_LENGTH_UNKNOWN);
  server.send(200, "application/json; charset=utf-8", "");
  server.sendContent(out);

  for (uint16_t i = 0; i < entity_count; i++)
  {
    String key = entities[i].component + "/" + entities[i].object_id;
    chunk_doc.clear();
    JsonObject item = chunk_doc.to<JsonObject>();
    item["key"] = key;
    item["name"] = entities[i].name;
    item["component"] = entities[i].component;
    item["enabled"] = !entityDisabled(key);
    out = i == 0 ? "" : ",";
    serializeJson(item, out);
    server.sendContent(out);
  }

  server.sendContent("],\"publications\":");
  server.sendContent(publications);
  server.sendContent("}");
  server.sendContent("");
  return true;
}

void haDiscoveryPublish(String component, String object_id, JsonDocument &payload)
{
  if (ha_discovery_model)
    ha_discovery_model->publish(component, object_id, payload);
}

void haDiscoveryPublish(String component, String object_id, JsonDocument &payload,
                        String device_id, String device_name)
{
  if (ha_discovery_model)
    ha_discovery_model->publish(component, object_id, payload, device_id, device_name);
}

void haDiscoveryRemove(String component, String object_id)
{
  if (ha_discovery_model)
    ha_discovery_model->remove(component, object_id);
}

bool haDiscoveryRemoveChecked(String component, String object_id)
{
  return ha_discovery_model && ha_discovery_model->remove(component, object_id);
}

void haDiscoveryRemoveLegacy(String component, String object_id)
{
  if (ha_discovery_model)
    ha_discovery_model->removeLegacy(component, object_id);
}

/**
 * Bridge: translate a transport-neutral Entity into the HA Discovery payload
 * and publish it. Registered as entityOnAdd hook so modules that call
 * entityExpose(entity) get HA publication for free.
 */
void haDiscoveryBridgeFromEntity(const Entity &e)
{
  if (!ha_discovery_model || e.code.length() == 0 || e.component.length() == 0)
    return;
  DynamicJsonDocument payload(1024);
  if (e.name.length())              payload["name"] = e.name;
  if (e.state_topic.length())       payload["state_topic"] = e.state_topic;
  if (e.command_topic.length())     payload["command_topic"] = e.command_topic;
  if (e.unit.length())              payload["unit_of_measurement"] = e.unit;
  if (e.device_class.length())      payload["device_class"] = e.device_class;
  if (e.state_class.length())       payload["state_class"] = e.state_class;
  if (e.availability_topic.length())
  {
    payload["availability_topic"] = e.availability_topic;
    if (e.availability_on.length())  payload["payload_available"]     = e.availability_on;
    if (e.availability_off.length()) payload["payload_not_available"] = e.availability_off;
  }
  payload["my_home_code"] = e.code;
  if (e.parent_code.length())       payload["my_home_parent"] = e.parent_code;
  // Merge component-specific extras (position_topic, payload_on/off, …).
  if (e.extras_json.length())
  {
    DynamicJsonDocument extras(512);
    if (!deserializeJson(extras, e.extras_json))
      for (JsonPair p : extras.as<JsonObject>())
        payload[p.key()] = p.value();
  }
  ha_discovery_model->publish(e.component, e.code, payload, e.device_id, e.device_name);
}

void haDiscoveryBridgeFromEntityRemove(const Entity &e)
{
  if (!ha_discovery_model || e.code.length() == 0 || e.component.length() == 0)
    return;
  ha_discovery_model->remove(e.component, e.code);
}

void HA_Discovery_Model_init()
{
  ha_discovery_model = new HA_Discovery_Model();
  addModel(ha_discovery_model);
  entityOnAdd    = &haDiscoveryBridgeFromEntity;
  entityOnRemove = &haDiscoveryBridgeFromEntityRemove;
}

#endif
