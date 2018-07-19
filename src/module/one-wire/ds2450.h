class ds2450 : public OWModule { 
    public:
      ds2450(OneWire  ds_,byte* addr_,JsonVariant config_): OWModule( ds_,addr_,config_){
        JsonObject& conf = config_;
        
        #ifdef MQTT_CLIENT
          if(conf.containsKey("mqtt")){
            mqtt = conf["mqtt"].as<String>();
          }
        #endif  
        local_name="ds_analog."+String(getAddr(1))+":"+String(getAddr(6))+":"+String(getAddr(7));

        selectThis();
        ds_write(0x55); //DS2450_WRITE_COMMAND
        ds_write(0x1c); //DS2450_VCC_CONTROL_BYTE_ADDR_LO
        ds_write(0x00); //DS2450_VCC_CONTROL_BYTE_ADDR_HI
        ds_write(0x40);//DS2450_VCC_POWERED
        ds_read();
        ds_read();
        ds_read();

        selectThis();
        ds_write(0x55); //DS2450_WRITE_COMMAND
        ds_write(0x08); //DS2450_CONTROL_STATUS_DATA_ADDR_LO
        ds_write(0x00); //DS2450_CONTROL_STATUS_DATA_ADDR_HI
        for (byte i = 0; i < 4; i++) {
            ds_write(0x08, 0);//DS2450_8_BIT_RESOLUTION
            ds_read(); // crc
            ds_read();
            ds_read(); // verify data
            ds_write(0x01, 0);//DS2450_POR_OFF_NO_ALARMS_5V_RANGE
            ds_read(); // crc
            ds_read();
            ds_read(); // verify data
        }
      }

      virtual void setParamsServer();
      virtual void configParams(JsonVariant,byte is_local = 255);
      virtual void saveParams(File);
      virtual void loop();
      virtual void val(JsonVariant,JsonVariant);
    private:
      void getAnalog();
      void convertAnalog();
      float value[4];
      int intrval;

      #ifdef MQTT_CLIENT
        String mqtt;
      #endif
      String local_name;
};

void ds2450::setParamsServer(){
  #ifdef MQTT_CLIENT
    mqtt = server.arg("mqtt");
  #endif

  intrval=StringToInt(server.arg("intrval"));
  if(intrval<3)intrval=3;
}

void ds2450::configParams(JsonVariant conf,byte is_local){
  JsonObject& c = conf;

  #ifdef MQTT_CLIENT
    c["mqtt"]= mqtt;
  #endif

  if(is_local){
    c["local_name"] = local_name;

    JsonArray& data = c.createNestedArray("val");
    for(byte i=0;i<4;i++){
        data.add(value[i]);
    }
  }
}

void ds2450::saveParams(File configFile){
  DynamicJsonBuffer jsonBuffer;
  JsonObject& root = jsonBuffer.createObject();

  JsonArray& data = root.createNestedArray("addr");
  getAddr(data);

  configParams(root,0);

  root.printTo(configFile);
  configFile.println();
}

void ds2450::convertAnalog(){
  selectThis();
  ds_write(0x3c, 1);//DS2450_BEGIN_VOLTAGE_CONVERSION
  ds_write(0x0f, 1);//DS2450_REGISTER_4CHANNEL
  ds_write(0xaa, 1);//DS2450_READOUT_CONTROL
  ds_read(); // crc
  ds_read();
}

void ds2450::getAnalog(){
  byte data[12];

  // Serial.println("read ds2450");
  selectThis();
  ds_write(0xaa);  //DS2450_MEMORY_READ_COMMAND
  ds_write(0x00); //DS2450_AD_CHANNELS_ADDR_LO
  ds_write(0x00);//DS2450_AD_CHANNELS_ADDR_HI
  for (byte j = 0; j < 10; j++) { // we need 9 bytes, last one for CRC
    data[j] = ds_read();
  }
  for(byte i=0;i<4;i++){
    value[i]=(float)data[1+i*2] / 50.0;
  }

  return;
}

void ds2450::loop(){
  byte temp_period=(t_sec % (intrval*T_PERIOD));

  if(temp_period==0){
      convertAnalog();
  }

  if(temp_period!=T_PERIOD) return;
  getAnalog();

  for(byte i=0;i<4;i++){
    #ifdef MQTT_CLIENT
        mqtt_pub(mqtt+"."+String(i),String(value[i]));
    #endif
    local_pub(local_name+"."+String(i),value[i]);
  }
}

void ds2450::val(JsonVariant root,JsonVariant base_){
  JsonArray& array = root;
  JsonObject& base=base_;

  for(byte i=0;i<4;i++){
    JsonObject& data = array.createNestedObject();

    data["title"]=base["type"].as<String>()+" ("+base["code_sm"].as<String>()+") ["+String(i)+"]";
    data["url"]=base["href"];
    data["code"]=local_name+"."+String(i);

    data["type"]="in.analog";
    data["val"]=value[i];
    #ifdef MQTT_CLIENT
        data["mqtt"]=mqtt+"."+String(i);
    #endif
  }

}