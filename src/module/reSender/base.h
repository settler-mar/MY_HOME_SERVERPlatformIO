#include "../../base/signal_address.h"
#include "control.h"
#include "rule_types.h"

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

#ifdef LOCAL_ADDRESS_ID
  String slotSource() const { return addr.text(); }
  bool samePorts(const ReSenderMod &other) const {
    return mode == other.mode && addr.matches(other.addr) && addr_out.matches(other.addr_out);
  }
  void setSlot(byte slot) { index = slot; }
  bool validRoute(const String &target, const String &suffix) const {
    if (strncmp(target.c_str(), "lrewriter-", 10)) return true;
    return SignalAddress::localCode(target, url + suffix);
  }
  virtual bool validRoutes(JsonVariantConst params) const {
    return validRoute(params.isNull() ? addr_out.text() : params["addr_out"].as<String>(),
                      mode == 9 || mode == 10 ? ".val" : "");
  }
#endif
  String getAddr() { return addr.text(); }
  byte getType() { return mode; }
  String getParams();
  virtual String _getParams() { return "{}"; };
  static bool parseParams(const String &params, JsonDocument &r, byte type);
  bool setParams(const String &param);
  void activate();
  bool ready(const String &source, const String &link) const {
    return enabled() && addr.matches(source) && link.length() && url == link;
  }
  void applyParams(const String &params, JsonDocument &r, std::unique_ptr<RSControl> prepared);
  virtual void resetPending() {}
#ifdef MQTT_CLIENT
  void collectMqtt(MqttTopicSet &out) {
    if (!active) return;
    out.add(addr);
    collectSecondMqtt(out);
    if (control) out.add(control->feedback);
  }
#endif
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
#ifdef LOCAL_ADDRESS_ID
  void dataIn(const String &addr, const String &val_s, uint32_t key);
#endif

  virtual void _dataIn(String val_s)
  {
    send(addr_out, val_s);
  };

  virtual void _dataInAll(const String &, const String &){};
  virtual bool _acceptInput(const String &source, const String &value, bool primary)
  {
    _dataInAll(source, value);
    return primary;
  }
  virtual void _applyInput(const String &, const String &value) { _dataIn(value); }

  virtual bool _isArrParam(String name) { return false; };
  virtual bool _isIntParam(String name) { return false; };
  virtual bool _isFloatParam(String name) { return false; };

  bool isArrParam(String name);
  bool isIntParam(String name);
  bool isFloatParam(String name);
  void appendVal(JsonDocument &root);
  virtual bool appendValPage(JsonDocument &root, size_t &page) {
    if (page) {
      --page;
      return false;
    }
    if (enabled()) appendVal(root);
    return true;
  }

  static bool hasLocalCycle(ReSenderMod *first, ReSenderMod *edited = nullptr,
                            JsonVariantConst params = JsonVariantConst(), const byte *ids = nullptr);
  void send(const SignalAddress &target, const String &value);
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
  SignalAddress if_v1[10];
  SignalAddress if_v2[10];
  String if_mode[10];

protected:
  JsonObject valueGroup(JsonDocument &root);
  void valueRoute(JsonObject data, const String &code, const SignalAddress &address);
  void sendOutput(const SignalAddress &addr, const String &value, const String &code = String());
  virtual bool secondTrigger(String &) const { return true; }
  virtual bool extraOutput(const char *, const char *, JsonVariantConst, const byte *) const { return false; }
  bool drives(const char *input, JsonVariantConst params, const byte *ids) const;
  virtual bool portsReady(JsonVariantConst) const { return true; }
  static bool copied(JsonVariantConst source, const String &value) {
    JsonString text = source.as<JsonString>();
    return !text.c_str() || (text.size() == value.length() && value == text.c_str());
  }
#ifdef MQTT_CLIENT
  virtual void collectSecondMqtt(MqttTopicSet &) {}
#endif
  byte index = 0;
  SignalSource addr;
  SignalAddress addr_out;
  String url = "";
  int delay = 0;
  String val = "";
  String name = "";
  byte publish_value = 0;
  String publish_unit = "";
  String published_value = "";
};

// Rule implementations
#ifndef RESENDER_DISABLE_SWITCH_RULES
#include "invert.h"
#include "triger.h"
#include "fade.h"
#include "case.h"
#include "morze.h"
#endif
#ifndef RESENDER_DISABLE_CALC_RULES
#include "min_max.h"
#include "formula.h"
#include "average.h"
#endif
#include "interrupts.h"
#include "diferent.h"
#include "ntc.h"
#include "tds.h"
#include "trim_mean.h"
#ifndef RESENDER_DISABLE_ADVANCED_RULES
#include "event.h"
#include "logic.h"
#endif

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

static ReSenderMod* createReSenderRule(const String &addr, byte i, byte type) {
  switch (type) {
    case 1: return new (std::nothrow) ReSenderMod(addr, i, type);
#ifndef RESENDER_DISABLE_SWITCH_RULES
    case 2: return new (std::nothrow) RSInvertModel(addr, i, type);
    case 4: return new (std::nothrow) RSTrigerModel(addr, i, type);
    case 5: return new (std::nothrow) RSFadeModel(addr, i, type);
    case 7: return new (std::nothrow) RSCaseModel(addr, i, type);
    case 8: return new (std::nothrow) RSMorzeModel(addr, i, type);
#endif
#ifndef RESENDER_DISABLE_CALC_RULES
    case 3: return new (std::nothrow) RSMinMaxModel(addr, i, type);
    case 6: return new (std::nothrow) RSFormulaModel(addr, i, type);
    case 13: return new (std::nothrow) RSAverageModel(addr, i, type);
#endif
    case 9: return new (std::nothrow) RSInterruptsModel(addr, i, type);
    case 10: return new (std::nothrow) RSDiferent(addr, i, type);
    case 11: return new (std::nothrow) RSNTCModel(addr, i, type);
    case 12: return new (std::nothrow) RSTDSModel(addr, i, type);
    case 14: return new (std::nothrow) RSTrimMeanModel(addr, i, type);
#ifndef RESENDER_DISABLE_ADVANCED_RULES
    case 15: return new (std::nothrow) RSEventModel(addr, i, type);
    case 16: return new (std::nothrow) RSLogicModel(addr, i, type);
#endif
    default: return nullptr;
  }
}

#define CaseReSenderModule res = createReSenderRule(addr, i, param["type"])

ReSenderMod::ReSenderMod(String _addr, byte i, byte _mode)
  : addr(std::move(_addr))
{
  index = i;
  mode = _mode;
};

void ReSenderMod::activate()
{
  active = true;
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
  if (!RSControl::prepare(r, prepared) || (prepared && prepared->timeout && addr.matches(prepared->feedback.text())))
    return false;
  applyParams(params, r, std::move(prepared));
  for (byte i = 0; i < if_cnt; i++)
    if (!copied(r["if_v1"][i], if_v1[i]) || !copied(r["if_v2"][i], if_v2[i]) ||
        !copied(r["if_mode"][i], if_mode[i]))
      return false;
  return addr_out.copied(r["addr_out"]) && copied(r["val"], val) &&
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
  inactive = r["disabled"] | 0;
  invalidParams.reset();

  loadStr(check_input_value, "check", r);
  addr_out.load(r, "addr_out");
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
  if (active) mqttRequestTopics();
}

String ReSenderMod::getParams()
{
  if (invalidParams)
    return *invalidParams;
  DynamicJsonDocument params(4060);

  if (deserializeJson(params, _getParams()) || !params.is<JsonObject>()) return "";
  if (inactive) params["disabled"] = 1;
  if (control) control->save(params);
  if (check_input_value != "")
    varToDict(check_input_value, "check", params);
  varToDict(addr_out.text(), "addr_out", params);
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
  return out.length() == measureJson(params) ? out : String();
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
  if (!publish_value || mode == 9 || mode == 10)
  {
    getVal(root);
    return;
  }

  JsonObject data = valueGroup(root);
  data["type"] = "in.analog";
  data["val"] = published_value;
  valueRoute(data, url, addr_out);
  if (publish_unit != "")
    data["unit"] = publish_unit;
}

__attribute__((noinline)) JsonObject ReSenderMod::valueGroup(JsonDocument &root)
{
  JsonObject data = root.createNestedObject();
  data["title"] = name + " " + String(index);
  data["href"] = "/#" + url;
  return data;
}

__attribute__((noinline)) void ReSenderMod::valueRoute(JsonObject data, const String &code, const SignalAddress &address)
{
  data["code"] = code;
  data["mqtt"] = address.text();
}

void ReSenderMod::dataIn(const String &_addr, const String &val_s)
{
#ifdef LOCAL_ADDRESS_ID
  dataIn(_addr, val_s, localRouteId(_addr));
}

void ReSenderMod::dataIn(const String &_addr, const String &val_s, uint32_t key)
{
  const bool primary = addr.matches(_addr, key);
#else
  const bool primary = addr.matches(_addr);
#endif
  if (!enabled() || inactive || pauseMs)
    return;
  // A falling request aborts a running step before substitutions and filters.
  if (control && !control->next.empty() && primary && val_s == "0") {
    control->waiting = false;
    return;
  }
  if (control && control->waiting && !control->confirmed &&
#ifdef LOCAL_ADDRESS_ID
      control->feedback.matches(key, _addr)) {
#else
      control->feedback.matches(_addr)) {
#endif
    uint32_t now = millis();
    updateControl(now);
    if (control->waiting && val_s == control->expected) {
      control->confirmed = true;
      control->changed = now;
    }
    return;
  }
  if (!_acceptInput(_addr, val_s, primary))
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
      const String left = if_v1[i].text();
      const String right = if_v2[i].text();
      float v1 = isFloat(left) ? StringToWord(left) : getAddrArhiveF(left);
      float v2 = isFloat(right) ? StringToWord(right) : getAddrArhiveF(right);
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

bool ReSenderMod::drives(const char *input, JsonVariantConst params, const byte *ids) const
{
  if (!input || input[0] != 'l' || !input[1]) return false;
  if (params.isNull()) {
    if (addr_out.matches(input) || (control && (control->next.matches(input) || control->error.matches(input)))) return true;
  } else if (params["addr_out"] == input || params["next_addr"] == input || params["error_addr"] == input)
    return true;

  const char *suffix = nullptr;
  if (url.length() && !strncmp(input + 1, url.c_str(), url.length())) {
    suffix = input + 1 + url.length();
    if (!*suffix && mode != 9 && mode != 10) return true;
    if (mode == 11 && (!strcmp(suffix, ".valid") || !strcmp(suffix, ".r"))) return true;
  }
  return extraOutput(input, suffix, params, ids);
}

// Count each pair once, even when two outputs reach the same rule.
bool ReSenderMod::hasLocalCycle(ReSenderMod *first, ReSenderMod *edited, JsonVariantConst params, const byte *ids)
{
  byte outgoing[256] = {};
  byte removed[32] = {};
  unsigned count = 0;
  for (auto *r = first; r; r = r->next())
    if (++count > 256) return true;

  // Decode each input once per pass, then remove rules without outgoing edges.
  auto visit = [&](ReSenderMod *dest, bool add) {
    if (dest != edited && dest->disabled()) return true;
    const String source = dest->addr.text();
    if (!dest->addr.matches(source)) return false;
    String second;
    if (dest->mode == 16) {
      if (dest == edited) {
        second = params["input2"] | "";
        if (!copied(params["input2"], second)) return false;
      } else if (!dest->secondTrigger(second)) return false;
    }
    unsigned i = 0;
    for (auto *r = first; r; r = r->next(), ++i) {
      if (r != edited && r->disabled()) continue;
      JsonVariantConst outputs = r == edited ? params : JsonVariantConst();
      if (!r->drives(source.c_str(), outputs, ids) && !r->drives(second.c_str(), outputs, ids)) continue;
      if (dest == r) return false;
      if (add) ++outgoing[i];
      else --outgoing[i];
    }
    return true;
  };
  for (auto *r = first; r; r = r->next())
    if (!visit(r, true)) return true;
  while (count) {
    unsigned before = count;
    unsigned i = 0;
    for (auto *r = first; r; r = r->next(), ++i) {
      byte mask = 1U << (i & 7);
      if (outgoing[i] || (removed[i >> 3] & mask)) continue;
      removed[i >> 3] |= mask;
      --count;
      if (!visit(r, false)) return true;
    }
    if (count == before) return true;
  }
  return false;
}

void ReSenderMod::send(const SignalAddress &target, const String &value)
{
  sendOutput(target, value);
}

void ReSenderMod::sendOutput(const SignalAddress &addr, const String &value, const String &code)
{
  const String &port = code.length() ? code : url;
  if (publish_value && !code.length()) published_value = value;
  const uint32_t key = localRouteId(port, false);
  const bool own = addr.route() == SignalAddress::Route::Local &&
    (key && addr.localId() ? addr.localId() == key : SignalAddress::localCode(addr.text(), port));
  if (!own || delay <= 0) {
#ifdef LOCAL_ADDRESS_ID
    ModelSetLocalStart(port, value, key);
#else
    ModelSetLocalStart(port, value);
#endif
  }
  if (addr.empty()) return;

  if (delay > 0)
    delaySendAdd(delay, addr.text(), value, this, own);
  else if (!own)
    pub_signal_t(addr, value);
#ifdef RESENDER_TRACE
  ruleTrace.output(url, addr.text(), value, delay);
#endif
}

void ReSenderLoop(ReSenderMod *r)
{
  if (not r)
    return;
  r->run();
  ReSenderLoop(r->next());
}

void ReSenderDataIn(ReSenderMod *r, const String &addr, const String &val_s, uint32_t key)
{
  while (r)
  {
#ifdef LOCAL_ADDRESS_ID
    r->dataIn(addr, val_s, key);
#else
    r->dataIn(addr, val_s);
#endif
    r = r->next();
  }
}

void ReSenderDataIn(ReSenderMod *r, const String &addr, const String &val_s)
{
  ReSenderDataIn(r, addr, val_s, localRouteId(addr));
}

void ReSenderVal(ReSenderMod *r, JsonDocument &root)
{
  if (not r)
    return;
  if (r->enabled())
    r->appendVal(root);
  ReSenderVal(r->next(), root);
}
