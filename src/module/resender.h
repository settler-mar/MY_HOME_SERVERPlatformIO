
/**
 * resender module.  Forwards messages between addresses with conditions / logic.
 *
 * Parameters:
 *   RESENDER_DEFAULT_CONFIG      — enables this module (required)
 *   RESENDER_OUTPUTS             — transport-neutral metadata for computed
 *                                   outputs: {topic, name, unit, device_class}.
 *                                   Each entry is exposed via the generic
 *                                   EntityRegistry; bridges (HA Discovery,
 *                                   future REST) pick it up on their own.
 *
 * Dependencies: EntityRegistry (via entityExpose)
 *
 * @generated-doc — regenerate with `python3 dev_tool/add_module_docs.py`
 */

#include <base/delaySend.h>
#include <module/reSender/base.h>

class ReSender : public BaseModule {
public:
  ReSender(int, String);
  bool json(String url);
  bool config_http(String url);
  void dataIn(String addr, String val_s);
  void loop();
  void val(JsonDocument& root);
  void haDiscovery(bool remove);

private:
  void configJson();
  void load();
  bool save();
  void init(JsonArray& root);
  bool config_http_root();
#ifdef RESENDER_DEFAULT_EXTRA_RULE
  bool addDefaultRule(JsonArray configs);
#endif
  ReSenderMod* model = nullptr;

};

ReSender::ReSender(int i, String name_) {
  name = name_;
  url = "rewriter-" + String(i);

  configJson();
  load();
}

void ReSender::init(JsonArray& root) {
  ReSenderMod* last_res = nullptr;
  if (model) {
    delete model;
  }

  byte i = 0;
  for (JsonVariant param : root) {
    String addr = param["addr"].as<String>();
    ReSenderMod* res;
    CaseReSenderModule;
    res->setUrl(url+ "-" + String(res->getType()) + ":id=" + String(i));
    String params;
    if (param["param"].is<const char*>())
      params = param["param"].as<String>();
    else
      serializeJson(param["param"], params);
    res->setParams(params);

    if (i == 0) {
      model = res;
    }
    else {
      last_res->next(res);
    }  i++;
    last_res = res;
  }
}

void ReSender::loop() {
  ReSenderLoop(model);
}

#ifdef RESENDER_DEFAULT_EXTRA_RULE
bool ReSender::addDefaultRule(JsonArray configs) {
  if (url != "rewriter-0" || configs.isNull())
    return false;

  DynamicJsonDocument rule(512);
  if (deserializeJson(rule, RESENDER_DEFAULT_EXTRA_RULE))
    return false;
  const int type = rule["type"];
  const String source = rule["addr"].as<String>();
  const String output = rule["param"]["addr_out"].as<String>();
  const String unit = rule["param"]["unit"].as<String>();
  DynamicJsonDocument saved(2048);
  for (JsonObject entry : configs) {
    JsonVariantConst param = entry["param"];
    if (param.is<const char*>()) {
      if (deserializeJson(saved, param.as<const char*>()))
        continue;
      param = saved.as<JsonVariantConst>();
    }
    if (param["addr_out"].as<String>() == output ||
        (entry["type"].as<int>() == type && entry["addr"].as<String>() == source &&
         param["unit"].as<String>() == unit))
      return false;
  }
  const size_t count = configs.size();
  if (configs.add(rule.as<JsonVariantConst>()))
    return true;
  if (configs.size() > count)
    configs.remove(count);
  return false;
}
#endif

void ReSender::load() {
  DynamicJsonDocument root(10000);
  const String path = "/config/" + url + ".json";

  if (!loadJsonFile(path, root)) {
#ifdef RESENDER_DEFAULT_CONFIG
    if (url == "rewriter-0" && !FileFS.exists(path) && !FileFS.exists(path + ".bak")) {
      deserializeJson(root, RESENDER_DEFAULT_CONFIG);
      JsonArray defaults = root.as<JsonArray>();
#ifdef RESENDER_DEFAULT_EXTRA_RULE
      addDefaultRule(defaults);
#endif
      if (!defaults.isNull())
        init(defaults);
      return;
    }
#endif
    to_debug(3, "Failed to open RESENDER config file for reding");
    return;
  }

  JsonArray r = root.is<JsonArray>() ? root.as<JsonArray>() : root["configs"].as<JsonArray>();
#ifdef RESENDER_DEFAULT_EXTRA_RULE
  if (addDefaultRule(r) && !saveJsonFileAtomic(path, root))
    to_debug(3, "Failed to save new ReSender rule", url);
#endif
  init(r);
}

bool ReSender::save() {
  File configFile = FileFS.open("/config/" + url + ".json", "w");
  if (!configFile) {
    to_debug(3, "Failed to open config file for writing");
    return false;
  }

  DynamicJsonDocument roots(5000);
  JsonArray root = roots.createNestedArray("configs");
  byte j = 0;
  ReSenderMod* res = model;
  while (res) {
    JsonObject param = root.createNestedObject();
    param["param"] = res->getParams();
    param["type"] = res->getType();
    param["addr"] = res->getAddr();
    res = res->next();
    j++;
  }serializeJson(root, configFile);

  configFile.close();
  return true;
}

bool ReSender::json(String url_) {
  if (!url_.startsWith("/pages/" + url))
    return false;

  byte pth = StringToInt(url_.substring(url.length() + 8, url_.length() - 5));
  const String NAME_[] = ReSenderModName;
  const String BASE_PATH_[] = ReSenderModConfig;

  DynamicJsonDocument JSON(8000);

  File configFile = FileFS.open("/pages_base/rw/" + BASE_PATH_[pth-1] + ".json", "r");
  if (!configFile) {
    to_debug(3, "Failed to open json file");
    return false;
  }

  size_t size = configFile.size();
  std::unique_ptr<char[]> buf(new char[size]);
  configFile.readBytes(buf.get(), size);
  deserializeJson(JSON, buf.get());
  configFile.close();

  DynamicJsonDocument data(2048);
  configFile = FileFS.open("/pages_base/rw/data.json", "r");
  if (!configFile) {
    to_debug(3, "Failed to open json file");
    return false;
  }

  size = configFile.size();
  std::unique_ptr<char[]> buf2(new char[size]);
  configFile.readBytes(buf2.get(), size);
  deserializeJson(data, buf2.get());
  configFile.close();

  JSON["title"] = NAME_[pth-1];
  JSON["url"] = "/" + url + "-" + pth;

  setMaxListLen(JSON, maxLineCount);

  if (JSON.containsKey("data"))
    for (byte i = 0; i < JSON["data"].size(); i++) {
      data.add(JSON["data"][i]);
    }
    JSON["data"] = data;

  /*{
    File configFile = FileFS.open(url_, "w");
    if (!configFile){
      to_debug(3, "Failed to open JSON file for writing");
      return false;
    }  serializeJson(JSON, configFile);
    configFile.close();
  }*/

    String out;
    serializeJson(JSON, out);
    server.send(200, "text/html", out);
    return true;
    //return handleFileRead(url_);
}

bool ReSender::config_http(String url_) {
  if (!url_.startsWith("/" + url))
    return false;
  

  if (url_ == "/" + url)
    return config_http_root();

  if (!server.hasArg("id"))
    return false;

  byte type = StringToInt(url_.substring(url.length() + 2));
  byte j = 0;
  ReSenderMod* res = model;
  byte id = StringToInt(server.arg("id"));

  while (res && id > j) {
    res = res->next();
    j++;
  }

  if (!res || id != j || res->getType() != type)
    return false;

  if (server.hasArg("type")) {
    to_debug(3, "resender","new config");
    DynamicJsonDocument params(5000);
    for (byte i = 0; i < server.args(); i++) {
      String value_t = server.arg(i);
      String name_t = server.argName(i);
      if (name_t == "plain")
        continue;
      name_t.replace("[]", "");

      if (res->isArrParam(name_t)) {
        if (!params.containsKey(name_t)) {
          params.createNestedArray(name_t);
        }      if (res->isIntParam(name_t))
          params[name_t].add(StringToInt(value_t));
        elif(res->isFloatParam(name_t))
          params[name_t]
          .add(StringToFloat(value_t));
        else params[name_t].add(value_t);
        continue;
      }    if (res->isIntParam(name_t))
        params[name_t] = StringToInt(value_t);
      elif(res->isFloatParam(name_t))
        params[name_t] = StringToFloat(value_t);
      else params[name_t] = value_t;
    }  String out;
    serializeJson(params, out);
    res->setParams(out);
    save();
  }

  DynamicJsonDocument root(2048);
  deserializeJson(root, res->getParams());
  root["id"] = id;
  root["type"] = type;
  root["href"] = "#" + url;
  root["back"] = name;

  String out;
  serializeJson(root, out);
  server.send(200, "text/html", out);
  return true;
}

bool ReSender::config_http_root() {
  DynamicJsonDocument root(3000);

  if (server.hasArg("id")) {
    to_debug(3, "resender root","new config");
    byte mode_cnt = 0;
    byte cnt_a = 0;
    byte cnt_c = 0;
    int i;
    String value_t;
    String name_t;
    DynamicJsonDocument config_root(3000);
    JsonArray data = root.createNestedArray("configs");
    int data_cnt = 0;

    for (i = 0; i < server.args(); i++) {
      value_t = server.arg(i);
      name_t = server.argName(i);

      if (name_t == "mode" || name_t == "mode[]") {
        if (data_cnt == mode_cnt) {
          data.createNestedObject();
          data_cnt++;
        }      data[mode_cnt]["addr"] = value_t;
        mode_cnt++;
      }

      if (name_t == "mode_type" || name_t == "mode_type[]") {
        if (data_cnt == cnt_a) {
          data.createNestedObject();
          data_cnt++;
        }      data[cnt_a]["type"] = StringToInt(value_t);
        cnt_a++;
      }

      if (name_t == "mode_param" || name_t == "mode_param[]") {
        if (data_cnt == cnt_c) {
          data.createNestedObject();
          data_cnt++;
        }      data[cnt_c]["param"] = value_t;
        cnt_c++;
      }
    }
    Serial.println(cnt_c);

    if (data_cnt > mode_cnt) {
      data.remove(mode_cnt);
    }
    Serial.println(mode_cnt);

    init(data);
    if (save()) {
      root["msg"] = "Data updated.";
    }
    else {
      root["err"] = "Data updated error.";
    }  
}

  JsonArray data = root.createNestedArray("mode");
  JsonArray data_m = root.createNestedArray("mode_type");
  JsonArray data_param = root.createNestedArray("mode_param");
  JsonArray data_href = root.createNestedArray("mode_href");
  JsonArray data_name = root.createNestedArray("mode_name");

  ReSenderMod* t = model;
  while (t) {
    data.add(t->getAddr());
    data_m.add(t->getType());
    data_param.add(t->getParams());
    data_href.add(String("#") + url + "-" + String(t->getType()) + ":id=" + String(t->getIndex()));
    data_name.add("config");
    t = t->next();
  }

  root["id"] = url;
  String out;
  serializeJson(root, out);
  server.send(200, "text/html", out);
  return true;
}

void ReSender::configJson() {
  File configFile = FileFS.open("/pages_base/rewriter.json", "r");
  if (!configFile) {
    to_debug(3, "Failed to open json file");
    return;
  }

  size_t size = configFile.size();
  std::unique_ptr<char[]> buf(new char[size]);
  configFile.readBytes(buf.get(), size);

  DynamicJsonDocument JSON(2048);
  deserializeJson(JSON, buf.get());

  JSON["title"] = name;
  JSON["url"] = "/" + url;

  configFile = FileFS.open("/pages/" + url + ".json", "w");
  if (!configFile) {
    to_debug(3, "Failed to open JSON file for writing");
    return;
  }serializeJson(JSON, configFile);
  return;
};

void ReSender::dataIn(String addr, String val_s) {
  ReSenderDataIn(model, addr, val_s);
}

void ReSender::val(JsonDocument& root) {
  ReSenderVal(model, root);
}

void ReSender::haDiscovery(bool remove) {
#ifdef RESENDER_OUTPUTS
  struct ReSenderOutput { const char* code; const char* topic;
                          const char* name; const char* unit;
                          const char* device_class; const char* device_id;
                          const char* device_name; };
  const ReSenderOutput outputs[] = RESENDER_OUTPUTS;
  for (byte i = 0; i < COUNT(outputs); i++) {
    String legacy_code = "recalc_" + String(i);
    String code = outputs[i].code && outputs[i].code[0] ? outputs[i].code : legacy_code;
    if (remove) { entityWithdraw(code); continue; }
#ifdef HA_DISCOVERY
    if (code != legacy_code)
      haDiscoveryRemove("sensor", legacy_code);
#endif
    Entity e;
    e.code         = code;
    e.component    = "sensor";
    e.name         = outputs[i].name;
    e.unit         = outputs[i].unit ? outputs[i].unit : "";
    e.device_class = outputs[i].device_class ? outputs[i].device_class : "";
    e.state_class  = "measurement";
    e.state_topic  = outputs[i].topic;
    e.device_id    = outputs[i].device_id ? outputs[i].device_id : "industrial_panel";
    e.device_name  = outputs[i].device_name ? outputs[i].device_name : "Industrial panel";
    entityExpose(e);
  }
#endif
}

void ReSender_Model_init() {
  const String NAME_[] = RESENDER;

  int cnt = COUNT(NAME_);
  for (int i = 0; i < cnt; i++) {
    addModel(new ReSender(i, NAME_[i]));
  }
}
