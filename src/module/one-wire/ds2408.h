class ds2408 : public OWModule { 
    public:
      ds2408(OneWire  ds_,byte* addr_,JsonVariant config_): OWModule( ds_,addr_,config_){
        JsonObject& conf = config_;
        
        #ifdef MQTT_CLIENT
          if(conf.containsKey("mqtt")){
            mqtt = conf["mqtt"].as<String>();
          }
        #endif  
        local_name="ds_d."+String(getAddr(1))+":"+String(getAddr(6))+":"+String(getAddr(7));
        
        if(conf.containsKey("role")){
            role = StringToInt(conf["role"].as<String>());
        }
        if(conf.containsKey("invert_")){
            invert_ = StringToInt(conf["invert_"].as<String>());
        }
        if(conf.containsKey("start")){
            start = StringToInt(conf["start"].as<String>());
        }
        if(conf.containsKey("mode")){
            mode = StringToInt(conf["mode"].as<String>());
        }
      }

      virtual void setParamsServer();
      virtual void configParams(JsonVariant,byte is_local = 255);
      virtual void saveParams(File);
      virtual void loop();
      virtual void val(JsonVariant,JsonVariant);
    private:
      #ifdef UN_drebizg
        byte last_satate_dreb[UN_drebizg];
      #endif

      #ifdef MQTT_CLIENT
        String mqtt;
      #endif
      String local_name;

      byte last_satate=0;
      byte role=0;
      byte invert_=0;
      byte start=0;
      byte mode=0;
};

void ds2408::setParamsServer(){
  #ifdef MQTT_CLIENT
    mqtt = server.arg("mqtt");
  #endif

  role=0;
  invert_=0;
  start=0;
  mode=0;

  if(server.hasArg("role")){
    role=StringToInt(server.arg("role"));
  }
  if(server.hasArg("invert_")){
    invert_=StringToInt(server.arg("invert_"));
  }
  if(server.hasArg("start")){
    start=StringToInt(server.arg("start"));
  }
  if(server.hasArg("mode")){
    start=StringToInt(server.arg("mode"));
  }
  for ( uint8_t i = 0; i < server.args(); i++ ) {
    if(server.argName ( i )=="role[]"){
      role=role+StringToInt(server.arg ( i ));
    }
    if(server.argName ( i )=="invert_[]"){
      invert_=invert_+StringToInt(server.arg ( i ));
    }
    if(server.argName ( i )=="start[]"){
      start=start+StringToInt(server.arg ( i ));
    }
    if(server.argName ( i )=="mode[]"){
      mode=mode+StringToInt(server.arg ( i ));
    }
  }
}

void ds2408::configParams(JsonVariant conf,byte is_local){
  JsonObject& c = conf;

  byte val=1;
  if(is_local){
    JsonArray& data = c.createNestedArray("role");
    JsonArray& data2 = c.createNestedArray("invert_");   
    JsonArray& data3 = c.createNestedArray("start");
    JsonArray& data4 = c.createNestedArray("mode"); 
    JsonArray& data5 = c.createNestedArray("val");
    for (int j=0;j<8;j++){
      if(val & role){
        data.add(val);
      }
      if(val & invert_){
        data2.add(val);
      }
      if(val & start){
        data3.add(val);
      }
      if(val & mode){
        data4.add(val);
      }
      if(val & last_satate){
        data5.add(val);
      }
      val=val*2;
    }
  }else{
    c["role"]= role;
    c["invert_"]= invert_;
    c["start"]= start;
    c["mode"]= mode;
  }

  #ifdef MQTT_CLIENT
    c["mqtt"]= mqtt;
  #endif
  if(is_local){
    c["local_name"] = local_name;
  }
}

void ds2408::saveParams(File configFile){
  DynamicJsonBuffer jsonBuffer;
  JsonObject& root = jsonBuffer.createObject();

  JsonArray& data = root.createNestedArray("addr");
  getAddr(data);

  configParams(root,0);

  root.printTo(configFile);
  configFile.println();
}


void ds2408::loop(){
  if(role==0)return; //если нет выключателей то сразу выходим

//Чтение данных выключателя
  selectThis();
  ds_write(0xF5);
  ds_write(0x44);//ALR=0;IM=1;TOG=0;IC=0;CHS1=0;CHS0=1;CRC1=0;CRC0=0
  ds_write(0xFF);
  ds_write(0x44);//ALR=0;IM=1;TOG=0;IC=0;CHS1=0;CHS0=1;CRC1=0;CRC0=0
  ds_write(0xFF);
  byte buf=ds_read();
  
  byte a0=getAddr(0);

  if(a0==0x29 || a0==0x85){
    buf=buf&role;
  }

  #ifdef UN_drebizg
    byte t_buf=buf;
    byte t_buf_n=buf;
    for(int j=0;j<UN_drebizg-1;j++){
      t_buf=t_buf & last_satate_dreb[j];
      t_buf_n=t_buf_n | last_satate_dreb[j];
      last_satate_dreb[j]=last_satate_dreb[j+1];
    }
    last_satate_dreb[UN_drebizg-1]=buf;
        
    buf=t_buf^t_buf_n;
    t_buf=255^buf;
    buf=(last_satate & buf) | (t_buf & t_buf_n);
  #endif

  if(last_satate!=buf){
    if(a0==0x12){
      if(invert_==1){
        buf=!buf;
      }
      if(buf){
        #ifdef MQTT_CLIENT
          mqtt_pub(mqtt,"255");//значение выкл
        #endif
        local_pub(local_name,255);  
      }else{
        #ifdef MQTT_CLIENT
          mqtt_pub(mqtt,"0"); //значение вкл    
        #endif
        local_pub(local_name,0);
      } ;
    };
    if(a0==0x29 || a0==0x85){
      byte j = last_satate^buf;
      byte inv=buf^invert_;
      if(j){
        byte q=0;
        for (;q<8;q++){
          byte mask = 1<<q;
          if(mask&j){
            byte val=mask&inv;
            if(val){
              #ifdef MQTT_CLIENT
                mqtt_pub(mqtt+"/"+String(q),"255");
              #endif
              local_pub(local_name+"."+String(q),255);  
            }else{
              #ifdef MQTT_CLIENT
                mqtt_pub(mqtt+"/"+String(q),"0");
              #endif
              local_pub(local_name+"."+String(q),0);  
            }
          }
        }
      }
    }
    last_satate=buf;
  }
}

void ds2408::val(JsonVariant root,JsonVariant base_){
  JsonArray& array = root;
  JsonObject& data = array.createNestedObject();

  JsonObject& base=base_;
  byte a0=getAddr(0);

  if(a0==0x12){ //для однопортового ds2406
    JsonObject& base=base_;

    data["title"]=base["type"].as<String>()+" ("+base["code"].as<String>()+")";
    data["url"]=base["href"];
    data["code"]=local_name;

    if(role){
      data["type"]="in.didgi";
    }else{
      data["type"]="out.didgi";
    }
    data["val"]=last_satate;
    #ifdef MQTT_CLIENT
      data["mqtt"]=mqtt;
    #endif
    return;
  }

  word val=1;
  int j=0;

  if(a0==0x85){
    j=1;
  }
  for (;j<8;){
    JsonObject& data = array.createNestedObject();
    data["title"]=base["type"].as<String>()+" ("+base["code"].as<String>()+")"+" ["+String(j)+"]";
    data["url"]=base["href"];
    data["code"]=local_name+"."+String(j);
    if(val & role){
      data["type"]="in.didgi";
    }else{
      data["type"]="out.didgi";
    }
    if(val & last_satate){
      data["val"]=255;
    }else{
      data["val"]=0; 
    }
    #ifdef MQTT_CLIENT
      data["mqtt"]=mqtt+"/"+String(j);
    #endif

    val=val*2;
    if(a0==0x85){ //для 2-х портов
      j=j+2;
      if(j>4)return;
    }else{
      j++;
    }
  }
}