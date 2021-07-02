#define FIX_BAND RADIO_BAND_FM
#include <radio.h>

//#include <RDA5807M.h>
//#include <SI4705.h>
//#include <SI4721.h>
#ifdef radio == 1
#include <SI4703.h> //+
#endif
#ifdef radio == 2
#include <TEA5767.h> //+
#endif

#include <RDSParser.h>
/// get a RDS parser
RDSParser rds;

String rds_name = "-";

void RDS_process(uint16_t block1, uint16_t block2, uint16_t block3, uint16_t block4);
void DisplayServiceName(char *name);

class RADIO_Model : public BaseModule
{
public:
  RADIO_Model(String _name = "Radio");
  void loop();
  void menuItem(JsonDocument &root);
  bool config_http(String url);
  void val(JsonDocument &root);
  void dataIn(String, String);
  String get_name() { return url; };

  void sendName(String name)
  {
    ModelSetLocalStart(url + ".rds", name);
    pub_value(addr_rds, name);
  }

private:
#ifdef radio == 1
  SI4703 radio_;
#endif
#ifdef radio == 2
  TEA5767 radio_;
#endif

  boolean configJson();
  boolean load();
  void init();
  boolean save();
  void scan();

  String baseJson = "/pages_base/radio.json";

  String url = "radio";
  String name;

  String addr_volume = "m/RADIO_Model/vol";
  String addr_fre = "m/RADIO_Model/fre";
  String addr_ctrl = "m/RADIO_Model/ctrl";
  String addr_info = "m/RADIO_Model/info";
  String addr_rds = "m/RADIO_Model/rds";
  RADIO_FREQ fre = 9850;
  RADIO_FREQ fre_pre = 0;
  byte stereo = true;
  byte volume = 2;
};

void RADIO_Model::scan()
{
  RADIO_INFO ri;
  Serial.println("Scanning all available frequencies... (1)");
  float fSave = radio_.getFrequency();
  RADIO_FREQ f = radio_.getMinFrequency();
  RADIO_FREQ fMax = radio_.getMaxFrequency();
  char sFreq[12];

  // start Simple Scan: all channels
  while (f <= fMax)
  {
    radio_.setFrequency(f);
    delay(80);

    radio_.getRadioInfo(&ri);
    if (ri.tuned)
    {
      radio_.formatFrequency(sFreq, sizeof(sFreq));
      Serial.print(sFreq);
      Serial.print(' ');

      Serial.print(ri.rssi);
      Serial.print(' ');
      Serial.print(ri.snr);
      Serial.print(' ');
      Serial.print(ri.stereo ? 'S' : '-');
      Serial.print(ri.rds ? 'R' : '-');
      Serial.println();
    } // if

    // tune up by 1 step
    f += radio_.getFrequencyStep();
  } // while
  radio_.setFrequency(fSave);
  Serial.println();
}

RADIO_Model::RADIO_Model(String _name)
{
  name = _name;

  //scan();
  configJson();
  load();
  init();

  radio_.attachReceiveRDS(RDS_process);
  rds.attachServicenNameCallback(DisplayServiceName);
}

boolean RADIO_Model::configJson()
{
  tryLoad("BUTTON page", baseJson, JSON, 2024);

  JSON["title"] = name;
  JSON["url"] = "/" + url;

  configFile = FileFS.open("/pages/" + url + ".json", "w");
  if (!configFile)
  {
    to_debug(3, "Failed to open JSON file for writing");
    return false;
  }
  serializeJson(JSON, configFile);
  return true;
}

boolean RADIO_Model::load()
{
  tryLoad("RADIO load config", "/config/" + url + ".json", root, 1024);

  loadStr(addr_volume, "addr_volume", root);
  loadStr(addr_fre, "addr_fre", root);
  loadStr(addr_ctrl, "addr_ctrl", root);
  loadStr(addr_info, "addr_info", root);
  loadStr(addr_rds, "addr_rds", root);
  loadInt(fre, "fre", root);
  loadInt(stereo, "stereo", root);
  loadInt(volume, "volume", root);
}

bool RADIO_Model::save()
{
  DynamicJsonDocument root(1024);
  varToDict(addr_volume, "addr_volume", root);
  varToDict(addr_fre, "addr_fre", root);
  varToDict(addr_ctrl, "addr_ctrl", root);
  varToDict(addr_info, "addr_info", root);
  varToDict(addr_rds, "addr_rds", root);
  varToDict(fre, "fre", root);
  varToDict(stereo, "stereo", root);
  varToDict(volume, "volume", root);

  trySave("RADIO save config", "/config/" + url + ".json", root);

  init();
  return true;
}

void RADIO_Model::init()
{
  // Initialize the Radio
  radio_.init();

  // Enable information to the Serial port
  radio_.setVolume(volume);
  radio_.setMono(not stereo);
  // HERE: adjust the frequency to a local sender
  radio_.setBandFrequency(FIX_BAND, fre); // hr3 nearby Frankfurt in Germany

  char s[12];
  radio_.formatFrequency(s, sizeof(s));

  volume = radio_.getVolume();
}

void RADIO_Model::loop()
{
  if (fre_pre != fre)
  {
    fre_pre = fre;

    RADIO_INFO info;
    radio_.getRadioInfo(&info);
    String out = (info.stereo ? " STEREO" : "  MONO ") + ("  RSSI: " + String(info.rssi) + "  SNR: " + info.snr);
    ModelSetLocalStart(url + ".i", out);
    pub_value(addr_info, out);
  }
}

menuItemAdd(RADIO_Model)

    bool RADIO_Model::config_http(String url_)
{
  if (url_ != "/" + url)
    return false;

  DynamicJsonDocument root(1024);

  if (server.hasArg("addr_volume"))
  {
    addr_volume = server.arg("addr_volume");
    addr_fre = server.arg("addr_fre");
    addr_ctrl = server.arg("addr_ctrl");
    addr_info = server.arg("addr_info");
    addr_rds = server.arg("addr_rds");

    serverGetInt(fre, "fre");
    serverGetInt(stereo, "stereo");
    serverGetInt(volume, "volume");
  }

  varToDict(addr_volume, "addr_volume", root);
  varToDict(addr_fre, "addr_fre", root);
  varToDict(addr_ctrl, "addr_ctrl", root);
  varToDict(addr_info, "addr_info", root);
  varToDict(addr_rds, "addr_rds", root);
  varToDict(fre, "fre", root);
  varToDict(stereo, "stereo", root);
  varToDict(volume, "volume", root);

  if (server.hasArg("addr_volume"))
  {
    if (!save())
    {
      to_debug(3, "Failed to open config file for writing");
      root["err"] = "Data updated error.";
    }
    else
    {
      root["msg"] = "Data updated.";
    }
  }

  String out;
  serializeJson(root, out);
  server.send(200, "text/html", out);
  return true;
}

void RADIO_Model::val(JsonDocument &root)
{
  JsonObject data = root.createNestedObject();
  data["href"] = "/#" + url;
  data["title"] = name;
  JsonArray array2 = data.createNestedArray("data");

  {
    JsonObject data = array2.createNestedObject();
    data["code"] = url + ".f";
    data["type"] = "out.analog";
    data["val"] = radio_.getFrequency();
    data["mqtt"] = addr_volume;
    data["min"] = radio_.getMinFrequency();
    data["max"] = radio_.getMaxFrequency();
  }
  {
    JsonObject data = array2.createNestedObject();
    data["code"] = url + ".v";
    data["type"] = "out.analog";
    data["val"] = radio_.getVolume();
    data["mqtt"] = addr_fre;
    data["max"] = radio_.MAXVOLUME;
    data["min"] = 0;
  }
  {
    JsonObject data = array2.createNestedObject();
    data["code"] = url + ".i";
    data["type"] = "in.text";
    RADIO_INFO info;
    radio_.getRadioInfo(&info);
    data["val"] = (info.stereo ? " STEREO" : "  MONO ") + ("  RSSI: " + String(info.rssi) + "  SNR: " + info.snr);
    data["mqtt"] = addr_info;
  }
  {
    JsonObject data = array2.createNestedObject();
    data["code"] = url + ".rds";
    data["type"] = "in.text";
    data["val"] = rds_name;
    data["mqtt"] = addr_rds;
  }
}

void RADIO_Model::dataIn(String addr, String val)
{
  if (addr == "l" + url + ".f" or addr == addr_volume)
  {
    fre = StringToInt(val);
    if (fre != radio_.getFrequency())
    {
      radio_.setFrequency(fre);
      ModelSetLocalStart(url + ".f", radio_.getFrequency());
      save();
    }
  }
  if (addr == "l" + url + ".v" or addr == addr_volume)
  {
    volume = StringToInt(val);
    if (volume != radio_.getVolume())
    {
      radio_.setVolume(volume);
      ModelSetLocalStart(url + ".v", radio_.getVolume());
      save();
    }
  }
  if (addr == "l" + url + ".c" or addr == addr_ctrl)
  {
    if (val == "0")
    {
      radio_.setMute(not radio_.getMute());
    }
    if (val == "1")
    {
      radio_.seekUp();
    }
    if (val == "2")
    {
      radio_.seekDown();
    }
  }
}

void RDS_process(uint16_t block1, uint16_t block2, uint16_t block3, uint16_t block4)
{
  rds.processData(block1, block2, block3, block4);
}

RADIO_Model *RADIO_;

void DisplayServiceName(char *name)
{
  rds_name = String(name);
  RADIO_->sendName(name);
}

void RADIO_init()
{
#ifdef radio_name
    RADIO_ = new RADIO_Model(radio_name));
#else
  RADIO_ = new RADIO_Model();
#endif
    addModel(RADIO_);
}