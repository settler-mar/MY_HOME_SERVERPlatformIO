// #include <Encoder.h>
//https://github.com/PaulStoffregen/Encoder

struct EncoderMY_STRUCT
{
  uint8_t pinA;
  uint8_t pinB;
  String name;
};
int EncoderMY_counter[ENCODER_CNT];
uint8_t EncoderMY_firstPin[ENCODER_CNT];
uint8_t EncoderMY_secondPin[ENCODER_CNT];

#ifdef ENCODER_TYPE2
#define EncoderMY_INTERRUPT_SETUP(i)                                                           \
  case i:                                                                                      \
    attachInterrupt(digitalPinToInterrupt(conf.pinA), EncoderMY_interrupt_counter##i, CHANGE); \
    break;

#define EncoderMY_INTERRUPT_CB(i)                                                 \
  static void ISR_PREFIX EncoderMY_interrupt_counter##i()                         \
  {                                                                               \
    if (digitalRead(EncoderMY_secondPin[i]) ^ digitalRead(EncoderMY_firstPin[i])) \
      EncoderMY_counter[i]++;                                                     \
    else                                                                          \
      EncoderMY_counter[i]--;                                                     \
  };
#else
#define EncoderMY_INTERRUPT_SETUP(i)                                                           \
  case i:                                                                                      \
    attachInterrupt(digitalPinToInterrupt(conf.pinA), EncoderMY_interrupt_counter##i, RISING); \
    break;

#define EncoderMY_INTERRUPT_CB(i)                         \
  static void ISR_PREFIX EncoderMY_interrupt_counter##i() \
  {                                                       \
    if (digitalRead(EncoderMY_secondPin[i]))              \
      EncoderMY_counter[i]++;                             \
    else                                                  \
      EncoderMY_counter[i]--;                             \
  };
#endif

class EncoderMY : public BaseModule
{
public:
  EncoderMY(EncoderMY_STRUCT, byte num);
  void loopFast();
  void menuItem(JsonDocument &root);
  bool config_http(String url);
  void val(JsonDocument &root);
  String get_name() { return url; };

private:
  void configJson();
  void loadData();

  //Encoder enc;

  String baseJson = "/pages_base/encoder.json";
  String name;
  String url;

  String mqtt_left = "m/encoder/left";
  String mqtt_right = "m/encoder/right";

  byte prewVal = 255;
  byte index = 0;
};

EncoderMY *encoder_models[ENCODER_CNT];

EncoderMY_INTERRUPT_CB(0)
#if ENCODER_CNT > 1
    EncoderMY_INTERRUPT_CB(1)
#endif
#if ENCODER_CNT > 2
        EncoderMY_INTERRUPT_CB(2)
#endif

            void EncoderMY::configJson()
{
  File configFile = FileFS.open(baseJson, "r");
  if (!configFile)
  {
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
  if (!configFile)
  {
    to_debug(3, "Failed to open JSON file for writing");
    return;
  }
  serializeJson(JSON, configFile);
  return;
}

void EncoderMY::loadData()
{
  DynamicJsonDocument root(1024);

  File configFile = FileFS.open("/config/" + url + ".json", "r");
  if (!configFile)
  {
    to_debug(3, "Failed to open ENCODER config file for reding");
    return;
  }

  String line = configFile.readStringUntil('\n');
  deserializeJson(root, line);
  if (root.isNull())
  {
    to_debug(3, "parseObject() failed");
    return;
  }

  mqtt_right = root["mqtt_right"].as<String>();
  mqtt_left = root["mqtt_left"].as<String>();
}

EncoderMY::EncoderMY(EncoderMY_STRUCT conf, byte num)
{
  url = "encoder-" + String(conf.pinA);
  name = conf.name.length() > 3 ? conf.name : "Encoder";

  //enc = Encoder(conf.pinA,conf.pinB);
  pinMode(conf.pinA, INPUT);
  pinMode(conf.pinB, INPUT);
  index = num;
  EncoderMY_firstPin[index] = conf.pinA;
  EncoderMY_secondPin[index] = conf.pinB;
  EncoderMY_counter[index] = 0;
  switch (num)
  {
    EncoderMY_INTERRUPT_SETUP(0)
#if ENCODER_CNT > 1
        EncoderMY_INTERRUPT_SETUP(1)
#endif
#if ENCODER_CNT > 2
            EncoderMY_INTERRUPT_SETUP(2)
#endif
  }

  configJson();

  loadData();
}

void EncoderMY::loopFast()
{
  // Serial.print(digitalRead(13)?"0":"1");
  // Serial.print(" ");
  // Serial.println(digitalRead(10)?"0":"1");
  // int32_t result = enc.readAndReset();
  if (EncoderMY_counter[index])
  {
    // Serial.println(EncoderMY_counter[index]);
    boolean dir = EncoderMY_counter[index] < 0;
    byte cnt = dir ? -EncoderMY_counter[index] : EncoderMY_counter[index];
    EncoderMY_counter[index] = 0;
    // Serial.print(dir);
    // Serial.print(" ");
    // Serial.println(cnt);

    for (byte i = 0; i < cnt; i++)
    {
      pub_value(dir ? mqtt_right : mqtt_left, String(prewVal));
      //to_debug(2,url,result == DIR_CW ? "Right" : "Left");
      ModelSetLocalStart(url + (dir ? ".right" : ".left"), String(prewVal));
      prewVal--;
      if (prewVal < 200)
        prewVal = 255;
    }
  }
}

void EncoderMY::menuItem(JsonDocument &root)
{
  JsonObject data = root.createNestedObject();
  data["title"] = name;
  data["url"] = "/#" + url;
}

bool EncoderMY::config_http(String url_)
{
  uint8_t i;

  if (url_ != "/" + url)
    return false;

  DynamicJsonDocument root(1024);

  if (server.hasArg("id"))
  {
    mqtt_right = (String)server.arg("mqtt_right");
    mqtt_left = (String)server.arg("mqtt_left");

    root["mqtt_left"] = mqtt_left;
    root["mqtt_right"] = mqtt_right;

    //тут делаем запись в фаил
    File configFile = FileFS.open("/config/" + url + ".json", "w");
    if (!configFile)
    {
      to_debug(3, "Failed to open config file for writing");
      return false;
    }
    else
    {
      serializeJson(root, configFile);
      configFile.close();
    }
  }

  root["mqtt_left"] = mqtt_left;
  root["mqtt_right"] = mqtt_right;
  root["id"] = "encoder";

  String out;
  serializeJson(root, out);
  server.send(200, "text/html", out);
  return true;
}

void EncoderMY::val(JsonDocument &root)
{
  JsonObject data = root.createNestedObject();
  data["href"] = "/#" + url;
  data["title"] = name;
  JsonArray array2 = data.createNestedArray("data");

  {
    JsonObject data = array2.createNestedObject();
    data["code"] = url + ".left";
    data["type"] = "out.flash";
    data["val"] = 0;
    data["mqtt"] = mqtt_left.substring(1);
  }
  {
    JsonObject data = array2.createNestedObject();
    data["code"] = url + ".right";
    data["type"] = "out.flash";
    data["val"] = 0;
    data["mqtt"] = mqtt_right.substring(1);
  }
}

// void EncoderMY::interrupt_counter(){
//   if (digitalRead(EncoderMY_secondPin[i]))
//     counter++;
//   else
//     counter--;
// }

void EncoderMY_Model_init()
{
  //addModel(new EncoderMY());
  EncoderMY_STRUCT conf[] = ENCODER;

  for (int i = 0; i < ENCODER_CNT; i++)
  {
    encoder_models[i] = new EncoderMY(conf[i], i);
    addModel(encoder_models[i]);
  }
}