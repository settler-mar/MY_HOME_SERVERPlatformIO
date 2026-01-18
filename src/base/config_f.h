#ifndef CONF_CPP
#define CONF_CPP

void defaultConfig()
{

#ifdef MQTT_CLIENT
  config.mqtt_user = "";
  config.mqtt_pass = "";
  config.mqtt_server = "192.168.0.78";
  config.mqtt_topic_on_connect = "myhome/connected";
#endif

  config.name = "ESP";

  config.temp_interval = 10;
  config.update_dir = "http://192.168.0.78:1881/update";
  config.update_file = CONFIG_FILE;
  config.rssi = "0";
  config.hostname = GetNmName(); // WiFi.hostname();

#ifdef ESP_auth_def
  config.www_login = "admin";
  config.www_password = "admin";
#endif
  /*
  config.ssid = WIFI_SSID;
  config.password = WIFI_PASSWORD;
  config.mqtt_server = "192.168.0.78";
  config.mqtt_user = "";
  config.mqtt_pass = "";
  config.name = MQTT_NAME;
  config.temp_interval=10;
  config.update_dir = UPDATE_DIR;
  config.update_file=UPDATE_FILE;
  config.www_login = WWW_LOGIN;
  config.www_password=WWW_PASS;
   */
  return;
}

void saveConfigWiFi()
{
  File configFile = FileFS.open("/config/wifi.jsonl", "w");

  for (int i = 0; i < wifi_cnt; i++)
  {
    DynamicJsonDocument root(128);

    root["ssid"] = wifi_cfg[i].ssid;
    root["password"] = wifi_cfg[i].password;

    serializeJson(root, configFile);
    configFile.println();
  }
}

void saveConfig()
{
  {
    DynamicJsonDocument configJSON(1024);
    configJSON["name"] = config.name;
    configJSON["hostname"] = config.hostname;
    configJSON["temp_interval"] = config.temp_interval;
    configJSON["update_dir"] = config.update_dir;
    configJSON["update_file"] = config.update_file;

    File configFile = FileFS.open("/config/main.json", "w");
    if (!configFile)
    {
      to_debug(3, "Failed to open config file for writing");
      return;
    }
    serializeJson(configJSON, configFile);
  }

#ifdef MQTT_CLIENT
  {
    DynamicJsonDocument configJSON(256);
    configJSON["mqtt_server"] = config.mqtt_server;
    configJSON["mqtt_user"] = config.mqtt_user;
    configJSON["mqtt_pass"] = config.mqtt_pass;
    configJSON["mqtt_topic_on_connect"] = config.mqtt_topic_on_connect;

    File configFile = FileFS.open("/config/mqtt.json", "w");
    if (!configFile)
    {
      to_debug(3, "Failed to open config file for writing");
      return;
    }
    serializeJson(configJSON, configFile);
  }
#endif

#ifdef ESP_auth_def
  {
    DynamicJsonDocument configJSON(256);
    configJSON["www_login"] = config.www_login;
    configJSON["www_password"] = config.www_password;

    File configFile = FileFS.open("/config/user.json", "w");
    if (!configFile)
    {
      to_debug(3, "Failed to open config file for writing");
      return;
    }
    serializeJson(configJSON, configFile);
  }
#endif

  to_debug(3, "Save config fo file");
}

void loadConfigMain()
{
  String path = "/config/main.json";
  File configFile = FileFS.open(path, "r");
  if (!configFile)
  {
    to_debug(3, "Failed to open config file");
    return;
  }
  size_t size = configFile.size();
  std::unique_ptr<char[]> buf(new char[size]);
  configFile.readBytes(buf.get(), size);

  DynamicJsonDocument configJSON(1024);
  deserializeJson(configJSON, buf.get());

  if (configJSON.isNull())
  {
    to_debug(3, "Failed to parse config file");
    return;
  }
  config.name = clearString(configJSON["name"]);
  loadStr(config.hostname, "hostname", configJSON);
  config.hostname = clearString(config.hostname);
  config.temp_interval = StringToInt(configJSON["temp_interval"]);
  config.update_dir = clearString(configJSON["update_dir"]);
  config.update_file = clearString(configJSON["update_file"]);
}

#ifdef MQTT_CLIENT
void loadConfigMQTT()
{
  String path = "/config/mqtt.json";
  File configFile = FileFS.open(path, "r");
  if (!configFile)
  {
    to_debug(3, "Failed to open mqtt config file");
  }
  else
  {
    size_t size = configFile.size();
    std::unique_ptr<char[]> buf(new char[size]);
    configFile.readBytes(buf.get(), size);

    DynamicJsonDocument configJSON(256);
    deserializeJson(configJSON, buf.get());

    if (configJSON.isNull())
    {
      to_debug(3, "Failed to parse mqtt config file");
    }
    else
    {
      config.mqtt_user = clearString(configJSON["mqtt_user"]);
      config.mqtt_pass = clearString(configJSON["mqtt_pass"]);
      config.mqtt_server = clearString(configJSON["mqtt_server"]);
      config.mqtt_topic_on_connect = clearString(configJSON["mqtt_topic_on_connect"]);
    }
  }
}
#endif

#ifdef ESP_auth_def
void loadConfigAuth()
{
  String path = "/config/user.json";
  File configFile = FileFS.open(path, "r");
  if (!configFile)
  {
    to_debug(3, "Failed to open user config file");
  }
  else
  {
    size_t size = configFile.size();
    std::unique_ptr<char[]> buf(new char[size]);
    configFile.readBytes(buf.get(), size);

    DynamicJsonDocument configJSON(256);
    deserializeJson(configJSON, buf.get());

    if (configJSON.isNull())
    {
      to_debug(3, "Failed to parse user config file");
    }
    else
    {
      config.www_login = StringToCharH(configJSON["www_login"].as<String>());
      config.www_password = StringToCharH(configJSON["www_password"].as<String>());

      if (String(config.www_login).length() < 3)
        config.www_login = "admin";
      if (String(config.www_password).length() < 3)
        config.www_password = "admin";

      to_debug();
      to_debug(3, "WWW login:");
      to_debug(3, "user: ", config.www_login);
      to_debug(3, "password: ", config.www_password);
    }
  }
}
#endif

void loadConfigWIFI()
{
  wifi_cnt = 0;
  String path = "/config/wifi.jsonl";
  File configFile = FileFS.open(path, "r");
  if (!configFile)
  {
    // wifiMulti.addAP(wifi_ssid, wifi_password);
    debug_mode = true;
    to_debug(3, "Failed to open wifi config file");
  }
  else
  {
    while (configFile.available())
    {
      String line = configFile.readStringUntil('\n');
      DynamicJsonDocument configJSON(256);
      deserializeJson(configJSON, line);

      if (configJSON.isNull())
      {
        to_debug(3, "Failed to parse wifi config line file");
      }
      else
      {
        wifi_cfg[wifi_cnt].ssid = configJSON["ssid"].as<String>();
        wifi_cfg[wifi_cnt].password = configJSON["password"].as<String>();
        wifi_cnt++;
      }
    }
  }
}

bool loadConfig()
{
  to_debug(3, "Load config file");
  defaultConfig();

  loadConfigMain();
#ifdef MQTT_CLIENT
  loadConfigMQTT();
#endif

#ifdef ESP_auth_def
  loadConfigAuth();
#endif

  loadConfigWIFI();
  to_debug(3, "Load config file successfully");
  return true;
}

void main_config()
{

#ifdef MQTT_CLIENT
  if (server.hasArg("mqtt_server"))
  {
    config.mqtt_server = server.arg("mqtt_server");
    config.mqtt_user = clearString(server.arg("mqtt_user"));
    config.mqtt_pass = clearString(server.arg("mqtt_pass"));
    config.mqtt_topic_on_connect = clearString(server.arg("mqtt_topic_on_connect"));
    saveConfig();
  }
#endif

  if (server.hasArg("network") || server.hasArg("network[]"))
  {
    byte ssid_cnt = 0;
    byte pass_cnt = 0;
    for (uint8_t i = 0; i < server.args(); i++)
    {
      if ((server.argName(i) == "network") || (server.argName(i) == "network[]"))
      {
        wifi_cfg[ssid_cnt].ssid = (String)server.arg(i);
        ssid_cnt++;
      }
      if ((server.argName(i) == "network_pass") || (server.argName(i) == "network_pass[]"))
      {
        wifi_cfg[pass_cnt].password = (String)server.arg(i);
        pass_cnt++;
      }
    }

    wifi_cnt = ssid_cnt;
    to_debug(3, "add wifi", wifi_cnt);
    saveConfigWiFi();
  }

  if (server.hasArg("name"))
  {
    config.temp_interval = StringToInt(server.arg("temp_interval"));
    if (config.temp_interval < 3)
    {
      config.temp_interval = 3;
    }

    config.name = clearString(server.arg("name"));
    config.hostname = clearString(server.arg("hostname"));
    set_host(config.hostname);

    config.update_dir = clearString(server.arg("update_dir"));
    config.update_file = clearString(server.arg("update_file"));

    saveConfig();
  }

#ifdef ESP_auth_def
  if (server.hasArg("www_login"))
  {
    config.www_login = StringToCharH(server.arg("www_login"));
    config.www_password = StringToCharH(server.arg("www_password"));
    saveConfig();
  }
#endif

  DynamicJsonDocument configJSON(3070);

  // configJSON["ssid"] = config.ssid;
  // configJSON["password"] = config.password;

  JsonArray data_ssid = configJSON.createNestedArray("network");
  JsonArray data_pass = configJSON.createNestedArray("network_pass");

  for (int i = 0; i < wifi_cnt; i++)
  {
    data_ssid.add(wifi_cfg[i].ssid);
    data_pass.add(wifi_cfg[i].password);
  }

  configJSON["name"] = config.name;
  configJSON["hostname"] = config.hostname;
  configJSON["temp_interval"] = config.temp_interval;

#ifdef MQTT_CLIENT
  configJSON["mqtt_user"] = config.mqtt_user;
  configJSON["mqtt_pass"] = config.mqtt_pass;
  configJSON["mqtt_server"] = config.mqtt_server;
  configJSON["mqtt_topic_on_connect"] = config.mqtt_topic_on_connect;
#endif

  configJSON["update_dir"] = config.update_dir;
  configJSON["update_file"] = config.update_file;

#ifdef ESP_auth_def
  configJSON["www_login"] = config.www_login;
  configJSON["www_password"] = config.www_password;
#endif

  configJSON["ip"] = config.my_ip;
  configJSON["mac"] = GetMacAddress();
  configJSON["nm_name"] = GetNmName();

  String out;
  serializeJson(configJSON, out);
  server.send(200, "text/html", out);

  return;
}
#endif