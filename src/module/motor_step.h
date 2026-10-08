
/**
 * motor_step module.  Stepper motor (GyverStepper).
 *
 * @generated-doc — regenerate with `python3 dev_tool/add_module_docs.py`
 */

#include <GyverStepper.h>
struct MotorStepStruct {
  GStepper<MOTOR_STEP_TYPE> motor;
  String name = "motor";
};

#define stepper step_motors[index].motor

MotorStepStruct step_motors[] = MOTOR_STEP;

class MotorStep_Model : public BaseModule {
public:
  MotorStep_Model(byte);
  void loopFast();
  void loopSecond();

  bool config_http(String url);
  void val(JsonDocument& root);
  void dataIn(String, String);

private:
  boolean configJson();
  boolean load();
  void init();
  boolean save();
  void process_gcode(String val);

  byte index = 0; // индекс мотора
  byte status = 0; // текущий статус устройства крутится или нет

  String addr_status = "m/motorstep/status";
  String addr_pos =  "m/motorstep/pos";
  String addr_gcode = "m/motorstep/gcode";
  String addr_param = "m/motorstep/params";
  String addr_stop = "m/motorstep/stop";
  String addr_setpos = "m/motorstep/setpos";
  String addr_move = "m/motorstep/move";
  String addr_move_to = "m/motorstep/move_to";
  String addr_brake = "m/motorstep/brake";
  String last_command = "";

  float step_per_unit = 450;
  float axel = 100;
  byte reverse = 0;
  byte mode = 0;
  byte mode_en = 0;
  word max_speed = 1000;
  word speed = 300;
};

MotorStep_Model::MotorStep_Model(byte _index) {
  index = _index;
  url = "motorstep" + PrintBytes(index);
  name = step_motors[index].name;

  configJson();
  load();
  init();
}

boolean MotorStep_Model::configJson() {
  tryLoad("MotorStep page", "/pages_base/motor_step.json", JSON, 2024);

  JSON["title"] = name;
  JSON["url"] = "/" + url;

  configFile = FileFS.open("/pages/" + url + ".json", "w");
  if (!configFile) {
    to_debug(3, "Failed to open JSON file for writing");
    return false;
  }serializeJson(JSON, configFile);
  return true;
}

boolean MotorStep_Model::load() {
  tryLoad("MotorStep load config", "/config/" + url + ".json", root, 1024);

  loadStr(addr_pos, "addr_pos", root);
  loadStr(addr_status, "addr_status", root);
  loadStr(addr_gcode, "addr_gcode", root);
  loadStr(addr_param, "addr_param", root);
  loadInt(max_speed, "max_speed", root);
  loadStr(addr_stop, "addr_stop", root);
  loadStr(addr_setpos, "addr_setpos", root);
  loadStr(addr_move, "addr_move", root);
  loadStr(addr_move_to, "addr_move_to", root);
  loadStr(addr_brake, "addr_brake", root);
  loadInt(speed, "speed", root);
  loadInt(reverse, "reverse", root);
  loadInt(mode, "mode", root);
  loadInt(mode_en, "mode_en", root);
  loadFloat(axel, "axel", root);
  loadFloat(step_per_unit, "step_per_unit", root);
  return true;
}

bool MotorStep_Model::save() {
  DynamicJsonDocument root(1024);

  varToDict(addr_pos, "addr_pos", root);
  varToDict(addr_status, "addr_status", root);
  varToDict(addr_gcode, "addr_gcode", root);
  varToDict(addr_param, "addr_param", root);
  varToDict(addr_stop, "addr_stop", root);
  varToDict(addr_setpos, "addr_setpos", root);
  varToDict(addr_move, "addr_move", root);
  varToDict(addr_move_to, "addr_move_to", root);
  varToDict(addr_brake, "addr_brake", root);
  varToDict(max_speed, "max_speed", root);
  varToDict(speed, "speed", root);
  varToDict(reverse, "reverse", root);
  varToDict(mode, "mode", root);
  varToDict(mode_en, "mode_en", root);
  varToDict(axel, "axel", root);
  varToDict(step_per_unit, "step_per_unit", root);

  trySave("MotorStep save config", "/config/" + url + ".json", root);
  return true;
}

void MotorStep_Model::init() {
  stepper.setSpeed(speed * step_per_unit);
  stepper.setRunMode(mode? KEEP_SPEED: FOLLOW_POS); 
  stepper.setMaxSpeed(max_speed * step_per_unit);
  stepper.reverse(reverse);
  stepper.setAcceleration(axel * step_per_unit);
  if (not mode_en and not status){
    stepper.disable();
  }else{
    stepper.enable();
  }
}

void MotorStep_Model::loopFast() {
  byte t_status = stepper.tick();
  if (t_status!=status){
    status = t_status;
    ModelSetLocalStart(url + ".status", status);
    pub_value(addr_status, String(status));

    if(not status){
      ModelSetLocalStart(url + ".setpos", stepper.getCurrent()/step_per_unit);
      pub_value(addr_setpos, String(stepper.getCurrent()/step_per_unit));

      ModelSetLocalStart(url + ".move_to", stepper.getTarget()/step_per_unit);
      pub_value(addr_move_to, String(stepper.getTarget()/step_per_unit));  

      ModelSetLocalStart(url + ".pos", stepper.getCurrent()/step_per_unit);
      pub_value(addr_pos, String(stepper.getCurrent()/step_per_unit));  
      
      if (not mode_en){
        stepper.disable();
      }
    }
  } 
}

void MotorStep_Model::loopSecond(){
  if(status){
    ModelSetLocalStart(url + ".pos", stepper.getCurrent()/step_per_unit);
    pub_value(addr_pos, String(stepper.getCurrent()/step_per_unit));  
  }
}

bool MotorStep_Model::config_http(String url_) {
  if (url_ != "/" + url)
    return false;

  DynamicJsonDocument root(1024);

  if (server.hasArg("addr_status")) {
    serverGetStr(addr_pos, "addr_pos");
    serverGetStr(addr_status, "addr_status");
    serverGetStr(addr_gcode, "addr_gcode");
    serverGetStr(addr_param, "addr_param");
    serverGetIntMin(max_speed, "max_speed",10);
    serverGetStr(addr_stop, "addr_stop");
    serverGetStr(addr_setpos, "addr_setpos");
    serverGetStr(addr_move, "addr_move");
    serverGetStr(addr_move_to, "addr_move_to");
    serverGetStr(addr_brake, "addr_brake");
    serverGetIntMin(speed, "speed", 1);
    serverGetInt(reverse, "reverse");
    serverGetInt(mode, "mode");
    serverGetInt(mode_en, "mode_en");
    serverGetFloat(axel, "axel");
    serverGetFloat(step_per_unit, "step_per_unit");

    if (!save()) {
      to_debug(3, "Failed to open config file for writing");
      root["err"] = "Data updated error.";
    }
    else {
      init();
      root["msg"] = "Data updated.";
    }
  }

  varToDict(addr_pos, "addr_pos", root);
  varToDict(addr_status, "addr_status", root);
  varToDict(addr_gcode, "addr_gcode", root);
  varToDict(addr_param, "addr_param", root);
  varToDict(addr_stop, "addr_stop", root);
  varToDict(addr_setpos, "addr_setpos", root);
  varToDict(addr_move, "addr_move", root);
  varToDict(addr_move_to, "addr_move_to", root);
  varToDict(addr_brake, "addr_brake", root);
  varToDict(max_speed, "max_speed", root);
  varToDict(speed, "speed", root);
  varToDict(reverse, "reverse", root);
  varToDict(mode, "mode", root);
  varToDict(mode_en, "mode_en", root);
  varToDict(axel, "axel", root);
  varToDict(step_per_unit, "step_per_unit", root);

  String out;
  serializeJson(root, out);
  server.send(200, "text/html", out);
  return true;
}

void MotorStep_Model::val(JsonDocument& root) {
  JsonObject data = root.createNestedObject();
  data["href"] = "/#" + url;
  data["title"] =  name;
  JsonArray array2 = data.createNestedArray("data");

  {
    JsonObject data = array2.createNestedObject();
    data["code"] = url + ".status";
    data["type"] = "in.didgi";
    data["val"] = status;  
    data["mqtt"] = addr_status;
  }
  {
    JsonObject data = array2.createNestedObject();
    data["code"] = url + ".gcode";
    data["type"] = "out.text";
    data["val"] = last_command;  
    data["mqtt"] = addr_gcode;
  }
  {
    JsonObject data = array2.createNestedObject();
    data["code"] = url + ".axel";
    data["type"] = "out.text";
    data["val"] = axel;  
    data["mqtt"] = addr_param+".axel";
  }
  {
    JsonObject data = array2.createNestedObject();
    data["code"] = url + ".speed";
    data["type"] = "out.text";
    data["val"] = speed;  
    data["mqtt"] = addr_param+".speed";
  }
  {
    JsonObject data = array2.createNestedObject();
    data["code"] = url + ".stop";
    data["type"] = "out.didgi";
    data["val"] = 0;  
    data["mqtt"] = addr_stop;
  }
  {
    JsonObject data = array2.createNestedObject();
    data["code"] = url + ".brake";
    data["type"] = "out.didgi";
    data["val"] = 0;  
    data["mqtt"] = addr_brake;
  }
  {
    JsonObject data = array2.createNestedObject();
    data["code"] = url + ".setpos";
    data["type"] = "out.analog";
    data["val"] = stepper.getCurrent()/step_per_unit;  
    data["mqtt"] = addr_setpos;
  }
  {
    JsonObject data = array2.createNestedObject();
    data["code"] = url + ".pos";
    data["type"] = "in.analog";
    data["val"] = stepper.getCurrent()/step_per_unit;  
    data["mqtt"] = addr_pos;
  }
  {
    JsonObject data = array2.createNestedObject();
    data["code"] = url + ".move_to";
    data["type"] = "out.analog";
    data["val"] = stepper.getTarget()/step_per_unit;  
    data["mqtt"] = addr_move_to;
  }
  {
    JsonObject data = array2.createNestedObject();
    data["code"] = url + ".move";
    data["type"] = "out.analog";
    data["min"] = -300;
    data["max"] = 300;
    data["val"] = 0;
    data["mqtt"] = addr_move;
  }
  {
    JsonObject data = array2.createNestedObject();
    data["code"] = url + ".up";
    data["type"] = "out.didgi";
    data["val"] = 0;  
    data["mqtt"] = addr_param+".up";
  }
  {
    JsonObject data = array2.createNestedObject();
    data["code"] = url + ".down";
    data["type"] = "out.didgi";
    data["val"] = 0;  
    data["mqtt"] = addr_param+".down";
  }
}

void MotorStep_Model::process_gcode(String val){

}

void MotorStep_Model::dataIn(String addr, String val) {
  if ((addr_gcode == addr) || (addr == "l" + url + ".gcode")) {
    last_command = val;
    process_gcode(val);
    if (addr_gcode != addr) ModelSetLocalStart(url + ".gcode", val);
  }
  if ((addr_param + ".axel" == addr) || (addr == "l" + url + ".axel")) {
    axel = StringToFloat(val);
    stepper.setAcceleration(axel * step_per_unit);
    if (addr_param + ".axel" != addr) ModelSetLocalStart(url + ".axel", val);
  }
  if ((addr_param + ".speed" == addr) || (addr == "l" + url + ".speed")) {
    axel = StringToFloat(val);
    stepper.setSpeed(speed * step_per_unit);
    if (addr_param + ".speed" != addr) ModelSetLocalStart(url + ".axel", val);
  }
  if ((addr_stop == addr) || (addr == "l" + url + ".stop")) {
    stepper.stop();
  }
  if ((addr_brake == addr) || (addr == "l" + url + ".brake")) {
    stepper.brake();
  }
  if ((addr_setpos == addr) || (addr == "l" + url + ".setpos")) {
    stepper.setCurrent(StringToFloat(val) * step_per_unit);
    if (addr_setpos != addr) ModelSetLocalStart(url + ".setpos", val);
  }
  if ((addr_move == addr) || (addr == "l" + url + ".move")) {
    stepper.setTarget(StringToFloat(val) * step_per_unit, RELATIVE);
  }
  if ((addr_move_to == addr) || (addr == "l" + url + ".move_to")) {
    stepper.setTarget(StringToFloat(val) * step_per_unit, ABSOLUTE);
  }

 
  if ((addr_param + ".up" == addr) || (addr == "l" + url + ".up")) {
    Serial.println("up");
    stepper.setTarget(150*step_per_unit, RELATIVE);
  }
  if ((addr_param + ".down" == addr) || (addr == "l" + url + ".down")) {
    Serial.println("down");
    stepper.setTarget(-150*step_per_unit, RELATIVE);
  }
}


void MotorStep_Model_init() {
  int cnt = COUNT(step_motors);
  for (int i = 0; i < cnt; i++) {
    addModel(new MotorStep_Model(i));
  }
}