#define ENS160_OPMODE_REG      uint8_t(0x10)   ///< This 1-byte register sets the Operating Mode of the ENS160.

/* OPMODE(Address 0x10) register mode */
#define ENS160_SLEEP_MODE      uint8_t(0x00)   ///< DEEP SLEEP mode (low power standby).
#define ENS160_IDLE_MODE       uint8_t(0x01)   ///< IDLE mode (low-power).
#define ENS160_STANDARD_MODE   uint8_t(0x02)   ///< STANDARD Gas Sensing Modes.

#define ENS160_TEMP_IN_REG     uint8_t(0x13)   ///< This 2-byte register allows the host system to write ambient temperature data to ENS160 for compensation.
#define ENS160_RH_IN_REG       uint8_t(0x15)   ///< This 2-byte register allows the host system to write relative humidity data to ENS160 for compensation.

class ENS160_Model : public BaseModule {
public:
  ENS160_Model(String name_ = "ENS160");
  boolean sensor();
  bool config_http(String url);
  void val(JsonDocument& root);

private:
  void setTempAndHum();

  unsigned long prev_period;
  void configJson();
  void init();
  String baseJson = "/pages_base/ENS160.json";
  uint8_t addr;

  float aqi = 0; 
  float eco2 = 0;
  float tvoc = 0;

  String mqtt_aqi; 
  String mqtt_eco2;
  String mqtt_tvoc;

  boolean active = false;
  int interval = 5;

  float ambientTemp = 20.0;
  float relativeHumidity = 50.0;
};

void ENS160_Model::configJson() {
  File configFile = FileFS.open(baseJson, "r");
  if (!configFile) {
    to_debug(3, "Failed to open json file");
    return;
  }

  size_t size = configFile.size();
  std::unique_ptr<char[]> buf(new char[size]);
  configFile.readBytes(buf.get(), size);

  DynamicJsonDocument JSON(1024);
  deserializeJson(JSON, buf.get());

  JSON["title"] = name;
  JSON["url"] = "/" + url;

  configFile = FileFS.open("/pages/" + url + ".json", "w");
  if (!configFile) {
    to_debug(3, "Failed to open JSON file for writing");
    return;
  }serializeJson(JSON, configFile);
  return;
}

void ENS160_Model::setTempAndHum()
{
  Serial.println("set temp");
  Serial.println(ENS160_ADDR);
  uint16_t temp = (ambientTemp + 273.15) * 64;
  uint16_t rh = relativeHumidity * 512;
  uint8_t buf[4];

  buf[0] = temp & 0xFF;
  buf[1] = (temp & 0xFF00) >> 8;
  buf[2] = rh & 0xFF;
  buf[3] = (rh & 0xFF00) >> 8;

  Wire.beginTransmission(ENS160_ADDR);
  Wire.write(ENS160_TEMP_IN_REG);
  for (byte i = 0; i < 4; i++){
    Wire.write(buf[i]);
  }
  Wire.endTransmission();  
  delay(50);
}

void ENS160_Model::init() {
  url = "ens160";

  Wire.beginTransmission(ENS160_ADDR);
  byte error = Wire.endTransmission();
  if (error) {
    to_debug(3,"Could not find a valid ENS160 sensor, check wiring! ");
    active = false;
  }else{
    Wire.beginTransmission(ENS160_ADDR);
    Wire.write(ENS160_OPMODE_REG);
    Wire.write(ENS160_STANDARD_MODE);
    Wire.endTransmission();  
    delay(50);
  }

  interval = 5;
  mqtt_aqi = "_/home/" + url + "/aqi"; 
  mqtt_eco2 = "_/home/" + url + "/eco2";
  mqtt_tvoc = "_/home/" + url + "/tvoc";

  configJson();

  DynamicJsonDocument root(1024);

  File configFile = FileFS.open("/config/" + url + ".json", "r");
  if (!configFile) {
    to_debug(3, "Failed to open ENS160 config file for reding");
    return;
  }

  String line = configFile.readStringUntil('\n');
  deserializeJson(root, line);
  if (root.isNull()) {
    to_debug(3, "ENS160 read cofig", "parseObject() failed");
  }
  else {
    mqtt_aqi = root["mqtt_aqi"].as<String>();
    mqtt_eco2 = root["mqtt_eco2"].as<String>();
    mqtt_tvoc = root["mqtt_tvoc"].as<String>();

    interval = StringToInt(root["interval"].as<String>());
    if (interval < MIN_INTERVAL)
      interval = 3;
    active = true;
  }

  setTempAndHum();

  to_debug(2, "ENS160(" + PrintBytes(addr) + ") init", String(name));
}

ENS160_Model::ENS160_Model(String name_) {
  name = name_;
  init();
}

bool ENS160_Model::config_http(String url_) {
  if (url_ != "/" + url)
    return false;

  DynamicJsonDocument root(4096);

  if (server.hasArg("interval")) {
    mqtt_aqi = server.arg("mqtt_aqi");
    mqtt_eco2 = server.arg("mqtt_eco2");
    mqtt_tvoc = server.arg("mqtt_tvoc");    

    interval = StringToInt(server.arg("interval"));
    if (interval < MIN_INTERVAL)
      interval = 3;
    active = true;
  }

  root["mqtt_aqi"] = mqtt_aqi;
  root["mqtt_eco2"] = mqtt_eco2;
  root["mqtt_tvoc"] = mqtt_tvoc;

  root["interval"] = interval;

  if (server.hasArg("interval")) {
    File configFile = FileFS.open("/config/" + url + ".json", "w");
    if (!configFile) {
      to_debug(3, "Failed to open config file for writing");
      root["err"] = "Data updated error.";
    }
    else {
      serializeJson(root, configFile);
      configFile.close();
      root["msg"] = "Data updated.";
    }
  }

  root["val_aqi"] = aqi;
  root["val_eco2"] = eco2;
  root["val_tvoc"] = tvoc;

/*
  switch (sens.getModel()) {
  case SI_Engineering_Samples:
    root["model"] = ("SI engineering samples");
    break;
  case SI_7013:
    root["model"] = ("Si7013");
    break;
  case SI_7020:
    root["model"] = ("Si7020");
    break;
  case SI_7021:
    root["model"] = ("Si7021");
    break;
  case SI_UNKNOWN:
  default:
    root["model"] = ("Unknown");
  }
  
  root["rev"] = sens.getRevision();*/

  root["local_name_aqi"] = url + ".aqi";
  root["local_name_eco2"] = url + ".eco2";
  root["local_name_tvoc"] = url + ".tvoc";

  String out;
  serializeJson(root, out);
  server.send(200, "text/html", out);
  return true;
}

boolean ENS160_Model::sensor() {
  sensor_test(interval);


  Wire.beginTransmission(ENS160_ADDR);    
  // Wire.write(0x03);
  // Wire.write(0x00);
  // Wire.write(0x04);
  Wire.write(0x21);
  Wire.endTransmission();
  delay(55);

  uint8_t _rawData[8] = {0, 0, 0, 0, 0, 0, 0, 0};

  Wire.requestFrom(ENS160_ADDR, 8, (uint8_t)true); 
  Wire.readBytes(_rawData, 8);

  aqi = _rawData[0];
  Serial.println(aqi);
  tvoc = _rawData[1] | ((uint16_t)_rawData[2] << 8);
  eco2 = _rawData[3] | ((uint16_t)_rawData[4] << 8);

  if (active) {
    pub_value(mqtt_aqi, String(aqi));
    pub_value(mqtt_eco2, String(eco2));
    pub_value(mqtt_tvoc, String(tvoc));
  }

  ModelSetLocalStart(url + ".aqi",aqi); 
  ModelSetLocalStart(url + ".eco2",eco2); 
  ModelSetLocalStart(url + ".tvoc",tvoc); 
  return true;
}

void ENS160_Model::val(JsonDocument& root) {
  JsonObject data = root.createNestedObject();
  data["href"] = "/#" + url;
  data["title"] = name;
  JsonArray array2 = data.createNestedArray("data"); 

  {
    JsonObject data = array2.createNestedObject();
    data["code"] = url + ".aqi";
    data["type"] = "in.analog";
    data["val"] = aqi;
    data["mqtt"] = mqtt_aqi;
  } {
    JsonObject data = array2.createNestedObject();
    data["code"] = url + ".eco2";
    data["type"] = "in.analog";
    data["val"] = eco2;
    data["mqtt"] = mqtt_eco2;
  } {
    JsonObject data = array2.createNestedObject();
    data["code"] = url + ".tvoc";
    data["type"] = "in.analog";
    data["val"] = tvoc;
    data["mqtt"] = mqtt_tvoc;
  }
}

void ENS160_Model_init() {
#ifdef ENS160_NAME
  addModel(new ENS160_Model(ENS160_NAME));
#else
  addModel(new ENS160_Model());
#endif
}