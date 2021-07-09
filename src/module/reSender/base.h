class ReSenderMod
{
public:
  ReSenderMod(String _addr, byte i, byte _mode);
  ~ReSenderMod()
  {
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
  void setParams(String param);
  virtual void _setParams(String param){};
  byte getIndex() { return index; }
  String getName() { return name; }

  void dataIn(String addr, String val_s);
  virtual void _dataIn(String val_s) { 
    Serial.println("!!!base!!!");
    send(addr_out, val_s);
  };

  virtual bool _isArrParam(String name) { return false; };
  virtual bool _isIntParam(String name) { return false; };
  virtual bool _isFloatParam(String name) { return false; };

  bool isArrParam(String name);
  bool isIntParam(String name);
  bool isFloatParam(String name);

  void send(String addr, String value);

private:
  ReSenderMod *_next = nullptr;
  byte index = 0;
  byte mode = 0;
  String check_input_value = "";

  byte if_cnt = 0;
  byte is_or = 0;
  String if_v1[10];
  String if_v2[10];
  String if_mode[10];

protected:
  String addr = "";
  String addr_out = "";
  int delay = 0;
  String val = "";
  String name = "";
};

#include "invert.h"
#include "min_max.h"
#include "triger.h"
#include "fade.h"
#include "formula.h"
#include "case.h"
#include "morze.h"

ReSenderMod::ReSenderMod(String _addr, byte i, byte _mode)
{
  addr = _addr;
  index = i;
  mode = _mode;
  subscribe_value(addr);
};

void ReSenderMod::setParams(String params)
{
  DynamicJsonDocument r(4060);
  deserializeJson(r, params);

  loadStr(check_input_value, "check", r);
  loadStr(addr_out, "addr_out", r);
  loadInt(delay, "delay", r);
  loadStr(val, "val", r);
  loadInt(is_or, "is_or", r);

  if_cnt = 0;
  if (r.containsKey("if_v1") && r.containsKey("if_v2") && r.containsKey("if_mode"))
  {
    if_cnt = min(r["if_v1"].size(), min(r["if_v2"].size(), r["if_mode"].size()));
    for (byte i = 0; i < if_cnt; i++)
    {
      if_v1[i] = r["if_v1"][i].as<String>();
      if_v2[i] = r["if_v2"][i].as<String>();
      ArrAddAddrArhiveIfStr(r["if_v1"][i]);
      ArrAddAddrArhiveIfStr(r["if_v2"][i]);
      if_mode[i] = r["if_mode"][i].as<String>();
    }
  }
  _setParams(params);
}

String ReSenderMod::getParams()
{
  DynamicJsonDocument params(4060);

  deserializeJson(params, _getParams());
  varToDict(check_input_value, "check", params);
  varToDict(addr_out, "addr_out", params);
  varToDict(delay, "delay", params);
  varToDict(val, "val", params);
  varToDict(is_or, "is_or", params);

  if (if_cnt > 0)
  {
    params.createNestedArray("if_v1");
    params.createNestedArray("if_v2");
    params.createNestedArray("if_mode");
    for (byte i = 0; i < if_cnt; i++)
    {
      params["if_v1"].add(if_v1[i]);
      params["if_v2"].add(if_v2[i]);
      params["if_mode"].add(if_mode[i]);
    }
  }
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
  return _isIntParam(name);
};
bool ReSenderMod::isFloatParam(String name) { return _isFloatParam(name); };

void ReSenderMod::dataIn(String _addr, String val_s)
{
  if (addr != _addr)
    return;

  if (check_input_value != "" && check_input_value != val_s)
    return;

  if (if_cnt > 0)
  {
    bool result = true;
    for (byte i = 0; i < if_cnt; i++)
    {
      float v1 = isFloat(if_v1[i]) ? StringToWord(if_v1[i]) : getAddrArhiveF(if_v1[i]);
      float v2 = isFloat(if_v2[i]) ? StringToWord(if_v2[i]) : getAddrArhiveF(if_v2[i]);

      if (comparison(v1, if_mode[i], v2))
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
      return;
  }

  if (val != "")
    val_s = val;

  _dataIn(val_s);
}

void ReSenderMod::send(String addr, String value)
{
  if (delay <= 0)
  {
    pub_value_t(addr, value);
  }
  else
  {
    delaySendAdd(delay, addr, value);
  }
}

void ReSenderLoop(ReSenderMod *r)
{
  if (not r)
    return;
  r->loop();
  ReSenderLoop(r->next());
}

void ReSenderDataIn(ReSenderMod *r, String addr, String val_s)
{
  if (not r)
    return;
  r->dataIn(addr, val_s);
  ReSenderDataIn(r->next(), addr, val_s);
}