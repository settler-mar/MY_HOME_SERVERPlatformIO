
int dimer_val = 0;                 // переменная, которая определяет мощность от 0 до 255
int dimer_power[DIMER_OUT_CNT][2]; // мощность отрисовываемая от 0 до 255
int dimer_power_n[DIMER_OUT_CNT][2];
uint8_t const dimer_pins[] = DIMER_OUT_PINS;
boolean dimer_has_new_power = true;
int dimer_on = true;

#define DIMER_TIM_DIV TIM_DIV256
#define DIMER_TIM_T 10 // 80MGz/(16^TIM_DIV * 50Gz * 2 * 255 * 1.06)
// 80MGz - максимальная частота
// TIM_DIV - делитель для таймера
// 50Gz - частотса сети
// 2 - количество полуволн в периоде = импольсов за 1 период
// 255 - раздрешение димера
// 1.05 - отсекаем края полуволны

int sort_dimer(const void *cmp1, const void *cmp2)
{
  int a[2] = {*((int *)cmp1)};
  int b[2] = {*((int *)cmp2)};

  return a[1] < b[1] ? -1 : (a[1] > b[1] ? 1 : 0);
}

class DIMER_Model : public BaseModule
{
public:
  DIMER_Model(String _name = "dimer");
  void loop();
  void menuItem(JsonDocument &root);
  bool config_http(String url);
  void val(JsonDocument &root);
  void dataIn(String, String);
  String get_name() { return url; };

  void update_power();

private:
  boolean configJson();
  boolean load();
  void init();
  boolean save();
  void new_power();
  byte to_start;

  String baseJson = "/pages_base/dimer.json";

  String url = "dimer";
  String name;

  int power[DIMER_OUT_CNT]; // заданная мощность от 0 до 255

  String addr_val = "m/dimer/val";
};

DIMER_Model *DIMER_Model_el;

void ISR_PREFIX DIMER_handleInterrupt()
{
  detachInterrupt(digitalPinToInterrupt(DIMER_ZC));
  wdtFeed();
  dimer_val = 255;
  if (dimer_has_new_power)
  {
    for (byte i = 0; i < DIMER_OUT_CNT; i++)
    {
      dimer_power[i][0] = dimer_power_n[i][0];
      dimer_power[i][1] = dimer_power_n[i][1];
    }
    dimer_has_new_power = false;
  }

  // пропускаем лампы  снулевой мощностью
  for (dimer_val = 0; dimer_val < DIMER_OUT_CNT; dimer_val++)
  {
    if (dimer_power_n[dimer_val][1] > 0)
    {
      if (dimer_power_n[dimer_val][1] == 255)
        break;
      timer1_write(DIMER_TIM_T * dimer_power_n[dimer_val][1]);
      return;
    }
    else
    {
      digitalWrite(dimer_pins[dimer_power_n[dimer_val][0]], HIGH);
    }
  }

  dimer_on = false;
  // Если все выключены просто ждем
  //timer1_write(DIMER_TIM_T*255);
}

void ISR_PREFIX DIMER_onTimerISR() // обработчик прерывания таймера
{
  if (dimer_val >= DIMER_OUT_CNT)
  {
    for (byte i = 0; i < DIMER_OUT_CNT; i++)
    {
      digitalWrite(dimer_pins[i], LOW);
    }
    attachInterrupt(digitalPinToInterrupt(DIMER_ZC), DIMER_handleInterrupt, DIMER_INTERRUPT_METHOD);
    return;
  }
  int k = 0;
  while (true)
  {
    digitalWrite(dimer_pins[dimer_power_n[dimer_val][0]], HIGH);
    dimer_val++;
    if (dimer_val == DIMER_OUT_CNT)
      break;
    k = dimer_power_n[dimer_val][1] - dimer_power_n[dimer_val - 1][1];
    if (k > 0)
      break;
  }

  if (dimer_val < DIMER_OUT_CNT)
  {
    timer1_write(DIMER_TIM_T * k);
  }
  else
  {
    k = 255 - dimer_power_n[dimer_val - 1][0];
    if (k <= 0)
    {
      timer1_write(DIMER_TIM_T);
    }
    else
    {
      timer1_write(DIMER_TIM_T * k);
    }
  }
  /*
  //ESP.wdtFeed();
  if (dimer_val>0){
    //Serial.println(dimer_val);
    for (byte i=0;i<DIMER_OUT_CNT;i++){
      if(dimer_power[i]==dimer_val){
        digitalWrite(dimer_pins[i], HIGH);
      }
      //if(150==dimer_val){
      //  digitalWrite(DIMER_OUT_PIN, HIGH);
      //}
    }
    dimer_val--;
    timer1_write(DIMER_TIM_T);
  }else if (dimer_val==0){
    digitalWrite(DIMER_OUT_PIN, LOW);
    attachInterrupt(digitalPinToInterrupt(DIMER_ZC), DIMER_handleInterrupt, DIMER_INTERRUPT_METHOD);
    //dimer_val--;
    for (byte i=0;i<DIMER_OUT_CNT;i++){
      digitalWrite(dimer_pins[i], LOW);
    }
  }*/
}

DIMER_Model::DIMER_Model(String _name)
{
  name = _name;

  pinMode(DIMER_ZC, INPUT_PULLUP);
  //pinMode(DIMER_OUT_PIN, OUTPUT);

  for (byte i = 0; i < DIMER_OUT_CNT; i++)
  {
    pinMode(dimer_pins[i], OUTPUT);
    digitalWrite(dimer_pins[i], LOW);
    power[i] = 0;
  }
  to_start = 10 * T_PERIOD;

  configJson();
  load();
  init();
}

boolean DIMER_Model::configJson()
{
  /*tryLoad("DIMER page",baseJson, JSON, 2024);

  JSON["title"]=name;
  JSON["url"]="/"+url;

  configFile = FileFS.open("/pages/"+url+".json", "w");
  if (!configFile) {
    to_debug(3,"Failed to open JSON file for writing");
    return false;
  }
  serializeJson(JSON, configFile);
  return true;*/
}

boolean DIMER_Model::load()
{
  /*tryLoad("ANALOG load config","/config/"+url+".json", root, 1024);

  loadStr(addr_val,"mqtt",root);
  loadInt(dot,"dot",root);*/
}

bool DIMER_Model::save()
{
  /*DynamicJsonDocument root(1024);

  varToDict(addr_val,"mqtt",root);
  varToDict(dot,"interval",root);

  trySave("ANALOG save config","/config/"+url+".json", root);*/
  return true;
}

void DIMER_Model::init()
{
}

void DIMER_Model::loop()
{
  if (to_start)
  {
    to_start--;
    if (to_start == 0)
    {
      dimer_val = DIMER_OUT_CNT;
      timer1_isr_init();
      ;
      timer1_attachInterrupt(DIMER_onTimerISR);
      timer1_enable(DIMER_TIM_DIV, TIM_EDGE, TIM_SINGLE);

      new_power();
      attachInterrupt(digitalPinToInterrupt(DIMER_ZC), DIMER_handleInterrupt, DIMER_INTERRUPT_METHOD);
    }
  }
}

menuItemAdd(DIMER_Model)

    bool DIMER_Model::config_http(String url_)
{
  /*if(url_!="/"+url) return false;

  DynamicJsonDocument root(1024);

  if (server.hasArg("dot")){
    addr_val = server.arg("addr_val");
    dot = StringToInt(server.arg("dot"));
  }

  root["dot"] = dot;
  root["addr_val"]=addr_val;

  if (server.hasArg("dot")){    
    if (!save()) {
      to_debug(3,"Failed to open config file for writing");
      root["err"]="Data updated error.";   
    }else{
      root["msg"]="Data updated.";      
    }
  }

  root["val"]=1;
  root["local_name"] = url;
  
  String out;
  serializeJson(root, out);
  server.send ( 200, "text/html", out );
  return true;*/
}

void DIMER_Model::val(JsonDocument &root)
{
  JsonObject data = root.createNestedObject();
  data["href"] = "/#" + url;
  data["title"] = name;

#if DIMER_OUT_CNT > 1
  JsonArray array2 = data.createNestedArray("data");
  for (int j = 0; j < DIMER_OUT_CNT; j++)
  {
    JsonObject data = array2.createNestedObject();
#else
  {
    byte j = 0;
#endif
    data["code"] = url + "." + String(j);
    data["type"] = "out.analog";
    data["val"] = power[j];
    data["min"] = 0;
    data["max"] = 255;
    data["mqtt"] = addr_val + "/" + String(j);
  }
}

void DIMER_Model::dataIn(String addr, String val)
{
  if (addr08 == "l" + url or addr08 == addr_val)
  {
    if (j < DIMER_OUT_CNT)
    {
      power[j] = StringToInt(val);
      if (power[j] > 255)
      {
        power[j] = 255;
      }
      new_power();
    }
  }
}

void DIMER_Model::new_power()
{
  dimer_has_new_power = true;

  for (byte i = 0; i < DIMER_OUT_CNT; i++)
  {
    dimer_power_n[i][0] = i;
    dimer_power_n[i][1] = 255 - power[i];
  }
  qsort(dimer_power_n, DIMER_OUT_CNT, sizeof(dimer_power_n[0]), sort_dimer);

  if (not dimer_on)
  {
    timer1_write(DIMER_TIM_T * 255);
    dimer_val = DIMER_TIM_T;
  }
}

void DIMER_Model_init()
{
#ifdef DIMER_NAME
  DIMER_Model_el = new DIMER_Model(DIMER_NAME);
#else
  DIMER_Model_el = new DIMER_Model();
#endif
  addModel(DIMER_Model_el);
}