
/**
 * AIR_TH module.  AHTx temperature + humidity sensor (I2C).
 *
 * Parameters:
 *   AIR_TH_ADDR                  — enables this module (required)
 *   AIR_TH_NAME                  — flag (optional)
 *
 * @generated-doc — regenerate with `python3 dev_tool/add_module_docs.py`
 */

#ifndef AIR_TH_ADDR
#if AIR_TH_MODE == 0 || AIR_TH_MODE == 1 
  #define AIR_TH_ADDR 0x40
#elif AIR_TH_MODE == 2
  #define AIR_TH_ADDR 0x38
#endif
#endif

#define AHT1X_INIT_REG                    0xE1  //initialization register, for AHT1x only
#define AHT2X_INIT_REG                    0xBE  //initialization register, for AHT2x only
#define AHTXX_STATUS_REG                  0x71  //read status byte register
#define AHTXX_START_MEASUREMENT_REG       0xAC  //start measurement register
#define AHTXX_SOFT_RESET_REG              0xBA  //soft reset register

/* measurement register controls */
#define AHTXX_START_MEASUREMENT_CTRL      0x33  //measurement controls, suspect this is temperature & humidity DAC resolution
#define AHTXX_START_MEASUREMENT_CTRL_NOP  0x00  //NOP control, send after any "AHTXX_START_MEASUREMENT_CTRL..."


#define TRIGGER_TEMP_MEASURE_HOLD  0xE3
#define TRIGGER_HUMD_MEASURE_HOLD  0xE5
#define TRIGGER_TEMP_MEASURE_NOHOLD  0xF3
#define TRIGGER_HUMD_MEASURE_NOHOLD  0xF5

class AIR_THModel : public BaseModule {
public:
  AIR_THModel(String name_ = "AIR_TH");
  boolean sensor();
  bool config_http(String url);
  void val(JsonDocument& root);

private:
  unsigned long prev_period;
  void configJson();
  void init();
  String baseJson = "/pages_base/AIR_TH.json";
  uint8_t addr;

  float temp = 0;
  float hum = 0;

  String mqtt_temp;
  String mqtt_hum;

  boolean active = false;
  int interval = 5;
};

void AIR_THModel::configJson() {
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

void AIR_THModel::init() {
  url = "airth";

  Wire.beginTransmission(AIR_TH_ADDR);
  byte error = Wire.endTransmission();
  if (error) {
    to_debug(3,"Could not find a valid AIR_TH sensor, check wiring! ");
    active = false;
  }

  interval = 5;
  mqtt_temp = "_/home/" + url + "/temp";
  mqtt_hum = "_/home/" + url + "/hum";

  configJson();

  DynamicJsonDocument root(1024);

  File configFile = FileFS.open("/config/" + url + ".json", "r");
  if (!configFile) {
    to_debug(3, "Failed to open AIR_TH config file for reding");
    return;
  }

  String line = configFile.readStringUntil('\n');
  deserializeJson(root, line);
  if (root.isNull()) {
    to_debug(3, "AIR_TH read cofig", "parseObject() failed");
  }
  else {
    mqtt_temp = root["mqtt_temp"].as<String>();
    mqtt_hum = root["mqtt_hum"].as<String>();

    interval = StringToInt(root["interval"].as<String>());
    if (interval < MIN_INTERVAL)
      interval = 3;
    active = true;
  }

  to_debug(2, "AIR_TH(" + PrintBytes(addr) + ") init", String(name));
}

AIR_THModel::AIR_THModel(String name_) {
  name = name_;
  init();
}

bool AIR_THModel::config_http(String url_) {
  if (url_ != "/" + url)
    return false;

  DynamicJsonDocument root(1024);

  if (server.hasArg("interval")) {
    mqtt_temp = server.arg("mqtt_temp");
    mqtt_hum = server.arg("mqtt_hum");

    interval = StringToInt(server.arg("interval"));
    if (interval < MIN_INTERVAL)
      interval = 3;
    active = true;
  }

  root["mqtt_temp"] = mqtt_temp;
  root["mqtt_hum"] = mqtt_hum;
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

  root["val_temp"] = temp;
  root["val_hum"] = hum;

#if AIR_TH_MODE == 0

#elif AIR_TH_MODE == 1 

#elif AIR_TH_MODE == 2
  // #define AIR_TH_ADDR 0x38
#endif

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

  root["local_name_temp"] = url + ".temp";
  root["local_name_hum"] = url + ".hum";

  String out;
  serializeJson(root, out);
  server.send(200, "text/html", out);
  return true;
}

boolean AIR_THModel::sensor() {
  sensor_test(interval);


  #if AIR_TH_MODE == 0 // HDC1080
    Wire.beginTransmission(AIR_TH_ADDR);
    Wire.write(0x00);
    Wire.endTransmission();
    delay(15);
    Wire.requestFrom(AIR_TH_ADDR, 4);
    uint16_t temperatureRaw = 0;
    uint16_t humidityRaw = 0;
    temperatureRaw = temperatureRaw << 8 | Wire.read();
    temperatureRaw = temperatureRaw << 8 | Wire.read();
    humidityRaw = humidityRaw << 8 | Wire.read();
    humidityRaw = humidityRaw << 8 | Wire.read();
    temp = ( (float)temperatureRaw )*165/65536 - 40;
    hum = ( (float)humidityRaw )*100/65536;

  #elif AIR_TH_MODE == 1 // HT21/SI7021
    uint8_t _rawData[3] = {0, 0, 0};
    Wire.beginTransmission(AIR_TH_ADDR);    
    Wire.write(TRIGGER_HUMD_MEASURE_NOHOLD);
    Wire.endTransmission();
    delay(55);
    Wire.requestFrom(AIR_TH_ADDR, 3, (uint8_t)true);
    Wire.readBytes(_rawData, 3);
    unsigned int rawHumidity = ((unsigned int) _rawData[0] << 8) | (unsigned int) _rawData[1];

    // if(check_crc(rawHumidity, _rawData[2]) != 0) return(999); //Error out

    //sensorStatus = rawHumidity & 0x0003; //Grab only the right two bits
    rawHumidity &= 0xFFFC; //Zero out the status bits but keep them in place
    
    //Given the raw humidity data, calculate the actual relative humidity
    float tempRH = rawHumidity / (float)65536; //2^16 = 65536
    hum = -6 + (125 * tempRH); //From page 14

    Wire.beginTransmission(AIR_TH_ADDR);
    Wire.write(TRIGGER_TEMP_MEASURE_NOHOLD);
    Wire.endTransmission();
    delay(55);
    Wire.requestFrom(AIR_TH_ADDR, 3, (uint8_t)true);
    Wire.readBytes(_rawData, 3);
    unsigned int rawTemperature = ((unsigned int) _rawData[0] << 8) | (unsigned int) _rawData[1];

    // if(check_crc(rawTemperature, check_rawData[2]sum) != 0) return(999); //Error out

    //sensorStatus = rawTemperature & 0x0003; //Grab only the right two bits
    rawTemperature &= 0xFFFC; //Zero out the status bits but keep them in place

    //Given the raw temperature data, calculate the actual temperature
    float tempTemperature = rawTemperature / (float)65536; //2^16 = 65536
    temp = -46.85 + (175.72 * tempTemperature); //From page 14


  #elif AIR_TH_MODE == 2 //AHT(AHT10/AHT15/AHT20/AHT21/AHT25/AM2301B/AM2311B) 
    uint8_t _rawData[7] = {0, 0, 0, 0, 0, 0, 0};
    Wire.write(AHTXX_START_MEASUREMENT_REG);      //send measurement command, strat measurement
    Wire.write(AHTXX_START_MEASUREMENT_CTRL);     //send measurement control
    Wire.write(AHTXX_START_MEASUREMENT_CTRL_NOP); //send measurement NOP control
    Wire.endTransmission(true);
    delay(10);

    Wire.requestFrom(AIR_TH_ADDR, 6, (uint8_t)true); //{status, RH, RH, RH+T, T, T, CRC*}, *CRC for AHT2x only
    Wire.readBytes(_rawData, 6);

    uint32_t temperature   = _rawData[3] & 0x0F;                //20-bit raw temperature data
           temperature <<= 8;
           temperature  |= _rawData[4];
           temperature <<= 8;
           temperature  |= _rawData[5];
    temp = ((float)temperature / 0x100000) * 200 - 50;
    
    uint32_t humidity   = _rawData[1];                          //20-bit raw humidity data
           humidity <<= 8;
           humidity  |= _rawData[2];
           humidity <<= 4;
           humidity  |= _rawData[3] >> 4;

    if (humidity > 0x100000) {humidity = 0x100000;}             //check if RH>100, no need to check for RH<0 since "humidity" is "uint"
    hum = ((float)humidity / 0x100000) * 100;
  #endif

/*
  temp = sens.readTemperature();

  hum = sens.readHumidity();
*/
  if (active) {
    pub_value(mqtt_temp, String(temp));
    pub_value(mqtt_hum, String(hum));
  }
  ModelSetLocalStart(url + ".temp", temp);
  ModelSetLocalStart(url + ".hum", hum);
  return true;
}

void AIR_THModel::val(JsonDocument& root) {
  JsonObject data = root.createNestedObject();
  data["href"] = "/#" + url;
  data["title"] = name;
  JsonArray array2 = data.createNestedArray("data"); {
    JsonObject data = array2.createNestedObject();
    data["code"] = url + ".temp";
    data["type"] = "in.analog";
    data["val"] = temp;
    data["mqtt"] = mqtt_temp;
  } {
    JsonObject data = array2.createNestedObject();
    data["code"] = url + ".hum";
    data["type"] = "in.analog";
    data["val"] = hum;
    data["mqtt"] = mqtt_hum;
  }
}

void AIR_TH_Model_init() {
#ifdef AIR_TH_NAME
  addModel(new AIR_THModel(AIR_TH_NAME));
#else
  addModel(new AIR_THModel());
#endif
}