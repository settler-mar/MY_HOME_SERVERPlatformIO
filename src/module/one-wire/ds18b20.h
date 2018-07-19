class ds18b20 : public OWModule { 
    public:
      ds18b20(OneWire  ds_,byte* addr_,JsonVariant config_): OWModule( ds_,addr_,config_){
        JsonObject& conf = config_;
        
        #ifdef MQTT_CLIENT
          if(conf.containsKey("mqtt")){
            mqtt = conf["mqtt"].as<String>();
          }
        #endif  
        local_name="ds_temp."+String(getAddr(1))+":"+String(getAddr(6))+":"+String(getAddr(7));

        selectThis();
        ds_write(0, 1);
        ds_write(0, 1);
        //ds.write(0x1F, 1); //9 bit - 93ms - 0.5*C
        ds_write(0x3F, 1); //10 bit - 187 ms - 0.25*C
        //ds.write(0x5F, 1); //11 bit - 375 ms - 0.125*C
        //ds.write(0x7F, 1); //12 bit - 750 ms - 0.0625*C

        selectThis();
        ds_write(0x48); // copy scratchpad to EEPROM
        delay(15); // wait for end of write
      }

      virtual void setParamsServer();
      virtual void configParams(JsonVariant,byte is_local = 255);
      virtual void saveParams(File);
      virtual void loop();
      virtual void val(JsonVariant,JsonVariant);
    private:
      void getTemp();
      float celsius;
      int intrval;

      #ifdef MQTT_CLIENT
        String mqtt;
      #endif
      String local_name;
};

void ds18b20::setParamsServer(){
  #ifdef MQTT_CLIENT
    mqtt = server.arg("mqtt");
  #endif

  intrval=StringToInt(server.arg("intrval"));
  if(intrval<3)intrval=3;
}

void ds18b20::configParams(JsonVariant conf,byte is_local){
  JsonObject& c = conf;

  #ifdef MQTT_CLIENT
    c["mqtt"]= mqtt;
  #endif

  if(is_local){
      c["local_name"] = local_name;
      c["val"]=celsius;
  }
}

void ds18b20::saveParams(File configFile){
  DynamicJsonBuffer jsonBuffer;
  JsonObject& root = jsonBuffer.createObject();

  JsonArray& data = root.createNestedArray("addr");
  getAddr(data);

  configParams(root,0);

  root.printTo(configFile);
  configFile.println();
}

void ds18b20::getTemp(){
  byte type_s;
  byte data[12];

 
  switch (getAddr(0)) {
    case 0x10:
      //Chip = DS18S20
      type_s = 1;
      break;
    case 0x28:
      //Chip = ds18b20
      type_s = 0;
      break;
    case 0x22:
      //Chip = DS1822;
      type_s = 0;
      break;
    default:
      return ;
  } 
  
  //calculate_temp();
  //delay(1000);     // maybe 750ms is enough, maybe not

  selectThis();
  ds_write(0xBE);         // Read Scratchpad
  
  for (byte i = 0; i < 9; i++) {           // we need 9 bytes
    data[i] = ds_read();
  }
  // Convert the data to actual temperature
  // because the result is a 16 bit signed integer, it should
  // be stored to an "int16_t" type, which is always 16 bits
  // even when compiled on a 32 bit processor.
  int16_t raw = (data[1] << 8) | data[0];
  if (type_s) {
    raw = raw << 3; // 9 bit resolution default
    if (data[7] == 0x10) {
      // "count remain" gives full 12 bit resolution
      raw = (raw & 0xFFF0) + 12 - data[6];
    }
  } else {
    byte cfg = (data[4] & 0x60);
    // at lower res, the low bits are undefined, so let's zero them
    if (cfg == 0x00) raw = raw & ~7;  // 9 bit resolution, 93.75 ms
    else if (cfg == 0x20) raw = raw & ~3; // 10 bit res, 187.5 ms
    else if (cfg == 0x40) raw = raw & ~1; // 11 bit res, 375 ms
    //// default is 12 bit resolution, 750 ms conversion time
  }
  
  celsius = (float)raw / 16.0;

  
  return;
}

void ds18b20::loop(){
  byte temp_period=(t_sec % (intrval*T_PERIOD));
  if(temp_period!=0) return;
  getTemp();

  #ifdef MQTT_CLIENT
    mqtt_pub(mqtt,String(celsius));
  #endif
  local_pub(local_name,celsius);
  
}

void ds18b20::val(JsonVariant root,JsonVariant base_){
  JsonArray& array = root;
  JsonObject& data = array.createNestedObject();

  JsonObject& base=base_;

  data["title"]=base["type"].as<String>()+" ("+base["code_sm"].as<String>()+")";
  data["url"]=base["href"];
  data["code"]=local_name;

  data["type"]="in.analog";
  data["val"]=celsius;
  #ifdef MQTT_CLIENT
    data["mqtt"]=mqtt;
  #endif

}