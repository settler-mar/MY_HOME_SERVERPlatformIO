#ifndef CONF_CPP
#define CONF_CPP

#ifndef PI
  #define PI 3.141592
#endif

void defaultConfig(){
  //config.ssid = "Settler";
  //config.password = "332018334";

  #ifdef MQTT_CLIENT
    config.mqtt_user = "";
    config.mqtt_pass = "";
    config.mqtt_server = "192.168.0.108";
  #endif

  config.name = "ESP";

  config.temp_interval=10;
  config.update_dir = "http://192.168.0.108:1881/update";
  config.update_file="base";
  config.rssi = "0";

  #ifdef ESP_auth_def
    config.www_login="admin";
    config.www_password="admin";
  #endif
  /*
  config.ssid = WIFI_SSID;
  config.password = WIFI_PASSWORD;
  config.mqtt_server = "192.168.0.108";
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

void saveConfigWiFi() {
    File configFile = SPIFFS.open("/config/wifi.json", "w");
    DynamicJsonBuffer jsonBuffer;
    for(int i=0;i<wifi_cnt;i++){
        JsonObject& root = jsonBuffer.createObject();
        
        root["ssid"] = wifi_cfg[i].ssid;
        root["password"] = wifi_cfg[i].password;

        root.printTo(configFile);
        configFile.println();
    }
}

void saveConfig() {
  DynamicJsonBuffer jsonBuffer;
  {
    JsonObject& configJSON = jsonBuffer.createObject();
    configJSON["name"] = config.name;
    configJSON["temp_interval"] = config.temp_interval;
    configJSON["update_dir"] = config.update_dir;
    configJSON["update_file"] = config.update_file;

    File configFile = SPIFFS.open("/config/main.json", "w");
    if (!configFile) {
      to_debug(3,"Failed to open config file for writing");
      return;
    }
    configJSON.printTo(configFile);
  }

  /*{
    JsonObject& configJSON = jsonBuffer.createObject();
    //configJSON["ssid"] = config.ssid;
    //configJSON["password"] = config.password;

    File configFile = SPIFFS.open("/config/wifi.json", "w");
    if (!configFile) {
      to_debug(3,"Failed to open config file for writing");
      return;
    }
    configJSON.printTo(configFile);
  }*/

  #ifdef MQTT_CLIENT
    {
      JsonObject& configJSON = jsonBuffer.createObject();
      configJSON["mqtt_server"] = config.mqtt_server;
      configJSON["mqtt_user"] = config.mqtt_user;
      configJSON["mqtt_pass"] = config.mqtt_pass;
      
      File configFile = SPIFFS.open("/config/mqtt.json", "w");
      if (!configFile) {
        to_debug(3,"Failed to open config file for writing");
        return;
      }
      configJSON.printTo(configFile);
    }
  #endif

  #ifdef ESP_auth_def
    {
      JsonObject& configJSON = jsonBuffer.createObject();
      configJSON["www_login"] = config.www_login;
      configJSON["www_password"] = config.www_password;
      
      File configFile = SPIFFS.open("/config/user.json", "w");
      if (!configFile) {
        to_debug(3,"Failed to open config file for writing");
        return;
      }
      configJSON.printTo(configFile);
    }
  #endif

  to_debug(3,"Save config fo file");
}

bool loadConfigOld() { 
  to_debug(3,"Load old config file");
  String out;
  String path = "/config.json";
  File configFile = SPIFFS.open(path, "r");
  if (!configFile) {
    to_debug(3,"Failed to open config file");
    return false;
  }

  size_t size = configFile.size();
  if (size > 1024) {
    to_debug(3,"Config file size is too large");
    SPIFFS.remove(path);
    return false;
  }

  // Allocate a buffer to store contents of the file.
  std::unique_ptr<char[]> buf(new char[size]);
  configFile.readBytes(buf.get(), size);

  DynamicJsonBuffer jsonBuffer;
  JsonObject& configJSON = jsonBuffer.parseObject(buf.get());

  if (!configJSON.success()) {
    to_debug(3,"Failed to parse config file");
    return false;
  }

  
 /* const char *ssid=configJSON["ssid"];
  const char *password=configJSON["password"];*/
  
  //config.mqtt_server=StringToChar(configJSON["mqtt_server"]);
  //const char* serverName = configJSON["mqtt_server"];
  config.name = clearString(configJSON["name"]);
  
  //config.ssid = StringToChar(configJSON["ssid"].as<String>());
  //config.password = StringToChar(configJSON["password"].as<String>());
  
  config.temp_interval=StringToInt(configJSON["temp_interval"]);

  #ifdef MQTT_CLIENT
    config.mqtt_user = clearString(configJSON["mqtt_user"]);
    config.mqtt_pass = clearString(configJSON["mqtt_pass"]);
    
    config.mqtt_server=clearString(configJSON["mqtt_server"]);
  #endif

  config.update_dir = clearString(configJSON["update_dir"]);
  config.update_file = clearString(configJSON["update_file"]);

  #ifdef ESP_auth_def
    if (configJSON.containsKey("www_login")) {
      config.www_login = StringToCharH(configJSON["www_login"].as<String>());
    }
    if (configJSON.containsKey("www_password")) {
      config.www_password = StringToCharH(configJSON["www_password"].as<String>());
    }

    if(String(config.www_login).length()<3)config.www_login="admin";
    if(String(config.www_password).length()<3)config.www_password="admin";

    to_debug();
    to_debug(3,"WWW login:");
    to_debug(3,"user: ",config.www_login);
    to_debug(3,"password: ",config.www_password );
  #endif
  
  to_debug();
  if(config.temp_interval<3)config.temp_interval=5;
  
  configJSON.prettyPrintTo(out);
  to_debug(3,out);
  to_debug(3,"Config old load");

  SPIFFS.remove(path);
  saveConfig();
  return true;
}

bool loadConfig() { 
  to_debug(3,"Load config file");
  defaultConfig();

  {
    String path = "/config/main.json";
    File configFile = SPIFFS.open(path, "r");
    if (!configFile) {
      to_debug(3,"Failed to open config file");
      return loadConfigOld();;
    }
    size_t size = configFile.size();
    std::unique_ptr<char[]> buf(new char[size]);
    configFile.readBytes(buf.get(), size);

    DynamicJsonBuffer jsonBuffer;
    JsonObject& configJSON = jsonBuffer.parseObject(buf.get());

    if (!configJSON.success()) {
      to_debug(3,"Failed to parse config file");
      return false;
    }
    config.name = clearString(configJSON["name"]);
    config.temp_interval=StringToInt(configJSON["temp_interval"]);
    config.update_dir = clearString(configJSON["update_dir"]);
    config.update_file = clearString(configJSON["update_file"]);
  }

  #ifdef MQTT_CLIENT
    {
      String path = "/config/mqtt.json";
      File configFile = SPIFFS.open(path, "r");
      if (!configFile) {
        to_debug(3,"Failed to open mqtt config file");
      }else{
        size_t size = configFile.size();
        std::unique_ptr<char[]> buf(new char[size]);
        configFile.readBytes(buf.get(), size);

        DynamicJsonBuffer jsonBuffer;
        JsonObject& configJSON = jsonBuffer.parseObject(buf.get());

        if (!configJSON.success()) {
          to_debug(3,"Failed to parse mqtt config file");
        }else{
          config.mqtt_user = clearString(configJSON["mqtt_user"]);
          config.mqtt_pass = clearString(configJSON["mqtt_pass"]);
          config.mqtt_server=clearString(configJSON["mqtt_server"]);
        }
      }
    }
  #endif

  #ifdef ESP_auth_def
    {
      String path = "/config/user.json";
      File configFile = SPIFFS.open(path, "r");
      if (!configFile) {
        to_debug(3,"Failed to open user config file");
      }else{
        size_t size = configFile.size();
        std::unique_ptr<char[]> buf(new char[size]);
        configFile.readBytes(buf.get(), size);

        DynamicJsonBuffer jsonBuffer;
        JsonObject& configJSON = jsonBuffer.parseObject(buf.get());

        if (!configJSON.success()) {
          to_debug(3,"Failed to parse user config file");
        }else{
          config.www_login = StringToCharH(configJSON["www_login"].as<String>());
          config.www_password = StringToCharH(configJSON["www_password"].as<String>());

          if(String(config.www_login).length()<3)config.www_login="admin";
          if(String(config.www_password).length()<3)config.www_password="admin";

          to_debug();
          to_debug(3,"WWW login:");
          to_debug(3,"user: ",config.www_login);
          to_debug(3,"password: ",config.www_password );
        }
      }
    }
  #endif

  {
    wifi_cnt = 0;
    String path = "/config/wifi.json";
    File configFile = SPIFFS.open(path, "r");
    if (!configFile) {
      //wifiMulti.addAP(wifi_ssid, wifi_password);
      debug_mode = true;
      to_debug(3,"Failed to open wifi config file");
    }else{
      DynamicJsonBuffer jsonBuffer;

      while(configFile.available()) {
        String line = configFile.readStringUntil('\n');
        JsonObject& configJSON = jsonBuffer.parseObject(line); 
        
        if (!configJSON.success()) {
            to_debug(3,"Failed to parse wifi config line file");
        }else{
            wifi_cfg[wifi_cnt].ssid = configJSON["ssid"].as<String>();
            wifi_cfg[wifi_cnt].password = configJSON["password"].as<String>();
            if(!debug_mode){
                wifiMulti.addAP(StringToChar(wifi_cfg[wifi_cnt].ssid), StringToChar(wifi_cfg[wifi_cnt].password));
            }
            wifi_cnt++;
        }
      }
    }
  }
  to_debug(3,"Load config file successfully");
  return true;
}

void main_config(){

  #ifdef MQTT_CLIENT
    if (server.hasArg("mqtt_server")){
      config.mqtt_server = server.arg("mqtt_server");
      config.mqtt_user = clearString(server.arg("mqtt_user"));
      config.mqtt_pass = clearString(server.arg("mqtt_pass"));
      saveConfig();
    }
  #endif
  
  if (server.hasArg("network")||server.hasArg("network[]")){
      byte ssid_cnt = 0;
      byte pass_cnt = 0;
    for ( uint8_t i = 0; i < server.args(); i++ ) {
      if((server.argName( i )=="network") || (server.argName( i )=="network[]")) {
        wifi_cfg[ssid_cnt].ssid = (String)server.arg ( i );
        ssid_cnt++;
      }
      if((server.argName( i )=="network_pass") || (server.argName( i )=="network_pass[]")) {
        wifi_cfg[pass_cnt].password = (String)server.arg ( i );
        pass_cnt++;
      }
    }

    wifi_cnt = ssid_cnt;
    to_debug(3,"add wifi",wifi_cnt);
    saveConfigWiFi();
  }

  if (server.hasArg("name")){
    config.temp_interval = StringToInt(server.arg("temp_interval"));
    if(config.temp_interval<3){
      config.temp_interval=3;
    }

    config.name = clearString(server.arg("name"));

    config.update_dir = clearString(server.arg("update_dir"));
    config.update_file = clearString(server.arg("update_file"));
    
    saveConfig();
  }
  
  #ifdef ESP_auth_def
    if (server.hasArg("www_login")){
      config.www_login = StringToCharH(server.arg("www_login"));
      config.www_password = StringToCharH(server.arg("www_password"));
      saveConfig();
    }
  #endif

  DynamicJsonBuffer jsonBuffer;
  JsonObject& configJSON = jsonBuffer.createObject();
  
  //configJSON["ssid"] = config.ssid;
  //configJSON["password"] = config.password;

  JsonArray& data_ssid = configJSON.createNestedArray("network");
  JsonArray& data_pass = configJSON.createNestedArray("network_pass");

  for(int i=0;i<wifi_cnt;i++){
    data_ssid.add(wifi_cfg[i].ssid);
    data_pass.add(wifi_cfg[i].password);
  }

  configJSON["name"] = config.name;
  configJSON["temp_interval"] = config.temp_interval;

  #ifdef MQTT_CLIENT
    configJSON["mqtt_user"] = config.mqtt_user;
    configJSON["mqtt_pass"] = config.mqtt_pass;
    configJSON["mqtt_server"] = config.mqtt_server;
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
  configJSON.printTo(out);
  server.send ( 200, "text/html", out );
  
  return;
}

#endif