#define TAC11xx_GET_INT 0x03

#define TAC11xx_addr_voltage {0x00, 0x00, 0x00, 0x02}
#define TAC11xx_addr_current {0x00, 0x06, 0x00, 0x02}
#define TAC11xx_addr_active_power {0x00, 0x0C, 0x00, 0x02}
#define TAC11xx_addr_reactive_power {0x00, 0x12, 0x00, 0x02}
#define TAC11xx_addr_apparent_power {0x00, 0x18, 0x00, 0x02}
#define TAC11xx_addr_frequency {0x00, 0x2A, 0x00, 0x01}
#define TAC11xx_addr_active_power_demand {0x00, 0x66, 0x00, 0x02}
#define TAC11xx_addr_reactive_power_demand {0x00, 0x68, 0x00, 0x02}
#define TAC11xx_addr_apparent_power_demand {0x00, 0x6A, 0x00, 0x02}
#define TAC11xx_addr_current_demand {0x00, 0x6C, 0x00, 0x02}
#define TAC11xx_addr_import_active_power_demand {0x00, 0x74, 0x00, 0x02}
#define TAC11xx_addr_export_active_power_demand {0x00, 0x76, 0x00, 0x02}
#define TAC11xx_addr_total_import_active_energy {0x04, 0x00, 0x00, 0x02}
#define TAC11xx_addr_total_export_active_energy {0x04, 0x02, 0x00, 0x02}
#define TAC11xx_addr_total_active_energy {0x04, 0x04, 0x00, 0x02}
#define TAC11xx_addr_total_import_reactive_energy {0x04, 0x06, 0x00, 0x02}
#define TAC11xx_addr_total_export_reactive_energy {0x04, 0x08, 0x00, 0x02}
#define TAC11xx_addr_total_reactive_energy {0x04, 0x0A, 0x00, 0x02}

#define TAC11xx_koef_voltage 0.01
#define TAC11xx_koef_current 0.001
#define TAC11xx_koef_active_power 0.001
#define TAC11xx_koef_reactive_power 0.001
#define TAC11xx_koef_apparent_power 0.001
#define TAC11xx_koef_frequency 0.01
#define TAC11xx_koef_active_power_demand 0.001
#define TAC11xx_koef_reactive_power_demand 0.001
#define TAC11xx_koef_apparent_power_demand 0.001
#define TAC11xx_koef_current_demand 0.001
#define TAC11xx_koef_import_active_power_demand 0.001
#define TAC11xx_koef_export_active_power_demand 0.001
#define TAC11xx_koef_total_import_active_energy 0.01
#define TAC11xx_koef_total_export_active_energy 0.01
#define TAC11xx_koef_total_active_energy 0.01
#define TAC11xx_koef_total_import_reactive_energy 0.01
#define TAC11xx_koef_total_export_reactive_energy 0.01
#define TAC11xx_koef_total_reactive_energy 0.01

#define TAC11xx_unit_voltage "V"
#define TAC11xx_unit_current "A"
#define TAC11xx_unit_active_power "kW"
#define TAC11xx_unit_reactive_power "kVAR"
#define TAC11xx_unit_apparent_power "kVA"
#define TAC11xx_unit_frequency "Hz"
#define TAC11xx_unit_active_power_demand "kW"
#define TAC11xx_unit_reactive_power_demand "kVAR"
#define TAC11xx_unit_apparent_power_demand "kVA"
#define TAC11xx_unit_current_demand "A"
#define TAC11xx_unit_import_active_power_demand "kW"
#define TAC11xx_unit_export_active_power_demand "kW"
#define TAC11xx_unit_total_import_active_energy "kWh"
#define TAC11xx_unit_total_export_active_energy "kWh"
#define TAC11xx_unit_total_active_energy "kWh"
#define TAC11xx_unit_total_import_reactive_energy "kVARh"
#define TAC11xx_unit_total_export_reactive_energy "kVARh"
#define TAC11xx_unit_total_reactive_energy "kVARh"

struct TAC11xx_data_params_struct
{
  String name;
  byte addr[4];
  float koef;
  String unit;
};

TAC11xx_data_params_struct TAC11xx_data_params[] = {
    {"Voltage", TAC11xx_addr_voltage, TAC11xx_koef_voltage, TAC11xx_unit_voltage},
    {"Current", TAC11xx_addr_current, TAC11xx_koef_current, TAC11xx_unit_current},
    {"Active Power", TAC11xx_addr_active_power, TAC11xx_koef_active_power, TAC11xx_unit_active_power},
    {"Reactive Power", TAC11xx_addr_reactive_power, TAC11xx_koef_reactive_power, TAC11xx_unit_reactive_power},
    {"Apparent Power", TAC11xx_addr_apparent_power, TAC11xx_koef_apparent_power, TAC11xx_unit_apparent_power},
    {"Frequency", TAC11xx_addr_frequency, TAC11xx_koef_frequency, TAC11xx_unit_frequency},
    {"Active Power Demand", TAC11xx_addr_active_power_demand, TAC11xx_koef_active_power_demand, TAC11xx_unit_active_power_demand},
    {"Reactive Power Demand", TAC11xx_addr_reactive_power_demand, TAC11xx_koef_reactive_power_demand, TAC11xx_unit_reactive_power_demand},
    {"Apparent Power Demand", TAC11xx_addr_apparent_power_demand, TAC11xx_koef_apparent_power_demand, TAC11xx_unit_apparent_power_demand},
    {"Current Demand", TAC11xx_addr_current_demand, TAC11xx_koef_current_demand, TAC11xx_unit_current_demand},
    {"Import Active Power Demand", TAC11xx_addr_import_active_power_demand, TAC11xx_koef_import_active_power_demand, TAC11xx_unit_import_active_power_demand},
    {"Export Active Power Demand", TAC11xx_addr_export_active_power_demand, TAC11xx_koef_export_active_power_demand, TAC11xx_unit_export_active_power_demand},
    {"Total Import Active Energy", TAC11xx_addr_total_import_active_energy, TAC11xx_koef_total_import_active_energy, TAC11xx_unit_total_import_active_energy},
    {"Total Export Active Energy", TAC11xx_addr_total_export_active_energy, TAC11xx_koef_total_export_active_energy, TAC11xx_unit_total_export_active_energy},
    {"Total Active Energy", TAC11xx_addr_total_active_energy, TAC11xx_koef_total_active_energy, TAC11xx_unit_total_active_energy},
    {"Total Import Reactive Energy", TAC11xx_addr_total_import_reactive_energy, TAC11xx_koef_total_import_reactive_energy, TAC11xx_unit_total_import_reactive_energy},
    {"Total Export Reactive Energy", TAC11xx_addr_total_export_reactive_energy, TAC11xx_koef_total_export_reactive_energy, TAC11xx_unit_total_export_reactive_energy},
    {"Total Reactive Energy", TAC11xx_addr_total_reactive_energy, TAC11xx_koef_total_reactive_energy, TAC11xx_unit_total_reactive_energy}};

#define TAC11xx_PARAM_CNT (sizeof(TAC11xx_data_params) / sizeof(TAC11xx_data_params[0]))

class TACModel : public BaseModule
{

public:
  TACModel();
  void loopFast();
  void loop();
  bool config_http(String url_);
  String valStr();
  void dataIn(String addr, String val);
  bool canGetLocalValue() { return true; };
  String getLocalValue(String addr);

private:
  String baseJson = "/pages_base/blank.json";

  bool configJson();
  bool save();
  bool load();

  uint16_t calculateCRC(uint8_t *data, uint8_t length);
  bool check_crc(uint8_t *data, uint8_t length);
  void send_request(byte addr, byte func, byte *data, byte length);
  bool read_int(byte addr_index, byte param_index);

  void set_online(byte addr_index, bool online);
  void test_has_addr_send();
  bool is_init = false;
  bool need_save = false;

  byte addr_list[TAC11xx_MAX_CNT];
  byte addr_cnt = 0;
  byte params_settings[TAC11xx_MAX_CNT][TAC11xx_PARAM_CNT];
  int data[TAC11xx_MAX_CNT][18];
  int data_send_data[TAC11xx_MAX_CNT][18];
  int data_send_local_data[TAC11xx_MAX_CNT][18];
  bool is_online[TAC11xx_MAX_CNT];
  int is_online_send[TAC11xx_MAX_CNT];
  byte offline_counter[TAC11xx_MAX_CNT];
  byte try_offline_check = 3;

  String out_addr;

  int read_period = 30;
  byte chech_offline_by_param = 0;
  byte chech_offline_period = T_PERIOD / 2;

  byte read_cnt = 1;
  byte chech_offline_cnt = 1;

  bool has_addr_send = false;
  String addr_send = "ltac_send";
  bool has_new_offline = false;
};

TACModel::TACModel()
{
  to_debug(2, "TAC11xx model created");
  name = "TAC11xx";
  url = "tac11xx";
  out_addr = "ltac_pub";
  read_cnt = 2;
  chech_offline_cnt = 2;

  configJson();
  for (int i = 0; i < TAC11xx_MAX_CNT; i++)
  {
    addr_list[i] = i;
    is_online[i] = false;
    offline_counter[i] = 0;

    for (int j = 0; j < TAC11xx_PARAM_CNT; j++)
    {
      params_settings[i][j] = 1;
      data[i][j] = 0;
      data_send_data[i][j] = 0;
      data_send_local_data[i][j] = 0;
    }
  }

  // Serial2.begin(9600, SERIAL_8N1, 16, 17);
  TAC11xx_SERIAL.begin(9600, SERIAL_8N1, 16, 17);
  if (!TAC11xx_SERIAL)
  {
    to_debug(2, "Serial TACxxx failed to start");
  }
  else
  {
    to_debug(2, "Serial TACxxx started");
  }

  load();
  test_has_addr_send();
}

void TACModel::test_has_addr_send()
{
  for (byte i = 0; i < TAC11xx_PARAM_CNT; i++)
  {
    for (byte j = 0; j < addr_cnt; j++)
    {
      if (params_settings[j][i] == 3)
      {
        has_addr_send = true;
        return;
      }
    }
  }
}

bool TACModel::configJson()
{
  tryLoad("TACxxx page", baseJson, JSON, 5096);

  JSON["title"] = name;
  JSON["url"] = "/" + url;

  JsonObject types = JSON.createNestedObject("types");
  {
    JsonArray item_type = types.createNestedArray("tac");
    {
      {
        JsonObject item = item_type.createNestedObject();
        item["type"] = "input";
        item["title"] = "addr";
        item["name"] = "addr";
        item["width"] = "60px";
      }
      for (byte i = 0; i < TAC11xx_PARAM_CNT; i++)
      {
        JsonObject item = item_type.createNestedObject();
        item["type"] = "select";
        item["title"] = TAC11xx_data_params[i].name;
        item["name"] = "param_" + String(i);
        JsonObject variant = item.createNestedObject("variant");
        variant["0"] = "OFF";
        variant["1"] = "Real time";
        variant["2"] = "Only local";
        variant["3"] = "by command";
      }
    }
  }
  {
    JsonObject data = JSON["data"].createNestedObject();
    data["type"] = "hidden";
    data["title"] = "";
    data["name"] = "url";
  }
  {
    JsonObject data = JSON["data"].createNestedObject();
    data["type"] = "multiinput";
    data["title"] = "Chenal params";
    data["name"] = "tac";
    data["class_name"] = "vertical";
    data["maxLine"] = TAC11xx_MAX_CNT;
    data["minLine"] = 1;
    data["subtype"] = "tac";
  }
  {
    JsonObject data = JSON["data"].createNestedObject();
    data["type"] = "addr_out";
    data["title"] = "Out addr";
    data["name"] = "out_addr";
  }
  {
    JsonObject data = JSON["data"].createNestedObject();
    data["type"] = "addr_in";
    data["title"] = "Command get value (only by command)";
    data["name"] = "addr_send";
  }
  {
    JsonObject data = JSON["data"].createNestedObject();
    data["type"] = "input";
    data["title"] = "Read period (in tact)";
    data["name"] = "read_period";
  }
  {
    JsonObject data = JSON["data"].createNestedObject();
    data["type"] = "select";
    data["title"] = "Check offline by param";
    data["name"] = "chech_offline_by_param";
    JsonObject variant = data.createNestedObject("variant");
    variant["255"] = "OFF";
    for (byte i = 0; i < TAC11xx_PARAM_CNT; i++)
    {
      variant[String(i)] = TAC11xx_data_params[i].name;
    }
  }
  {
    JsonObject data = JSON["data"].createNestedObject();
    data["type"] = "input";
    data["title"] = "Check offline period (in tact)";
    data["name"] = "chech_offline_period";
  }
  {
    JsonObject data = JSON["data"].createNestedObject();
    data["type"] = "input";
    data["title"] = "try offline check count";
    data["name"] = "try_offline_check";
  }

  configFile = FileFS.open("/pages/" + url + ".json", "w");
  if (!configFile)
  {
    to_debug(3, "Failed to open JSON file for writing");
    return false;
  }
  serializeJson(JSON, configFile);
  return true;
}

bool TACModel::load()
{
  tryLoad("INA3221 load config", "/config/" + url + ".json", root, 4096);

  if (root.containsKey("tac"))
  {
    JsonArray tac_params = root["tac"];
    addr_cnt = tac_params.size();
    for (byte i = 0; i < addr_cnt && i < TAC11xx_MAX_CNT; i++)
    {
      JsonObject item = tac_params[i];
      addr_list[i] = item["addr"];
      for (byte j = 0; j < TAC11xx_PARAM_CNT; j++)
      {
        params_settings[i][j] = item["param_" + String(j)];
      }
    }
  }
  loadStr(out_addr, "out_addr", root);
  loadStr(addr_send, "addr_send", root);
  loadIntMin(read_period, "read_period", root, T_PERIOD);
  loadIntMin(try_offline_check, "try_offline_check", root, 2);
  loadInt(chech_offline_by_param, "chech_offline_by_param", root);
  loadIntMin(chech_offline_period, "chech_offline_period", root, T_PERIOD / 2);
  return true;
}

bool TACModel::save()
{
  DynamicJsonDocument root(5096);
  JsonArray tac_params = root.createNestedArray("tac");
  if (addr_cnt < 1)
    addr_cnt = 1;
  if (addr_cnt > TAC11xx_MAX_CNT)
    addr_cnt = TAC11xx_MAX_CNT;
  for (byte i = 0; i < addr_cnt; i++)
  {
    JsonObject item = tac_params.createNestedObject();
    item["addr"] = addr_list[i];
    for (byte j = 0; j < TAC11xx_PARAM_CNT; j++)
    {
      item["param_" + String(j)] = params_settings[i][j];
    }
  }
  root["out_addr"] = out_addr;
  root["addr_send"] = addr_send;
  root["read_period"] = read_period;
  root["try_offline_check"] = try_offline_check;
  root["chech_offline_by_param"] = chech_offline_by_param;
  root["chech_offline_period"] = chech_offline_period;
  trySave("TAC11xx save config", "/config/" + url + ".json", root);
  need_save = false;
  return true;
}

uint16_t TACModel::calculateCRC(uint8_t *data, uint8_t length)
{
  uint16_t crc = 0xFFFF;

  for (uint8_t pos = 0; pos < length; pos++)
  {
    crc ^= (uint16_t)data[pos];

    for (uint8_t i = 8; i != 0; i--)
    {
      if ((crc & 0x0001) != 0)
      {
        crc >>= 1;
        crc ^= 0xA001;
      }
      else
      {
        crc >>= 1;
      }
    }
  }
  return crc;
}

// Функция для проверки контрольной суммы CRC16
bool TACModel::check_crc(uint8_t *data, uint8_t length)
{
  uint16_t crc = calculateCRC(data, length - 2);
  uint16_t crc_received = data[length - 2] | (data[length - 1] << 8);
  return crc == crc_received;
}

void TACModel::send_request(byte addr, byte func, byte *data, byte length)
{
  byte request[8];
  request[0] = addr;
  request[1] = func;
  for (int i = 0; i < length; i++)
  {
    request[i + 2] = data[i];
  }
  uint16_t crc = calculateCRC(request, length + 2);
  request[length + 2] = crc & 0xFF;
  request[length + 3] = crc >> 8;
  TAC11xx_SERIAL.write(request, length + 4);
}

bool TACModel::read_int(byte addr_index, byte param_index)
{
  if (addr_index >= addr_cnt or addr_list[addr_index] == 0)
    return false;
  send_request(addr_list[addr_index], TAC11xx_GET_INT, TAC11xx_data_params[param_index].addr, 4);

  byte try_cnt = 8;
  while (!TAC11xx_SERIAL.available() && try_cnt--)
  {
    delay(100);
  }
  if (try_cnt == 0)
    return false;

  byte response[10];
  byte pos = 0;
  while (TAC11xx_SERIAL.available())
  {
    TAC11xx_SERIAL.readBytes(&response[pos], 1);
    pos++;
  }

  if (!check_crc(response, pos))
  {
    return false;
  }

  int value = 0;
  for (int i = 0; i < response[2]; i++)
  {
    value += response[i + 3] << (8 * (response[2] - i - 1));
  }
  data[addr_index][param_index] = value;
  return true;
}

void TACModel::set_online(byte addr_index, bool online)
{
  if (is_online[addr_index] != online)
  {
    if (online)
    {
      is_online[addr_index] = true;
      is_online_send[addr_index] = 0;
    }
    else
    {
      if (offline_counter[addr_index] < try_offline_check)
      {
        offline_counter[addr_index]++;
      }
      else
      {
        has_new_offline = true;
        is_online[addr_index] = false;
        is_online_send[addr_index] = 0;
      }
    }
  }
  if (online)
  {
    offline_counter[addr_index] = 0;
  }

  ModelSetLocalStart(url + ".online_calc." + String(addr_index), String(online ? 255 : 0) + "_" + String(offline_counter[addr_index]));
  if (is_online_send[addr_index] > 0)
  {
    is_online_send[addr_index]--;
  }
  else
  {
    ModelSetLocalStart(url + ".online." + String(addr_index), is_online[addr_index] ? 255 : 0);
    pub_value(out_addr + ".online." + String(addr_index), is_online[addr_index] ? 255 : 0);
    is_online_send[addr_index] = 150;
  }
}

bool TACModel::config_http(String url_)
{
  if (url_ != "/" + url)
    return false;
  // DynamicJsonDocument root(4048);

  if (server.hasArg("url"))
  {
    String value_t;
    String name_t;
    addr_cnt = 0;
    byte param_cnt[TAC11xx_PARAM_CNT];

    out_addr = server.arg("out_addr");
    addr_send = server.arg("addr_send");
    read_period = server.arg("read_period").toInt();
    try_offline_check = server.arg("try_offline_check").toInt();
    if (try_offline_check < 2)
      try_offline_check = 2;
    chech_offline_by_param = server.arg("chech_offline_by_param").toInt();
    chech_offline_period = server.arg("chech_offline_period").toInt();

    for (byte j = 0; j < TAC11xx_PARAM_CNT; j++)
    {
      param_cnt[j] = 0;

      for (byte i = 0; i < TAC11xx_MAX_CNT; i++)
      {
        params_settings[i][j] = 0;
      }
    }

    for (int i = 0; i < server.args(); i++)
    {
      value_t = server.arg(i);
      name_t = server.argName(i);
      if (name_t == "tac_addr" || name_t == "tac_addr[]")
      {
        if (addr_cnt >= TAC11xx_MAX_CNT)
          continue;
        addr_list[addr_cnt] = value_t.toInt();
        addr_cnt++;
        continue;
      }
      if (!name_t.startsWith("tac_param_"))
        continue;
      byte param_index = name_t.substring(10).toInt();

      if (param_index >= TAC11xx_PARAM_CNT or param_cnt[param_index] >= TAC11xx_MAX_CNT)
        continue;
      int param_value = value_t.toInt();
      if (param_value < 0 || param_value > 5)
        continue;
      params_settings[param_cnt[param_index]][param_index] = param_value;
      param_cnt[param_index]++;
    }
    if (addr_cnt > TAC11xx_MAX_CNT)
    {
      addr_cnt = TAC11xx_MAX_CNT;
    }

    need_save = true;
  }

  String out = "{";
  out += "\"title\":\"" + name + "\",";
  out += "\"url\":\"/" + url + "\",";
  out += "\"tpl\":\"table\",";
  out += "\"out_addr\":\"" + out_addr + "\",";
  out += "\"addr_send\":\"" + addr_send + "\",";
  out += "\"read_period\":" + String(read_period) + ",";
  out += "\"try_offline_check\":" + String(try_offline_check) + ",";
  out += "\"chech_offline_by_param\":" + String(chech_offline_by_param) + ",";
  out += "\"chech_offline_period\":" + String(chech_offline_period) + ",";
  out += "\"tac_addr\":[";
  for (byte i = 0; i < addr_cnt; i++)
  {
    out += String(addr_list[i]);
    if (i < addr_cnt - 1)
      out += ",";
  }
  out += "],\"tac\":[";
  for (byte i = 0; i < addr_cnt; i++)
  {
    out += String(i);
    if (i < addr_cnt - 1)
      out += ",";
  }
  out += "],";
  for (byte i = 0; i < TAC11xx_PARAM_CNT; i++)
  {
    out += "\"tac_param_" + String(i) + "\":[";
    for (byte j = 0; j < addr_cnt; j++)
    {
      out += String(params_settings[j][i]);
      if (j < addr_cnt - 1)
        out += ",";
    }
    out += "]";
    if (i < TAC11xx_PARAM_CNT - 1)
      out += ",";
  }
  out += "}";

  server.send(200, "text/html", out);
  return true;
}

void TACModel::loop()
{
  if (need_save)
  {
    Serial.println("TAC11xx save");
    save();
  }
}

void TACModel::loopFast()
{
  chech_offline_cnt--;
  read_cnt--;

  if (read_cnt == 0)
  {
    chech_offline_cnt = chech_offline_period;
    read_cnt = read_period;
    for (byte i = 0; i < addr_cnt; i++)
    {
      if (is_online[i] or is_init == false)
      {
        for (byte j = 0; j < TAC11xx_PARAM_CNT; j++)
        {
          if (params_settings[i][j] != 0)
          {
            if (read_int(i, j))
            {
              if (is_init == false)
                continue;
              if (data[i][j] != data_send_local_data[i][j]) // send local on change
              {
                data_send_local_data[i][j] = data[i][j];
                ModelSetLocalStart(url + "." + String(i) + "." + String(j), data[i][j] * TAC11xx_data_params[j].koef);
              }
              if (params_settings[i][j] == 1 && data[i][j] != data_send_data[i][j]) // send on change && real time
              {
                data_send_data[i][j] = data[i][j];
                pub_value(out_addr + "." + String(i) + "." + String(j), data[i][j] * TAC11xx_data_params[j].koef);
              }
            }
            else
            {
              // set_online(i, false);
              break;
            }
          }
        }
      }
    }
    is_init = true;
  }
  if (chech_offline_cnt == 0 && chech_offline_period != 0 && chech_offline_by_param != 255)
  {
    chech_offline_cnt = chech_offline_period;
    for (byte i = 0; i < addr_cnt; i++)
    {
      set_online(i, read_int(i, chech_offline_by_param));
    }
    if (read_cnt < chech_offline_period)
    {
      read_cnt = chech_offline_period;
    }
  }
  if (has_addr_send && has_new_offline)
  {
    for (byte i = 0; i < addr_cnt; i++)
    {
      if (is_online[i] == false)
      {
        for (byte j = 0; j < TAC11xx_PARAM_CNT; j++)
        {
          if (params_settings[i][j] == 3 && data[i][j] != data_send_data[i][j])
          {
            data_send_data[i][j] = data[i][j];
            pub_value(out_addr + "." + String(i) + "." + String(j), data[i][j] * TAC11xx_data_params[j].koef);
          }
        }
      }
    }
  }
}

String TACModel::getLocalValue(String addr)
{
  if (!addr.startsWith(url))
  {
    return "";
  }
  addr = addr.substring(url.length() + 1);
  if (addr.indexOf('.') == -1)
  {
    return "";
  }
  byte addr_index = addr.substring(0, addr.indexOf('.')).toInt();
  addr = addr.substring(addr.indexOf('.') + 1);
  if (addr == "online")
  {
    return is_online[addr_index] ? "255" : "0";
  }
  byte param_index = addr.toInt();
  if (param_index >= TAC11xx_PARAM_CNT)
  {
    return "";
  }
  return String(data[addr_index][param_index] * TAC11xx_data_params[param_index].koef);
}
String TACModel::valStr()
{
  String out = "{\"title\":\"" + name + "\",\"url\":\"/#" + url + "\",\"tpl\":\"table\",\"data\":[";
  // JsonObject d = root.createNestedObject();
  // d["title"] = name;
  // d["href"] = "/#" + url;
  // d["tpl"] = "table";
  // JsonArray array2 = d.createNestedArray("data");
  for (byte i = 0; i < addr_cnt; i++)
  {
    if (i > 0)
    {
      out += ",";
    }
    {
      /*JsonObject d_val = array2.createNestedObject();
      d_val["code"] = url + ".online." + String(i);
      d_val["type"] = "in.didgi";
      d_val["title"] = "Online";
      d_val["val"] = is_online[i] ? "255" : "0";
      d_val["column"] = i;
      d_val["row"] = -1;*/
      out += "{\"code\":\"" + url + ".online." + String(i) +
             "\",\"type\":\"in.didgi\",\"title\":\"Online\",\"val\":" + (is_online[i] ? "\"255\"" : "\"0\"") +
             ",\"column\":" + String(i) +
             ",\"row\":-1}";
    }
    for (byte j = 0; j < TAC11xx_PARAM_CNT; j++)
    {
      if ((params_settings[i][j] != 0) || (chech_offline_by_param == j))
      {
        /*JsonObject d_val = array2.createNestedObject();
        d_val["code"] = url + "." + String(i) + "." + String(j);
        d_val["type"] = "in.analog";
        d_val["title"] = TAC11xx_data_params[j].name;
        d_val["val"] = data[i][j] * TAC11xx_data_params[j].koef;
        d_val["unit"] = TAC11xx_data_params[j].unit;
        d_val["koef"] = TAC11xx_data_params[j].koef;
        d_val["column"] = i;
        d_val["row"] = j;*/
        out += ",{\"code\":\"" + url + "." + String(i) + "." + String(j) +
               "\",\"type\":\"in.analog\",\"title\":\"" + TAC11xx_data_params[j].name +
               "\",\"val\":" + String(data[i][j] * TAC11xx_data_params[j].koef) +
               ",\"unit\":\"" + TAC11xx_data_params[j].unit +
               "\",\"koef\":" + String(TAC11xx_data_params[j].koef) +
               ",\"column\":" + String(i) +
               ",\"row\":" + String(j) + "}";
      }
    }
  }
  return out + "]}";
}

void TACModel::dataIn(String addr, String val)
{
  if (addr == addr_send)
  {
    for (byte i = 0; i < addr_cnt; i++)
    {
      for (byte j = 0; j < TAC11xx_PARAM_CNT; j++)
      {
        if (params_settings[i][j] == 3 && data[i][j] != data_send_data[i][j])
        {
          data_send_data[i][j] = data[i][j];
          pub_value(out_addr + "." + String(i) + "." + String(j), data[i][j] * TAC11xx_data_params[j].koef);
        }
      }
    }
  }
}

void TAC11xx_Model_init()
{
  addModel(new TACModel());
}