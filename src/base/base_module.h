class BaseModule {
public:
  virtual void loop() {}; // для обычных задач
  virtual void loopFast() {};
  virtual void loopSecond() {};
  virtual boolean sensor() { return false; }; // для сентсоров если не нужна сверх опреративность
  virtual void render() {}; // только для отрисовки. выполлняется после всех data и loop
  virtual void menuItem(JsonDocument& root) {
    JsonObject data = root.createNestedObject();
    data["title"] = name;
    data["url"] = "/#" + url;
  };
  virtual bool config_http(String url) { return false; };
  virtual bool json(String url) { return false; };
  virtual void val(JsonDocument& root) {};
  virtual void mqttIn(String, String, byte, String) {};

  virtual void dataIn(String, String) {};
  virtual void dataIn(String, String, String, byte) {};

  virtual void initAddrArhive() {};

  String get_name() { return url; };
  BaseModule* next() { return _next; }void next(BaseModule* r) { _next = r; }

private:
  BaseModule* _next = nullptr;

protected:
  String name = "NONAME";
  String url = "";
};

void addModel(BaseModule* model) {
  to_debug(3, "add model", model->get_name());
  if (!_lastModel) {
    _firstModel = model;
    _lastModel = model;
  }
  else {
    _lastModel->next(model);
    _lastModel = model;
  }_lastModel->next(nullptr);
}

void sensorModel(BaseModule* model) {
  if (!model) {
    _lastSensor = _firstModel;
    return;
  }if (model->sensor()) {
    _lastSensor = model->next();
    if (!_lastSensor)
      _lastSensor = _firstModel;
  }
  else {
    sensorModel(model->next());
  }
}

void loopModel(BaseModule* model) {
  if (!model) {
    return;
  }model->loop();
  loopModel(model->next());
}

void loopModelFast(BaseModule* model) {
  if (!model)
    return;
  model->loopFast();
  loopModelFast(model->next());
}

void loopSecondModel(BaseModule* model) {
  if (!model)
    return;
  model->loopSecond();
  loopSecondModel(model->next());
}

void renderModel(BaseModule* model) {
  if (!model) {
    return;
  }model->render();
  renderModel(model->next());
}

void navModel(BaseModule* model, JsonDocument& root) {
  if (!model)
    return;
  model->menuItem(root);
  navModel(model->next(), root);
}

bool httpModel(BaseModule* model, String url) {
  if (!model)
    return false;

  if (model->config_http(url))
    return true;
  return httpModel(model->next(), url);
}

bool jsonModel(BaseModule* model, String url) {
  if (!model)
    return false;

  if (model->json(url))
    return true;
  return jsonModel(model->next(), url);
}

void valModel(BaseModule* model, JsonDocument& root) {
  if (!model)
    return;

  model->val(root);
  valModel(model->next(), root);
}

void DataSet(BaseModule* model, String addr, String val_s, String addr08, byte j) {
  if (!model)
    return;
  if (j != 255)
    model->dataIn(addr, val_s, addr08, j);
  model->dataIn(addr, val_s);
  DataSet(model->next(), addr, val_s, addr08, j);
  wdtFeed();
}

void DataSetStart(String addr, String val_s, String addr_str08, byte j) {
  // Serial.print("DataSetStart: ");
  // Serial.print(addr);Serial.print(" ");
  // Serial.print(val_s);Serial.print(" ");
  // Serial.print(addr_str08);Serial.print(" ");
  // Serial.println(j);
  updateLocalStore(addr, val_s);

  DataSet(_firstModel, addr, val_s, addr_str08, j);
}

void pub_value(String addr, byte j, String val) {
  String type = addr.substring(0, 1);
  addr = addr.substring(1);
  if (addr == "")
    return;

  String addrF = (j == 255) ? addr : addr + "/" + String(j);

#ifdef MQTT_CLIENT
  if (type == "m") {
    mqtt_pub(addrF, val);
    return;
  }
#endif

#ifdef NARODMON_CLIENT
  if (type == "n") {
    narodmon_pub(addrF, val);
    return;
  }
#endif

#ifdef MODULE2MODULE
  if (type == "e") {
    byte i = addr.indexOf(":");
    if (i < 5)
      return;
    String name = addr.substring(1, i);
    addr = 'l' + addr.substring(i + 1);
    BaseModule* model = _firstModel;
    while (model) {
      if (model->get_name() == name) {
        String addr08 = "";
        if (j == 255) {
          j = addr.lastIndexOf(".");

          if (j > 0 && addr.length() - 4 < j) { //что б ограничить 2-мя знаками
            addr08 = addr.substring(0, j);
            j = StringToInt(addr.substring(j + 1));
          }
        }
        else {
          addr08 = addr;
          addr += '.' + String(j);
        }      if (j == 255) {
          model->dataIn(addr, val);
        }
        else {
          model->dataIn(addr, val, addr08, j);
        }      return;
      }    model = model->next();
    }  return;
  }
#endif

  if (type == "l") {
    if (j != 255) {
      String str_p08 = addr + "." + String(j);
      ModelSetLocalStart(addr, val, str_p08, j);
    }
    else {
      ModelSetLocalStart(addr, val);
    }  return;
  }
}

void pub_value(String addr, unsigned int val) {
  pub_value(addr, 255, String(val));
  /*Serial.print("pub_value ");
  Serial.print(addr);
  Serial.print(" ");
  Serial.println(val);*/
}

void pub_value(String addr, String val) {
  pub_value(addr, 255, val);
}

void pub_value_t(String addr, unsigned int val) {
  pub_value_t(addr, 255, String(val));
}
void pub_value_t(String addr, String val) {
  pub_value_t(addr, 255, val);
}

unsigned int pub_value_t_last = 0;
String pub_value_t_addr[30];
byte pub_value_t_j[30];
String pub_value_t_val[30];
void pub_value_t(String addr, byte j, String val) {
  if (pub_value_t_last >= 30)
    return;
  pub_value_t_addr[pub_value_t_last] = addr;
  pub_value_t_j[pub_value_t_last] = j;
  pub_value_t_val[pub_value_t_last] = val;
  pub_value_t_last++;
}
void pub_value_t_send() {
  if (pub_value_t_last == 0)
    return;
  wdtFeed();
  for (unsigned int j = 0; j < pub_value_t_last; j++) {
    pub_value(pub_value_t_addr[j], pub_value_t_j[j], pub_value_t_val[j]);
  }pub_value_t_last = 0;
}

void subscribe_value(String addr) {
  String type = addr.substring(0, 1);
  addr = addr.substring(1);
  if (addr == "")
    return;

#ifdef MQTT_CLIENT
  if (type == "m") {
    mqtt_add_out(addr);
    return;
  }
#endif

  if (type == "l") {
    return;
  }
}

void loopInitAddrArhive(BaseModule* model) {
  if (!model)
    return;
  model->initAddrArhive();
  loopInitAddrArhive(model->next());
}

String localAddrBase[localAddrMaxCnt];
String localValueBase[localAddrMaxCnt];
int localValueCnt = 0;

void startInitAddrArhive() {
  loopInitAddrArhive(_firstModel);
}

int arhiveGetId(String addr) {
  for (int i = 0; i < localValueCnt; i++) {
    if (localAddrBase[i] == addr) {
      return i;
    }
  }return -1;
}

void addAddrArhive(String addr, bool onLoad, String value) {
  //Serial.print("-- addAddrArhive ");
  //Serial.println(addr);
  if (arhiveGetId(addr) == -1) {
    if (localValueCnt == localAddrMaxCnt) {
      to_debug(3, "Loacal store full!!!");
      return;
    }  // Serial.print("-- add ");
    // Serial.println(addr);
    localAddrBase[localValueCnt] = addr;
    localValueBase[localValueCnt] = value;
    localValueCnt++;
  }
}

String getAddrArhive(String addr) {
  int i = arhiveGetId(addr);
  if (i < 0) {
    return "-";
  }return localValueBase[i];
}

void updateLocalStore(String addr, String val) {
  int i = arhiveGetId(addr);
  if (i >= 0) {
    localValueBase[i] = val;
  }
}

/*
void startInitAddrArhive(){
  #ifdef ESP32
    File dir = FileFS.open("/tmp");
  #else
    Dir dir = FileFS.openDir("/tmp/");
  #endif
  while_dir(){
    #ifdef ESP32
      FileFS.remove("/tmp/" + (String)file.name());
    #else
      FileFS.remove(dir.fileName());
    #endif
    #ifdef ESP32
      file = dir.openNextFile();
    #endif
  }

  loopInitAddrArhive(_firstModel);

  #ifdef ESP32
    dir = FileFS.open("/addr");
  #else
    dir = FileFS.openDir("/addr/");
  #endif
  while_dir_(){
    #ifdef ESP32
      FileFS.rename("/addr/" + (String)file.name(), "/tmp/" + (String)file.name());
    #else
      String file_name = dir.fileName();
      file_name.replace("/addr/","/tmp/");
      FileFS.rename(dir.fileName(),file_name);
    #endif
    #ifdef ESP32
      file = dir.openNextFile();
    #endif
  }

  Serial.println("Saved addr:");
  String out=config.name+"\n";
  #ifdef ESP32
    dir = FileFS.open("/tmp");
  #else
    dir = FileFS.openDir("/tmp");
  #endif
  while_dir_(){
    #ifdef ESP32
      String filename = (String)dir.name();
      FileFS.rename("/tmp/" + (String)file.name(), "/addr/" + (String)file.name());
    #else
      String filename = dir.fileName();
      filename.replace("/tmp/","/addr/");
      FileFS.rename(dir.fileName(), filename);
    #endif
    Serial.print("* ");
    Serial.println(filename);
    #ifdef ESP32
      file = dir.openNextFile();
    #endif
  }
}

void addAddrArhive(String addr,bool onLoad, String value){
  String p = "/addr/";
  if(onLoad){
    if(FileFS.exists("/addr/"+addr)){
      FileFS.rename("/addr/"+addr, "/tmp/"+addr);
      return;
    }
    p = "/tmp/";
  }if(!FileFS.exists(p+addr)){
    File file = FileFS.open(p+addr, "w");
    file.print(value);
    file.close();
  }
}

String getAddrArhive(String addr){
  if(!FileFS.exists("/addr/"+addr)){
    return "-";
  }String data="";
  File f = FileFS.open("/addr/"+addr, "r");
  while (f.available()){
    data += char(f.read());
  }f.close();
  return data;
}
/**/

float getAddrArhiveF(String addr) {
  String v = getAddrArhive(addr);
  return StringToFloat(v);
}
