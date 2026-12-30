
/**
 * motor_step module.  Stepper motor (GyverStepper).
 *
 * @generated-doc — regenerate with `python3 dev_tool/add_module_docs.py`
 */

#include <GyverStepper.h>
#include <float.h>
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
  void dataIn(const String &, const String &);

private:
  boolean configJson();
  boolean load();
  void init();
  void applyMechanicalSettings();
  int applySettings(JsonDocument& root, bool persist, String* out = nullptr);
  bool writeSettings(JsonDocument& root, const SignalAddress* routes, const double* values);
  static bool numberValue(const char* text, size_t length, double& value);
  static bool numberValue(JsonVariantConst field, double& value);
  bool conflictingRoutes(const SignalAddress* routes);
  String directRoute(const String& route);
  void publishLocal(const String& code, const String& value);
  void publishRoute(const SignalAddress& route, const String& value);
  bool positionSteps(double value, int32_t& steps);
  bool validTarget(int32_t steps, bool relative);
  void process_gcode(String val);

  enum RouteIndex { PosRoute, StatusRoute, GcodeRoute, ParamRoute, StopRoute, SetPosRoute, MoveRoute, TargetRoute, BrakeRoute, RouteCount };
  enum ValueIndex { MaxSpeed, Speed, Reverse, Mode, ModeEn, Axel, StepUnit, ValueCount };
  bool recovered = false;
  bool settingsInvalid = false;
  bool routeConflict = false;
  bool settingsPending = false;
  const String* publishingAddress = nullptr;
  static constexpr size_t settingsCapacity = 2048;

  byte index = 0; // индекс мотора
  byte status = 0; // текущий статус устройства крутится или нет

  SignalAddress addr_status;
  SignalAddress addr_pos;
  SignalAddress addr_gcode;
  SignalAddress addr_param;
  SignalAddress addr_stop;
  SignalAddress addr_setpos;
  SignalAddress addr_move;
  SignalAddress addr_move_to;
  SignalAddress addr_brake;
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
  if (!settingsInvalid && !routeConflict) init();
  else settingsPending = true;
}

boolean MotorStep_Model::configJson() {
  DynamicJsonDocument JSON(4096);
  if (!loadJsonFile("/pages_base/motor_step.json", JSON) || !JSON.is<JsonObject>() ||
      !JSON["title"].set(name) || !JSON["url"].set("/" + url)) return false;
  return saveJsonFileAtomic("/pages/" + url + ".json", JSON, StoragePages);
}

static const char* const motorRouteKeys[] = {"addr_pos", "addr_status", "addr_gcode", "addr_param", "addr_stop", "addr_setpos", "addr_move", "addr_move_to", "addr_brake"};
static const char* const motorValueKeys[] = {"max_speed", "speed", "reverse", "mode", "mode_en", "axel", "step_per_unit"};

boolean MotorStep_Model::load() {
  DynamicJsonDocument root(settingsCapacity);
  const String path = "/config/" + url + ".json";
  if (loadJsonFile(path, root, &recovered) && applySettings(root, false) == 200) return true;
  settingsInvalid = FileFS.exists(path) || FileFS.exists(path + ".bak");
  if (settingsInvalid) to_debug(3, "Invalid MotorStep settings");
  return !settingsInvalid;
}

bool MotorStep_Model::numberValue(const char* text, size_t length, double& value) {
  if (!text || !length || strlen(text) != length) return false;
  char* end;
  value = strtod(text, &end);
  if (end == text) return false;
  while (*end && isspace((unsigned char)*end)) end++;
  return !*end && isfinite(value);
}

bool MotorStep_Model::numberValue(JsonVariantConst field, double& value) {
  if (field.is<double>()) {
    value = field.as<double>();
    return isfinite(value);
  }
  JsonString text = field.as<JsonString>();
  return numberValue(text.c_str(), text.size(), value);
}

bool MotorStep_Model::writeSettings(JsonDocument& root, const SignalAddress* routes, const double* values) {
  root.clear();
  for (byte i = 0; i < RouteCount; i++) {
    String text = routes[i].text();
    if (text.length() != routes[i].length() || !root[String(motorRouteKeys[i])].set(text)) return false;
  }
  for (byte i = 0; i < ValueCount; i++) {
    if (i < Axel) {
      if (!root[String(motorValueKeys[i])].set(uint16_t(values[i]))) return false;
    } else if (!root[String(motorValueKeys[i])].set(float(values[i]))) return false;
  }
  return !root.overflowed();
}

// The module dispatcher uses its own local prefix for e[/]module:path targets.
String MotorStep_Model::directRoute(const String& route) {
  String result;
  size_t expected = route.length();
  if (route.length() >= 2 && route[0] == 'e') {
    const char* start = route.c_str() + (route[1] == '/' ? 2 : 1);
    const char* colon = strchr(start, ':');
    if (colon && colon[1] && size_t(colon - start) == url.length() && !memcmp(start, url.c_str(), url.length())) {
      expected = strlen(colon + 1) + 1;
      result = "l" + String(colon + 1);
      if (result.length() != expected) return String();
      return result;
    }
  }
  result = route;
  if (result.length() != expected) return String();
  return result;
}

bool MotorStep_Model::conflictingRoutes(const SignalAddress* routes) {
  const char* const suffixes[] = {".gcode", ".stop", ".setpos", ".move", ".move_to", ".brake", ".speed", ".axel", ".up", ".down"};
  const byte routeIds[] = {GcodeRoute, StopRoute, SetPosRoute, MoveRoute, TargetRoute, BrakeRoute, ParamRoute, ParamRoute, ParamRoute, ParamRoute};
  String commands[COUNT(suffixes)], canonical[COUNT(suffixes)];
  const String local = "l" + url;
  if (local.length() != url.length() + 1) return true;
  for (byte i = 0; i < COUNT(commands); i++) {
    canonical[i] = local + suffixes[i];
    if (canonical[i].length() != local.length() + strlen(suffixes[i])) return true;
    const SignalAddress& route = routes[routeIds[i]];
    if (!route.empty()) {
      String text = route.text();
      if (text.length() != route.length()) return true;
      if (i >= 6) {
        text += suffixes[i];
        if (text.length() != route.length() + strlen(suffixes[i])) return true;
      }
      commands[i] = directRoute(text);
      if (!commands[i].length()) return true;
    }
  }
  for (byte i = 0; i < COUNT(commands); i++) {
    if (!commands[i].length()) continue;
    for (byte j = 0; j < COUNT(commands); j++) {
      if (i != j && (commands[i] == commands[j] || commands[i] == canonical[j])) return true;
    }
  }
  for (byte i = PosRoute; i <= StatusRoute; i++) {
    const String output = directRoute(routes[i].text());
    if (!output.length()) {
      if (!routes[i].empty()) return true;
      continue;
    }
    for (byte j = 0; j < COUNT(commands); j++) {
      if (output == commands[j] || output == canonical[j]) return true;
    }
  }
  return false;
}

int MotorStep_Model::applySettings(JsonDocument& root, bool persist, String* out) {
  if (root.overflowed()) return 500;
  if (!root.is<JsonObject>()) return 400;
  const bool loading = !persist && !out;
  SignalAddress* const routes[] = {&addr_pos, &addr_status, &addr_gcode, &addr_param, &addr_stop, &addr_setpos, &addr_move, &addr_move_to, &addr_brake};
  SignalAddress next[RouteCount];
  static const char *const oldRoutes[] = {
    "m/motorstep/pos", "m/motorstep/status", "m/motorstep/gcode", "m/motorstep/params", "m/motorstep/stop",
    "m/motorstep/setpos", "m/motorstep/move", "m/motorstep/move_to", "m/motorstep/brake"
  };
  bool changed = false, mechanicalChanged = false, routeChanged = false;
  for (byte i = 0; i < RouteCount; i++) {
    if (root.containsKey(motorRouteKeys[i])) {
      JsonString text = root[motorRouteKeys[i]].as<JsonString>();
      if (text.isNull() || text.size() != strlen(text.c_str())) return 400;
      if (!next[i].set(text.c_str())) return 500;
    } else if (!next[i].tryCopy(*routes[i])) return 500;
    if (next[i] == oldRoutes[i]) next[i].clear();
    if (next[i] != *routes[i]) {
      if (persist && (i == PosRoute || i == StatusRoute)) return 400;
      routeChanged = true;
    }
  }
  const double current[] = {double(max_speed), double(speed), double(reverse), double(mode), double(mode_en), axel, step_per_unit};
  double values[ValueCount];
  for (byte i = 0; i < ValueCount; i++) {
    values[i] = current[i];
    const char* key = motorValueKeys[i];
    if (i == ModeEn && root.containsKey("en_mode")) {
      if (root.containsKey(key)) return 400;
      key = "en_mode";
    }
    if (!root.containsKey(key)) continue;
    if (!numberValue(root[key], values[i])) return 400;
    if (i < Axel) {
      const double minimum = i == MaxSpeed ? 10 : (i == Speed ? 1 : 0);
      const double maximum = i < Reverse ? 65535 : 1;
      if (values[i] < minimum || values[i] > maximum || values[i] != floor(values[i])) return 400;
    } else {
      if (values[i] < 0 || values[i] > FLT_MAX) return 400;
      values[i] = float(values[i]);
    }
    mechanicalChanged = mechanicalChanged || values[i] != current[i];
  }
  const float scale = values[StepUnit];
  if (values[Speed] > values[MaxSpeed] || !(scale > 0) || !isfinite(float(INT32_MIN) / scale) ||
      float(values[MaxSpeed]) * scale > 1000000.0f || float(values[Axel]) * scale > 65535.0f) return 400;
  changed = routeChanged || mechanicalChanged;
  const bool conflict = conflictingRoutes(next);
  if (persist && changed && stepper.getState()) return 409;
  if (persist && routeChanged && conflict) return 400;

  if (out) {
    DynamicJsonDocument response(settingsCapacity + 128);
    if (!writeSettings(response, next, values) || (persist && !response["msg"].set("Data updated."))) return 500;
    size_t expected = measureJson(response);
    if (response.overflowed() || serializeJson(response, *out) != expected || out->length() != expected) return 500;
  }
  if (persist && (changed || recovered)) {
    if (!writeSettings(root, next, values) || !saveJsonFileAtomic("/config/" + url + ".json", root, StorageOther, recovered)) return 500;
    recovered = false;
  }
  if (loading || changed) {
    for (byte i = 0; i < RouteCount; i++) if (next[i] != *routes[i]) *routes[i] = std::move(next[i]);
    max_speed = values[MaxSpeed]; speed = values[Speed]; reverse = values[Reverse];
    mode = values[Mode]; mode_en = values[ModeEn]; axel = values[Axel]; step_per_unit = values[StepUnit];
    routeConflict = conflict;
    if (persist && mechanicalChanged) settingsPending = true;
  }
  return 200;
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

void MotorStep_Model::applyMechanicalSettings() {
  if (!settingsPending) return;
  stepper.setRunMode(mode ? KEEP_SPEED : FOLLOW_POS);
  stepper.setMaxSpeed(max_speed * step_per_unit);
  stepper.reverse(reverse);
  stepper.setAcceleration(axel * step_per_unit);
  settingsPending = false;
}

void MotorStep_Model::publishLocal(const String& code, const String& value) {
  const String target = "l" + code;
  if (target.length() != code.length() + 1) return;
  const String* previous = publishingAddress;
  publishingAddress = &target;
  ModelSetLocalStart(code, value);
  publishingAddress = previous;
}

void MotorStep_Model::publishRoute(const SignalAddress& route, const String& value) {
  if (route.empty()) return;
  const String target = directRoute(route.text());
  if (!target.length()) return;
  const String* previous = publishingAddress;
  publishingAddress = &target;
  pub_value(route, value);
  publishingAddress = previous;
}

void MotorStep_Model::loopFast() {
  if (settingsInvalid) return;
  byte t_status = stepper.tick();
  if (t_status!=status){
    status = t_status;
    publishLocal(url + ".status", String(status));
    publishRoute(addr_status, String(status));

    if(not status){
      String position(stepper.getCurrent()/step_per_unit);
      publishLocal(url + ".setpos", position);
      publishRoute(addr_setpos, position);

      String target(stepper.getTarget()/step_per_unit);
      publishLocal(url + ".move_to", target);
      publishRoute(addr_move_to, target);

      publishLocal(url + ".pos", position);
      publishRoute(addr_pos, position);
      
      if (not mode_en){
        stepper.disable();
      }
    }
  }
}

void MotorStep_Model::loopSecond(){
  if(status && !settingsInvalid){
    String position(stepper.getCurrent()/step_per_unit);
    publishLocal(url + ".pos", position);
    publishRoute(addr_pos, position);
  }
}

bool MotorStep_Model::config_http(String url_) {
  if (url_ != "/" + url) return false;
  if (settingsInvalid) {
    server.send(409, "application/json", "{\"err\":\"Invalid stored MotorStep settings\"}");
    return true;
  }
  DynamicJsonDocument root(settingsCapacity);
  root.to<JsonObject>();
  bool update = server.method() == HTTP_POST;
  int status = 200;
  if (update) {
    for (int i = 0; i < server.args(); i++) {
      String key = server.argName(i);
      bool known = key == "en_mode";
      for (byte j = 0; j < RouteCount; j++) known = known || key == motorRouteKeys[j];
      for (byte j = 0; j < ValueCount; j++) known = known || key == motorValueKeys[j];
      if (!known) continue;
      String text = server.arg(i);
      if (root.containsKey(key) || text.length() != strlen(text.c_str())) { status = 400; break; }
      if (!root[key].set(text)) { status = 500; break; }
    }
  }
  String out;
  if (status == 200) status = applySettings(root, update, &out);
  if (status != 200) server.send(status, "application/json", "{\"err\":\"MotorStep request failed\"}");
  else server.send(200, "text/html", out);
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
    data["mqtt"] = (addr_param.empty() ? String() : addr_param+".axel");
  }
  {
    JsonObject data = array2.createNestedObject();
    data["code"] = url + ".speed";
    data["type"] = "out.text";
    data["val"] = speed;  
    data["mqtt"] = (addr_param.empty() ? String() : addr_param+".speed");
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
    data["mqtt"] = (addr_param.empty() ? String() : addr_param+".up");
  }
  {
    JsonObject data = array2.createNestedObject();
    data["code"] = url + ".down";
    data["type"] = "out.didgi";
    data["val"] = 0;  
    data["mqtt"] = (addr_param.empty() ? String() : addr_param+".down");
  }
}

void MotorStep_Model::process_gcode(String val){

}

bool MotorStep_Model::positionSteps(double value, int32_t& steps) {
  if (fabs(value) > FLT_MAX) return false;
  const float scaled = float(value) * step_per_unit;
  if (!isfinite(scaled) || double(scaled) < INT32_MIN || double(scaled) > INT32_MAX) return false;
  steps = int32_t(scaled);
  return true;
}

bool MotorStep_Model::validTarget(int32_t steps, bool relative) {
  const int64_t current = stepper.getCurrent();
  const int64_t target = relative ? current + steps : steps;
  const int64_t distance = target - current;
  // The SDK adds relative positions and computes a signed error internally.
  return target >= INT32_MIN && target <= INT32_MAX && distance >= -INT32_MAX && distance <= INT32_MAX;
}

void MotorStep_Model::dataIn(const String &addr, const String &val) {
  if (!addr.length() || (publishingAddress && addr == *publishingAddress)) return;
  const String local = "l" + url;
  // Не теряем команду остановки при конфликте маршрутов.
  const bool local_stop = addr == local + ".stop";
  if (addr == local + ".brake" || (!local_stop && addr_brake == addr)) {
    stepper.brake();
    return;
  }
  if (local_stop || addr_stop == addr) {
    stepper.stop();
    return;
  }
  if (settingsInvalid || routeConflict) return;
  const String param = addr_param.text();
  const bool gcode_input = addr_gcode == addr || addr == local + ".gcode";
  const bool axel_input = (param.length() && param + ".axel" == addr) || addr == local + ".axel";
  const bool speed_input = (param.length() && param + ".speed" == addr) || addr == local + ".speed";
  const bool setpos_input = addr_setpos == addr || addr == local + ".setpos";
  const bool move_input = addr_move == addr || addr == local + ".move";
  const bool target_input = addr_move_to == addr || addr == local + ".move_to";
  const bool up_input = (param.length() && param + ".up" == addr) || addr == local + ".up";
  const bool down_input = (param.length() && param + ".down" == addr) || addr == local + ".down";
  if (gcode_input + axel_input + speed_input + setpos_input +
      move_input + target_input + up_input + down_input != 1) return;

  if (gcode_input) {
    last_command = val;
    process_gcode(val);
    if (addr_gcode != addr) publishLocal(url + ".gcode", val);
    return;
  }
  double value;
  if (up_input || down_input) value = up_input ? 150 : -150;
  else if (!numberValue(val.c_str(), val.length(), value)) return;
  if (axel_input) {
    if (value < 0 || value > FLT_MAX || float(value) * step_per_unit > 65535.0f) return;
    axel = value;
    if (!settingsPending) stepper.setAcceleration(axel * step_per_unit);
    if (param + ".axel" != addr) publishLocal(url + ".axel", val);
    return;
  }
  if (speed_input) {
    if (value < 1 || value > max_speed || value != floor(value) ||
        (value == speed && stepper.getState() && !settingsPending)) return;
    applyMechanicalSettings();
    speed = value;
    stepper.setSpeed(speed * step_per_unit);
    publishLocal(url + ".speed", String(uint32_t(speed)));
    return;
  }
  int32_t steps;
  if (!positionSteps(value, steps)) return;
  if (setpos_input) {
    const int64_t distance = int64_t(stepper.getTarget()) - steps;
    if (stepper.getState() && (distance < -INT32_MAX || distance > INT32_MAX)) return;
    stepper.setCurrent(steps);
    if (addr_setpos != addr) publishLocal(url + ".setpos", val);
    return;
  }
  const bool relative = move_input || up_input || down_input;
  if (!validTarget(steps, relative)) return;
  applyMechanicalSettings();
  stepper.setTarget(steps, relative ? RELATIVE : ABSOLUTE);
}

void MotorStep_Model_init() {
  int cnt = COUNT(step_motors);
  for (int i = 0; i < cnt; i++) {
    addModel(new MotorStep_Model(i));
  }
}
