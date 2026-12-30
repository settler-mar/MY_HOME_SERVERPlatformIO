
/**
 * encoderMy module.  Rotary encoder input.
 *
 * Dependencies: ENCODER_TYPE2
 *
 * @generated-doc — regenerate with `python3 dev_tool/add_module_docs.py`
 */


#include "sensor_publication_settings.h"

struct EncoderMY_STRUCT {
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
  static void ISR_PREFIX EncoderMY_interrupt_counter##i()                         {\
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
  static void ISR_PREFIX EncoderMY_interrupt_counter##i(){\
    if (digitalRead(EncoderMY_secondPin[i]))              \
      EncoderMY_counter[i]++;                             \
    else                                                  \
      EncoderMY_counter[i]--;                             \
  };
#endif

class EncoderMY : public BaseModule {
public:
  EncoderMY(EncoderMY_STRUCT, byte num);
  void loopFast();
  bool config_http(String url);
  void val(JsonDocument& root);

private:
  bool recovered = false;
  bool settingsInvalid = false;
  void configJson();
  void loadData();


  String baseJson = "/pages_base/encoder.json";

  SignalAddress mqtt_left;
  SignalAddress mqtt_right;

  byte prewVal = 255;
  byte index = 0;
};

EncoderMY* encoder_models[ENCODER_CNT];

EncoderMY_INTERRUPT_CB(0)
#if ENCODER_CNT > 1
EncoderMY_INTERRUPT_CB(1)
#endif
#if ENCODER_CNT > 2
EncoderMY_INTERRUPT_CB(2)
#endif

void EncoderMY::configJson() {
  if (!SensorPublicationSettings::generatePage(baseJson, url, name))
    to_debug(3, "Failed to generate JSON page");
}

void EncoderMY::loadData() {
  const SensorPublicationSettings::Route routes[] = {{"mqtt_right", mqtt_right}, {"mqtt_left", mqtt_left}};
  if (!SensorPublicationSettings::load("/config/" + url + ".json", routes, recovered, settingsInvalid))
    to_debug(3, "Encoder read config", "Missing or invalid settings");
  if (mqtt_left.matches("m/encoder/left")) mqtt_left.clear();
  if (mqtt_right.matches("m/encoder/right")) mqtt_right.clear();
}

EncoderMY::EncoderMY(EncoderMY_STRUCT conf, byte num) {
  url = "encoder-" + String(conf.pinA);
  name = conf.name.length() > 3 ? conf.name : "Encoder";

  //enc = Encoder(conf.pinA,conf.pinB);
  pinMode(conf.pinA, INPUT);
  pinMode(conf.pinB, INPUT);
  index = num;
  EncoderMY_firstPin[index] = conf.pinA;
  EncoderMY_secondPin[index] = conf.pinB;
  EncoderMY_counter[index] = 0;
  switch (num) {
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

void EncoderMY::loopFast() {
  // Serial.print(digitalRead(13)?"0":"1");
  // Serial.print(" ");
  // Serial.println(digitalRead(10)?"0":"1");
  // int32_t result = enc.readAndReset();
  if (EncoderMY_counter[index]) {
    // Serial.println(EncoderMY_counter[index]);
    boolean dir = EncoderMY_counter[index] < 0;
    byte cnt = dir ? -EncoderMY_counter[index] : EncoderMY_counter[index];
    EncoderMY_counter[index] = 0;
    // Serial.print(dir);
    // Serial.print(" ");
    // Serial.println(cnt);

    for (byte i = 0; i < cnt; i++) {
      if (!settingsInvalid) pub_value(dir ? mqtt_right : mqtt_left, String(prewVal));
      //to_debug(2,url,result == DIR_CW ? "Right" : "Left");
      ModelSetLocalStart(url + (dir ? ".right" : ".left"), String(prewVal));
      prewVal--;
      if (prewVal < 200)
        prewVal = 255;
    }
  }
}

bool EncoderMY::config_http(String url_) {
  if (url_ != "/" + url)
    return false;
  if (!SensorPublicationSettings::ready(settingsInvalid))
    return true;

  DynamicJsonDocument root(1536);
  const SensorPublicationSettings::Route routes[] = {{"mqtt_left", mqtt_left}, {"mqtt_right", mqtt_right}};
  if (!SensorPublicationSettings::writeRoutes(root, routes))
    return true;
  root["id"] = "encoder";
  root["left"] = url + ".left";
  root["right"] = url + ".right";

  SensorPublicationSettings::sendResponse(root);
  return true;
}

void EncoderMY::val(JsonDocument& root) {
  JsonObject data = root.createNestedObject();
  data["href"] = "/#" + url;
  data["title"] = name;
  JsonArray array2 = data.createNestedArray("data");
  {
    JsonObject data = array2.createNestedObject();
    data["code"] = url + ".left";
    data["type"] = "in.didgi";
    data["val"] = 0;
    if (!settingsInvalid && mqtt_left.route() != SignalAddress::Route::Unknown) data["mqtt"] = mqtt_left.text();
  } {
    JsonObject data = array2.createNestedObject();
    data["code"] = url + ".right";
    data["type"] = "in.didgi";
    data["val"] = 0;
    if (!settingsInvalid && mqtt_right.route() != SignalAddress::Route::Unknown) data["mqtt"] = mqtt_right.text();
  }
}

// void EncoderMY::interrupt_counter(){
//   if (digitalRead(EncoderMY_secondPin[i]))
//     counter++;
//   else
//     counter--;
// }

void EncoderMY_Model_init() {
  //addModel(new EncoderMY());
  EncoderMY_STRUCT conf[] = ENCODER;

  for (int i = 0; i < ENCODER_CNT; i++) {
    encoder_models[i] = new EncoderMY(conf[i], i);
    addModel(encoder_models[i]);
  }
}