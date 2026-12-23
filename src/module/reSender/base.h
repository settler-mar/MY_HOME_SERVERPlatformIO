#include "control.h"

class ReSenderMod
{
public:
  ReSenderMod(String _addr, byte i, byte _mode);
  virtual ~ReSenderMod()
  {
    if (active) delaySendCancel(this);
    if (_next)
    {
      delete _next;
    }
  };
  virtual void loop(){};

  ReSenderMod *next() { return _next; }
  void next(ReSenderMod *r) { _next = r; }

  String getAddr() { return addr; }
  byte getType() { return mode; }
  String getParams();
  virtual String _getParams() { return "{}"; };
  static bool parseParams(const String &params, JsonDocument &r, byte type);
  bool setParams(const String &param);
  void activate();
  bool ready(const String &source, const String &link) const {
    return enabled() && addr == source && link.length() && url == link;
  }
  void applyParams(const String &params, JsonDocument &r, std::unique_ptr<RSControl> prepared);
  virtual void resetPending() {}
  bool busy() const { return control && control->on; }
  bool locked() const {
    return control && (control->on || control->count || control->tripped ||
                       millis() - control->changed < control->minOff);
  }
  void updateControl(uint32_t now) {
    if (control->tick(now)) send(addr_out, "0");
  }
  bool paused() const { return pauseMs != 0; }
  bool disabled() const { return inactive; }
  uint32_t remaining() const {
    if (pauseMs == UINT32_MAX) return UINT32_MAX;
    uint32_t elapsed = millis() - pauseStart;
    return elapsed >= pauseMs ? 0 : (pauseMs - elapsed + 999) / 1000;
  }
  void pause(uint32_t seconds) {
    pauseStart = millis();
    pauseMs = seconds == UINT32_MAX ? UINT32_MAX : seconds * 1000UL;
    delaySendCancel(this);
    resetPending();
    if (control) control->waiting = control->stop = false;
  }
  void run() {
    if (!enabled() || inactive) return;
    if (pauseMs) {
      if (remaining()) return;
      pauseMs = 0;
    }
    if (control) updateControl(millis());
    loop();
  }
  void loadParams(String params);
  bool enabled() const { return !invalidParams; }
  virtual void _loadParams(const String &, JsonDocument &) {}
  byte getIndex() { return index; }
  String getName() { return name; }
  void setUrl(String _url);

  void dataIn(const String &addr, const String &val_s);

  virtual void _dataIn(String val_s)
  {
    send(addr_out, val_s);
  };

  virtual void _dataInAll(String addr, String val_s){};
  virtual bool _acceptInput(const String &source, const String &value)
  {
    _dataInAll(source, value);
    return addr == source;
  }
  virtual void _applyInput(const String &, const String &value) { _dataIn(value); }

  virtual bool _isArrParam(String name) { return false; };
  virtual bool _isIntParam(String name) { return false; };
  virtual bool _isFloatParam(String name) { return false; };

  bool isArrParam(String name);
  bool isIntParam(String name);
  bool isFloatParam(String name);
  void appendVal(JsonDocument &root);

  void send(String addr, String value);
  virtual void getVal(JsonDocument &root){};

private:
  ReSenderMod *_next = nullptr;
  byte mode = 0;
  String check_input_value = "";

  std::unique_ptr<String> invalidParams;
  byte if_cnt = 0;
  bool active = false;
  bool inactive = false;
  uint32_t pauseStart = 0, pauseMs = 0;
  std::unique_ptr<RSControl> control;
  uint32_t archiveInputs = 0;
  byte is_or = 0;
  String if_v1[10];
  String if_v2[10];
  String if_mode[10];

protected:
  virtual bool portsReady(JsonVariantConst) const { return true; }
  static bool copied(JsonVariantConst source, const String &value) {
    JsonString text = source.as<JsonString>();
    return !text.c_str() || (text.size() == value.length() && value == text.c_str());
  }
  virtual void subscribeSecond() {}
  void subscribe_value(const String &source) {
    if (active)
      ::subscribe_value(source);
  }
  byte index = 0;
  String addr = "";
  String addr_out = "";
  String url = "";
  int delay = 0;
  String val = "";
  String name = "";
  byte publish_value = 0;
  String publish_unit = "";
  String published_value = "";
};

#include "invert.h"
#include "min_max.h"
#include "triger.h"
#include "fade.h"
#include "formula.h"
#include "case.h"
#include "morze.h"
#include "interrupts.h"
#include "diferent.h"
#include "ntc.h"
#include "tds.h"
#include "average.h"
#include "trim_mean.h"
#include "event.h"
#include "logic.h"

#define ReSenderModName \
  {                     \
    "transit",          \
        "invert",       \
        "min_max",      \
        "triger",       \
        "fade",         \
        "formula",      \
        "case",         \
        "morze",        \
        "interrupts",   \
        "diferent",     \
        "ntc",          \
        "tds",          \
        "average",      \
        "trim_mean",    \
        "event",        \
        "logic",        \
  }

#define ReSenderModConfig \
  {                       \
    "empty",              \
        "empty",          \
        "min_max",        \
        "empty",          \
        "fade",           \
        "formula",        \
        "case",           \
        "morze",          \
        "interrupts",     \
        "diferent",       \
        "ntc",            \
        "tds",            \
        "average",        \
        "trim_mean",      \
        "event",          \
        "logic"           \
  }

#define CaseReSenderModule                                                       \
  if (param["type"] == 1)                                                        \
    res = new (std::nothrow) ReSenderMod(addr, i, param["type"]);                               \
  elif (param["type"] == 2) res = new (std::nothrow) RSInvertModel(addr, i, param["type"]);     \
  elif (param["type"] == 3) res = new (std::nothrow) RSMinMaxModel(addr, i, param["type"]);     \
  elif (param["type"] == 4) res = new (std::nothrow) RSTrigerModel(addr, i, param["type"]);     \
  elif (param["type"] == 5) res = new (std::nothrow) RSFadeModel(addr, i, param["type"]);       \
  elif (param["type"] == 6) res = new (std::nothrow) RSFormulaModel(addr, i, param["type"]);    \
  elif (param["type"] == 7) res = new (std::nothrow) RSCaseModel(addr, i, param["type"]);       \
  elif (param["type"] == 8) res = new (std::nothrow) RSMorzeModel(addr, i, param["type"]);      \
  elif (param["type"] == 9) res = new (std::nothrow) RSInterruptsModel(addr, i, param["type"]); \
  elif (param["type"] == 10) res = new (std::nothrow) RSDiferent(addr, i, param["type"]);       \
  elif (param["type"] == 11) res = new (std::nothrow) RSNTCModel(addr, i, param["type"]);       \
  elif (param["type"] == 12) res = new (std::nothrow) RSTDSModel(addr, i, param["type"]);       \
  elif (param["type"] == 13) res = new (std::nothrow) RSAverageModel(addr, i, param["type"]);   \
  elif (param["type"] == 14) res = new (std::nothrow) RSTrimMeanModel(addr, i, param["type"]);  \
  elif (param["type"] == 15) res = new (std::nothrow) RSEventModel(addr, i, param["type"]);     \
  elif (param["type"] == 16) res = new (std::nothrow) RSLogicModel(addr, i, param["type"]);     \
  else continue;

ReSenderMod::ReSenderMod(String _addr, byte i, byte _mode)
{
  addr = _addr;
  index = i;
  mode = _mode;
};

void ReSenderMod::activate()
{
  active = true;
  subscribe_value(addr);
  subscribeSecond();
  if (control && control->feedback.length()) subscribe_value(control->feedback);
  for (byte i = 0; i < if_cnt; ++i)
  {
    if (archiveInputs & (1UL << (2 * i)))
      addAddrArhive(if_v1[i]);
    if (archiveInputs & (2UL << (2 * i)))
      addAddrArhive(if_v2[i]);
  }
}

void ReSenderMod::setUrl(String _url)
{
  if (_url != "")
    url = _url;
}

void ReSenderMod::loadParams(String params)
{
  // Keep the rule position and the original parameters for repair.
  if (!setParams(params))
    invalidParams.reset(new String(std::move(params)));
}

bool ReSenderMod::parseParams(const String &params, JsonDocument &r, byte type)
{
  if (params != "" && deserializeJson(r, params))
    return false;
  if (!RSControl::valid(r, type)) return false;
  if (type == 15 || type == 16)
  {
    if (params != "" && !r.is<JsonObject>())
      return false;
    if (r.containsKey("operation") && (!r["operation"].is<byte>() || r["operation"].as<byte>() > (type == 15 ? 8 : 7)))
      return false;
  }
  if (type == 16 && r.containsKey("input2"))
  {
    JsonString input2 = r["input2"].as<JsonString>();
    const char *address = input2.c_str();
    if (!address || (input2.size() && (input2.size() < 2 || (address[0] != 'l' && address[0] != 'm'))))
      return false;
    for (size_t i = 1; i < input2.size(); i++)
      if ((unsigned char)address[i] <= ' ')
        return false;
  }
  if (type == 15)
  {
    if (r.containsKey("interval_ms") && (!r["interval_ms"].is<int>() || r["interval_ms"].as<int>() < 0))
      return false;
    if ((r.containsKey("low") && !r["low"].is<float>()) || (r.containsKey("high") && !r["high"].is<float>()))
      return false;
    float low = r["low"] | 0.0f;
    float high = r["high"] | 1.0f;
    if (!std::isfinite(low) || !std::isfinite(high) || low >= high)
      return false;
  }
  const size_t limit = sizeof(if_v1) / sizeof(if_v1[0]);
  if (r["if_v1"].size() > limit && r["if_v2"].size() > limit && r["if_mode"].size() > limit)
    return false;
  if (type == 7 && r["case"].size() > 20 && r["case_out"].size() > 20)
    return false;
  if (type == 8 && (r["codes"].size() > 10 || r["codes_in"].size() > 10 ||
                    r["codes_count"].size() > 10 || r["codes_pause"].size() > 10))
    return false;
  if (type == 9 && r["values"].size() > maxLineCount && r["values_out"].size() > maxLineCount)
  {
    size_t count = min(r["values"].size(), r["values_out"].size());
    size_t active = 0;
    for (size_t i = 0; i < count; i++)
      if (r["values_out"][i].as<String>() != "" && ++active > maxLineCount)
        return false;
  }
  return true;
}

bool ReSenderMod::setParams(const String &params)
{
  DynamicJsonDocument r(5060);
  if (!r.capacity() || !parseParams(params, r, mode))
    return false;
  std::unique_ptr<RSControl> prepared;
  if (!RSControl::prepare(r, prepared) || (prepared && prepared->timeout && prepared->feedback == addr))
    return false;
  applyParams(params, r, std::move(prepared));
  for (byte i = 0; i < if_cnt; i++)
    if (!copied(r["if_v1"][i], if_v1[i]) || !copied(r["if_v2"][i], if_v2[i]) ||
        !copied(r["if_mode"][i], if_mode[i]))
      return false;
  return copied(r["addr_out"], addr_out) && copied(r["val"], val) &&
         copied(r["check"], check_input_value) && copied(r["unit"], publish_unit) &&
         portsReady(r.as<JsonVariantConst>());
}

void ReSenderMod::applyParams(const String &params, JsonDocument &r, std::unique_ptr<RSControl> prepared)
{
  if (active) {
    delaySendCancel(this);
    resetPending();
  }
  control = std::move(prepared);
  if (control && control->feedback.length()) subscribe_value(control->feedback);
  inactive = r["disabled"] | 0;
  invalidParams.reset();

  loadStr(check_input_value, "check", r);
  loadStr(addr_out, "addr_out", r);
  loadInt(delay, "delay", r);
  loadStr(val, "val", r);
  loadInt(is_or, "is_or", r);
  loadInt(publish_value, "publish_value", r);
  loadStr(publish_unit, "unit", r);

  archiveInputs = 0;
  if_cnt = 0;
  if (r.containsKey("if_v1") && r.containsKey("if_v2") && r.containsKey("if_mode"))
  {
    if_cnt = min(r["if_v1"].size(), min(r["if_v2"].size(), r["if_mode"].size()));
    for (byte i = 0; i < if_cnt; i++)
    {
      if_v1[i] = r["if_v1"][i].as<String>();
      if_v2[i] = r["if_v2"][i].as<String>();
      if (active)
      {
        ArrAddAddrArhiveIfStr(r["if_v1"][i]);
        ArrAddAddrArhiveIfStr(r["if_v2"][i]);
      }
      else
      {
        if (r["if_v1"][i].is<const char*>())
          archiveInputs |= 1UL << (2 * i);
        if (r["if_v2"][i].is<const char*>())
          archiveInputs |= 2UL << (2 * i);
      }
      if_mode[i] = r["if_mode"][i].as<String>();
    }
  }
  _loadParams(params, r);
}

String ReSenderMod::getParams()
{
  if (invalidParams)
    return *invalidParams;
  DynamicJsonDocument params(4060);

  deserializeJson(params, _getParams());
  if (inactive) params["disabled"] = 1;
  if (control) control->save(params);
  if (check_input_value != "")
    varToDict(check_input_value, "check", params);
  varToDict(addr_out, "addr_out", params);
  if (delay > 0)
    varToDict(delay, "delay", params);
  if (val != "")
    varToDict(val, "val", params);
  if (publish_value)
    varToDict(publish_value, "publish_value", params);
  if (publish_unit != "")
    varToDict(publish_unit, "unit", params);

  if (if_cnt > 0)
  {
    varToDict(is_or, "is_or", params);
    params.createNestedArray("if_v1");
    params.createNestedArray("if_v2");
    params.createNestedArray("if_mode");
    for (byte i = 0; i < if_cnt; i++)
    {
      params["if_v1"].add(if_v1[i]);
      params["if_v2"].add(if_v2[i]);
      params["if_mode"].add(if_mode[i]);
    }
  };
  if (params.overflowed())
    return "";
  String out;
  serializeJson(params, out);
  return out;
}

bool ReSenderMod::isArrParam(String name)
{
  if (name == "if_v1")
    return true;
  if (name == "if_v2")
    return true;
  if (name == "if_mode")
    return true;
  return _isArrParam(name);
};
bool ReSenderMod::isIntParam(String name)
{
  if (name == "delay")
    return true;
  if (name == "publish_value")
    return true;
  return _isIntParam(name);
};
bool ReSenderMod::isFloatParam(String name) { return _isFloatParam(name); };

void ReSenderMod::appendVal(JsonDocument &root)
{
  if (!publish_value)
  {
    getVal(root);
    return;
  }

  JsonObject data = root.createNestedObject();
  data["title"] = name + " " + String(index);
  data["href"] = "/#" + url;
  data["type"] = "in.analog";
  data["val"] = published_value;
  data["code"] = url;
  data["mqtt"] = addr_out;
  if (publish_unit != "")
    data["unit"] = publish_unit;
}

void ReSenderMod::dataIn(const String &_addr, const String &val_s)
{
  if (!enabled() || inactive || pauseMs)
    return;
  // A falling request aborts a running step before substitutions and filters.
  if (control && control->next.length() && _addr == addr && val_s == "0") {
    control->waiting = false;
    return;
  }
  if (control && control->waiting && !control->confirmed && _addr == control->feedback) {
    uint32_t now = millis();
    updateControl(now);
    if (control->waiting && val_s == control->expected) {
      control->confirmed = true;
      control->changed = now;
    }
    return;
  }
  if (!_acceptInput(_addr, val_s))
    return;

#ifdef RESENDER_TRACE
  const uint32_t token = ruleTrace.begin(url, val_s);
#endif
  if (check_input_value != "" && check_input_value != val_s)
  {
#ifdef RESENDER_TRACE
    if (token) ruleTrace.finish(token, "input", &check_input_value);
#endif
    return;
  }

  if (if_cnt > 0)
  {
    bool result = true;
    for (byte i = 0; i < if_cnt; i++)
    {
#ifdef RESENDER_TRACE
      // Preserve the single archive read and the original numeric conversion.
      bool leftKnown = true, rightKnown = true;
      auto operand = [token](const String &key, bool &known) -> float {
        if (isFloat(key)) {
          if (token) {
            known = false;
            for (size_t j = 0; j < key.length(); j++)
              if (isDigit(key.charAt(j))) {
                known = true;
                break;
              }
          }
          return StringToWord(key);
        }
        if (!token) return getAddrArhiveF(key);
        String raw = getAddrArhive(key);
        char *end;
        strtof(raw.c_str(), &end);
        known = end != raw.c_str() && !*end;
        return StringToFloat(raw);
      };
      float v1 = operand(if_v1[i], leftKnown);
      float v2 = operand(if_v2[i], rightKnown);
#else
      float v1 = isFloat(if_v1[i]) ? StringToWord(if_v1[i]) : getAddrArhiveF(if_v1[i]);
      float v2 = isFloat(if_v2[i]) ? StringToWord(if_v2[i]) : getAddrArhiveF(if_v2[i]);
#endif
      bool matched = comparison(v1, if_mode[i], v2);
#ifdef RESENDER_TRACE
      if (token) ruleTrace.check(token, leftKnown ? v1 : NAN, if_mode[i], rightKnown ? v2 : NAN, matched);
#endif
      if (matched)
      {
        if (is_or)
        {
          result = false;
          break;
        }
      }
      else
      {
        if (!is_or)
        {
          result = false;
          break;
        }
      }
    }
    if (!result)
    {
#ifdef RESENDER_TRACE
      if (token) ruleTrace.finish(token, "blocked");
#endif
      return;
    }
  }

  if (control) updateControl(millis());
  if (!control || control->accept(val != "" ? val : val_s, millis()))
    _applyInput(_addr, val != "" ? val : val_s);
#ifdef RESENDER_TRACE
  if (token) ruleTrace.finish(token);
#endif
}

void ReSenderMod::send(String addr, String value)
{
  if (publish_value)
  {
    published_value = value;
    ModelSetLocalStart(url, value);
  }

  if (delay <= 0)
  {
    pub_value_t(addr, value);
  }
  else
  {
    delaySendAdd(delay, addr, value, this);
  }
#ifdef RESENDER_TRACE
  ruleTrace.output(url, addr, value, delay);
#endif
}

void ReSenderLoop(ReSenderMod *r)
{
  if (not r)
    return;
  r->run();
  ReSenderLoop(r->next());
}

void ReSenderDataIn(ReSenderMod *r, const String &addr, const String &val_s)
{
  while (r)
  {
    r->dataIn(addr, val_s);
    r = r->next();
  }
}

void ReSenderVal(ReSenderMod *r, JsonDocument &root)
{
  if (not r)
    return;
  if (r->enabled())
    r->appendVal(root);
  ReSenderVal(r->next(), root);
}
