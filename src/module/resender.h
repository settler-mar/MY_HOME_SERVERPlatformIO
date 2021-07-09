#include <base/delaySend.h>
#include <module/reSender/base.h>

class ReSender : public BaseModule
{
public:
  ReSender(int, String);
  void menuItem(JsonDocument &root);
  bool json(String url);
  bool config_http(String url);
  void dataIn(String addr, String val_s);
  void loop();
  String get_name() { return url; };

private:
  void configJson();
  void load();
  bool save();
  void init(JsonArray &root);
  bool config_http_root();
  ReSenderMod *model = nullptr;

  String baseJson = "/pages_base/rewriter.json";
  String name;
  String url;
};

ReSender::ReSender(int i, String name_)
{
  name = name_;
  url = "rewriter-" + String(i);

  configJson();
  load();
}

void ReSender::init(JsonArray &root)
{
  ReSenderMod *last_res = nullptr;
  if (model)
  {
    delete model;
  }

  byte i = 0;
  for (JsonVariant param : root)
  {
    String addr = param["addr"].as<String>();
    ReSenderMod *res;
    if (param["type"] == 1)
      res = new ReSenderMod(addr, i, param["type"]);
    elif (param["type"] == 2)
        res = new RSInvertModel(addr, i, param["type"]);
    elif (param["type"] == 3)
        res = new RSMinMaxModel(addr, i, param["type"]);
    elif (param["type"] == 4)
        res = new RSTrigerModel(addr, i, param["type"]);
    elif (param["type"] == 5)
        res = new RSFadeModel(addr, i, param["type"]);
    elif (param["type"] == 6)
        res = new RSFormulaModel(addr, i, param["type"]);
    elif (param["type"] == 7)
        res = new RSCaseModel(addr, i, param["type"]);
    elif (param["type"] == 8)
        res = new RSMorzeModel(addr, i, param["type"]);
    else continue;
    res->setParams(param["param"]);

    if (i == 0)
    {
      model = res;
    }
    else
    {
      last_res->next(res);
    }
    i++;
    last_res = res;
  }
}

void ReSender::loop()
{
  ReSenderLoop(model);
}

void ReSender::load()
{
  DynamicJsonDocument root(5000);

  File configFile = FileFS.open("/config/" + url + ".json", "r");
  if (!configFile)
  {
    to_debug(3, "Failed to open RESENDER config file for reding");
    return;
  }

  String line = configFile.readStringUntil('\n');
  deserializeJson(root, line);
  if (root.isNull())
  {
    to_debug(3, "parseObject() failed");
    return;
  }
  JsonArray r = root.as<JsonArray>();
  init(r);
}

void ReSender::menuItem(JsonDocument &root)
{
  JsonObject data = root.createNestedObject();
  data["title"] = name;
  data["url"] = "/#" + url;
}

bool ReSender::save()
{
  File configFile = FileFS.open("/config/" + url + ".json", "w");
  if (!configFile)
  {
    to_debug(3, "Failed to open config file for writing");
    return false;
  }

  DynamicJsonDocument roots(5000);
  JsonArray root = roots.createNestedArray("configs");
  byte j = 0;
  ReSenderMod *res = model;
  while (res)
  {
    JsonObject param = root.createNestedObject();
    param["param"] = res->getParams();
    param["type"] = res->getType();
    param["addr"] = res->getAddr();
    res = res->next();
    j++;
  }
  serializeJson(root, configFile);

  configFile.close();
  return true;
}

bool ReSender::json(String url_)
{
  if (!url_.startsWith("/pages/" + url))
    return false;

  String pth = url_.substring(url.length() + 8, url_.length() - 5);

  String base_path = "empty";
  if (pth == "3")
    base_path = "min_max";
  if (pth == "5")
    base_path = "fade";
  if (pth == "6")
    base_path = "formula";
  if (pth == "7")
    base_path = "case";
  if (pth == "8")
    base_path = "morze";

  String name = "transit";
  if (pth == "2")
    name = "didgi invert";
  if (pth == "3")
    name = "min-max";
  if (pth == "4")
    name = "triger";
  if (pth == "5")
    name = "fade";
  if (pth == "6")
    name = "formula (a,b,c,d: x)";
  if (pth == "7")
    name = "case";
  if (pth == "8")
    name = "morze";  

  DynamicJsonDocument JSON(3048);

  File configFile = FileFS.open("/pages_base/rw/" + base_path + ".json", "r");
  if (!configFile)
  {
    to_debug(3, "Failed to open json file");
    return false;
  }

  size_t size = configFile.size();
  std::unique_ptr<char[]> buf(new char[size]);
  configFile.readBytes(buf.get(), size);
  deserializeJson(JSON, buf.get());
  configFile.close();

  DynamicJsonDocument data(2048);
  configFile = FileFS.open("/pages_base/rw/data.json", "r");
  if (!configFile)
  {
    to_debug(3, "Failed to open json file");
    return false;
  }

  size = configFile.size();
  std::unique_ptr<char[]> buf2(new char[size]);
  configFile.readBytes(buf2.get(), size);
  deserializeJson(data, buf2.get());
  configFile.close();

  JSON["title"] = name;
  JSON["url"] = "/" + url + "-" + pth;

  setMaxListLen(JSON, maxLineCount);

  if (JSON.containsKey("data"))
    for (byte i = 0; i < JSON["data"].size(); i++)
    {
      data.add(JSON["data"][i]);
    }
  JSON["data"] = data;

  /*{
    File configFile = FileFS.open(url_, "w");
    if (!configFile)
    {
      to_debug(3, "Failed to open JSON file for writing");
      return false;
    }
    serializeJson(JSON, configFile);
    configFile.close();
  }*/

  String out;
  serializeJson(JSON, out);
  server.send(200, "text/html", out);
  return true;
  //return handleFileRead(url_);
}

bool ReSender::config_http(String url_)
{
  if (!url_.startsWith("/" + url))
    return false;

  if (url_ == "/" + url)
    return config_http_root();

  if (!server.hasArg("id"))
    return false;

  byte type = StringToInt(url_.substring(url.length() + 2));
  byte j = 0;
  ReSenderMod *res = model;
  byte id = StringToInt(server.arg("id"));

  while (res && id > j)
  {
    res = res->next();
    j++;
  }

  if (!res || id != j || res->getType() != type)
    return false;

  if (server.hasArg("type"))
  {
    DynamicJsonDocument params(3000);
    for (byte i = 0; i < server.args(); i++)
    {
      String value_t = server.arg(i);
      String name_t = server.argName(i);
      if (name_t == "plain")
        continue;
      name_t.replace("[]", "");

      if (res->isArrParam(name_t))
      {
        if (!params.containsKey(name_t))
        {
          params.createNestedArray(name_t);
        }
        if (res->isIntParam(name_t))
          params[name_t].add(StringToInt(value_t));
        elif (res->isFloatParam(name_t))
            params[name_t]
                .add(StringToFloat(value_t));
        else params[name_t].add(value_t);
        continue;
      }
      if (res->isIntParam(name_t))
        params[name_t] = StringToInt(value_t);
      elif (res->isFloatParam(name_t))
          params[name_t] = StringToFloat(value_t);
      else params[name_t] = value_t;
    }
    String out;
    serializeJson(params, out);
    res->setParams(out);
    save();
  }

  DynamicJsonDocument root(2048);
  deserializeJson(root, res->getParams());
  root["id"] = id;
  root["type"] = type;
  root["href"] = "#" + url;
  root["back"] = name;

  String out;
  serializeJson(root, out);
  server.send(200, "text/html", out);
  return true;
}

bool ReSender::config_http_root()
{
  DynamicJsonDocument root(3000);

  if (server.hasArg("id"))
  {
    byte mode_cnt = 0;
    byte cnt_a = 0;
    byte cnt_c = 0;
    int i;
    String value_t;
    String name_t;
    DynamicJsonDocument config_root(3000);
    JsonArray data = root.createNestedArray("configs");
    int data_cnt = 0;

    for (i = 0; i < server.args(); i++)
    {
      value_t = server.arg(i);
      name_t = server.argName(i);

      if (name_t == "mode" || name_t == "mode[]")
      {
        if (data_cnt == mode_cnt)
        {
          data.createNestedObject();
          data_cnt++;
        }
        data[mode_cnt]["addr"] = value_t;
        mode_cnt++;
      }

      if (name_t == "mode_type" || name_t == "mode_type[]")
      {
        if (data_cnt == cnt_a)
        {
          data.createNestedObject();
          data_cnt++;
        }
        data[cnt_a]["type"] = StringToInt(value_t);
        cnt_a++;
      }

      if (name_t == "mode_param" || name_t == "mode_param[]")
      {
        if (data_cnt == cnt_c)
        {
          data.createNestedObject();
          data_cnt++;
        }
        data[cnt_c]["params"] = value_t;
        cnt_c++;
      }
    }

    if (data_cnt > mode_cnt)
    {
      data.remove(mode_cnt);
    }

    init(data);
    if (save())
    {
      root["msg"] = "Data updated.";
    }
    else
    {
      root["err"] = "Data updated error.";
    }
  }

  JsonArray data = root.createNestedArray("mode");
  JsonArray data_m = root.createNestedArray("mode_type");
  JsonArray data_param = root.createNestedArray("mode_param");
  JsonArray data_href = root.createNestedArray("mode_href");
  JsonArray data_name = root.createNestedArray("mode_name");

  ReSenderMod *t = model;
  while (t)
  {
    data.add(t->getAddr());
    data_m.add(t->getType());
    data_param.add(t->getParams());
    data_href.add(String("#") + url + "-" + String(t->getType()) + ":id=" + String(t->getIndex()));
    data_name.add("config");
    t = t->next();
  }

  root["id"] = url;
  String out;
  serializeJson(root, out);
  server.send(200, "text/html", out);
  return true;
}

void ReSender::configJson()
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

  DynamicJsonDocument JSON(2048);
  deserializeJson(JSON, buf.get());

  JSON["title"] = name;
  JSON["url"] = "/" + url;

  setMaxListLen(JSON, maxLineCount);

  configFile = FileFS.open("/pages/" + url + ".json", "w");
  if (!configFile)
  {
    to_debug(3, "Failed to open JSON file for writing");
    return;
  }
  serializeJson(JSON, configFile);
  return;
};

void ReSender::dataIn(String addr, String val_s)
{
  ReSenderDataIn(model, addr, val_s);
}

void ReSender_Model_init()
{
  const String NAME_[] = RESENDER;

  int cnt = COUNT(NAME_);
  for (int i = 0; i < cnt; i++)
  {
    addModel(new ReSender(i, NAME_[i]));
  }
}
