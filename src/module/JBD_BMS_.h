
/**
 * JBD_BMS_ module.  JBD-style BMS over UART.
 *
 * https://github.com/syssi/esphome-jbd-bms/blob/main/components/jbd_bms/jbd_bms.cpp#L177
 *
 * Parameters:
 *   JBD_BMS_NAME                 — enables this module (required)
 *
 * @generated-doc — regenerate with `python3 dev_tool/add_module_docs.py`
 */

#define JBM_CHANGER_TIMER 50
#define MAX_NO_RESPONSE_COUNT 5

#define JBD_PKT_START 0xDD
#define JBD_PKT_END 0x77
#define JBD_CMD_READ 0xA5
#define JBD_CMD_WRITE 0x5A

#define JBD_CMD_HWINFO 0x03
#define JBD_CMD_CELLINFO 0x04
#define JBD_CMD_HWVER 0x05

#define JBD_CMD_ENTER_FACTORY 0x00
#define JBD_CMD_EXIT_FACTORY 0x01
// Set remaining capacity
#define JBD_CMD_CAP_REM 0xE0
// Set charging/discharging bitmask
#define JBD_CMD_MOS 0xE1
// Enable/disable balancer
#define JBD_CMD_BALANCER 0xE2

#define JBD_MOS_CHARGE 0x01
#define JBD_MOS_DISCHARGE 0x02

#define JBD_ERRORS_SIZE 16
static const char *const ERRORS[JBD_ERRORS_SIZE] = {
    "Cell overvoltage",              // 0x00
    "Cell undervoltage",             // 0x01
    "Pack overvoltage",              // 0x02
    "Pack undervoltage",             // 0x03
    "Charging over temperature",     // 0x04
    "Charging under temperature",    // 0x05
    "Discharging over temperature",  // 0x06
    "Discharging under temperature", // 0x07
    "Charging overcurrent",          // 0x08
    "Discharging overcurrent",       // 0x09
    "Short circuit",                 // 0x0A
    "IC front-end error",            // 0x0B
    "Mosfet Software Lock",          // 0x0C (See register 0xE1 "MOSFET control")
    "Charge timeout Close",          // 0x0D
    "Unknown (0x0E)",                // 0x0E
    "Unknown (0x0F)",                // 0x0F
};

#define JBD_INPUT_BUFFER_SIZE 64

#define JBD_BMS_ON_CHANGE                        \
  {                                              \
    if (new_val != val)                          \
    {                                            \
      val = new_val;                             \
      ModelSetLocalStart(url + "." + name, val); \
      pub_value(out_addr + "." + name, val);     \
    }                                            \
  }

class JBD_BMSModel : public BaseModule
{
public:
  JBD_BMSModel();
  void loop();
  bool config_http(String url);
  String valStr();
  void dataIn(String, String);

private:
  boolean configJson();
  boolean load();
  boolean save();

  void send_command(uint8_t action, uint8_t function);
  bool write_register(uint8_t address, uint16_t value);
  bool change_mosfet_status(uint8_t address, uint8_t bitmask, bool state);

  bool get_data(byte command);
  void get_hwinfo();
  void get_cellinfo();
  void get_hwver();

  void update_val_float(String name, float new_val, float &val) JBD_BMS_ON_CHANGE;

  void update_val_byte(String name, byte new_val, byte &val) JBD_BMS_ON_CHANGE;

  void update_val_str(String name, String new_val, String &val) JBD_BMS_ON_CHANGE;

  void update_val_bool(String name, bool new_val, bool &val) JBD_BMS_ON_CHANGE;

  void update_val_16(String name, uint16_t new_val, uint16_t &val) JBD_BMS_ON_CHANGE;

  uint8_t jbd_get_8bit(byte i)
  {
    return (uint8_t(input_buffer[i + 4]) << 0);
  }

  uint16_t jbd_get_16bit(byte i)
  {
    return (uint16_t(input_buffer[i + 0 + 4]) << 8) | (uint16_t(input_buffer[i + 1 + 4]) << 0);
  };

  uint32_t jbd_get_32bit(byte i)
  {
    return (uint32_t(jbd_get_16bit(i + 0)) << 16) | (uint32_t(jbd_get_16bit(i + 2)) << 0);
  };

  uint16_t chksum_(const uint8_t data[], const uint16_t len)
  {
    uint16_t checksum = 0x00;
    for (uint16_t i = 0; i < len; i++)
    {
      checksum = checksum - data[i];
    }
    return checksum;
  }

  String baseJson = "/pages_base/blank.json";

  byte HWINFO_read_period = 10;
  byte HWINFO_read_timer = 0;
  byte CELLINFO_read_period = 10;
  byte CELLINFO_read_timer = 0;

  String production_date = "0000/00/00";

  byte cell_count = 0;
  float total_voltage = 0;
  float current = 0;
  float power = 0;
  float capacity_remaining_sensor = 0;
  float nominal_capacity_sensor = 0;
  float charging_cycles_sensor = 0;
  float balancer_status_bitmask_sensor = 0;
  bool balancing_binary_sensor = 0;
  float errors_bitmask_sensor = 0;
  float software_version_sensor = 0;
  byte state_of_charge_sensor = 0;
  byte mosfet_status = 0;
  byte operation_status_bitmask_sensor = 0;
  byte charging_binary_sensor = 0;
  byte charging_switch = 0;
  byte discharging_binary_sensor = 0;
  byte discharging_switch = 0;
  byte temperature_sensors = 0;
  float temperatures[6] = {0, 0, 0, 0, 0, 0};

  String device_model = "";

  byte mosfet_status_ = 255;

  byte input_buffer[JBD_INPUT_BUFFER_SIZE];
  byte input_buffer_pos = 0;

  float cells_voltage[16];

  String out_addr = "m/JBD_BMSModel";
  String pwr_addr = "";
  byte power_state = 0;

  byte changer_start = 90;
  String changer_addr = "m/changer";
  int changer_state = 0;
  byte changer = 0;
  int changer_timer = 0;
  void set_changer(byte st, byte send_to = 0);
  byte period_turn_on = 30;
  void test_changer();

  byte wait_load_pw_state = 0;
};

JBD_BMSModel::JBD_BMSModel()
{
  to_debug(2, "JBD_BMS init");
#ifdef JBD_BMS_NAME
  name = JBD_BMS_NAME;
#else
  name = "JBD_BMS";
#endif

  url = "jdbbms";

  JBD_BMS.begin(9600, SERIAL_8N1, 16, 17);

  configJson();
  load();
}

boolean JBD_BMSModel::configJson()
{
  tryLoad("JBD_BMS page", baseJson, JSON, 4096);

  JSON["title"] = name;
  JSON["url"] = "/" + url;

  //*-*- Вывод данных на страницу
  {
    JsonObject data = JSON["data"].createNestedObject();
    data["type"] = "hidden";
    data["title"] = "";
    data["name"] = "url";
  }
  {
    JsonObject data = JSON["data"].createNestedObject();
    data["type"] = "input";
    data["title"] = "HWINFO read period";
    data["name"] = "HWINFO_read_period";
  }
  {
    JsonObject data = JSON["data"].createNestedObject();
    data["type"] = "input";
    data["title"] = "CELLINFO read period";
    data["name"] = "CELLINFO_read_period";
  }
  {
    JsonObject data = JSON["data"].createNestedObject();
    data["type"] = "command_form";
    data["title"] = false;
    JsonArray items = data.createNestedArray("data");
    {
      JsonObject item = items.createNestedObject();
      item["type"] = "submit";
      item["name"] = "send";
      item["value"] = "get HWINFO";
      item["vars"]["command"] = JBD_CMD_HWINFO;
    }
    {
      JsonObject item = items.createNestedObject();
      item["type"] = "submit";
      item["name"] = "send";
      item["value"] = "get CELLINFO";
      item["vars"]["command"] = JBD_CMD_CELLINFO;
    }
  }
  {
    JsonObject data = JSON["data"].createNestedObject();
    data["type"] = "text";
    data["title"] = "nominal capacity";
    data["name"] = "nominal_capacity_sensor";
  }
  {
    JsonObject data = JSON["data"].createNestedObject();
    data["type"] = "text";
    data["title"] = "cell count";
    data["name"] = "cell_count";
  }
  {
    JsonObject data = JSON["data"].createNestedObject();
    data["type"] = "text";
    data["title"] = "production date";
    data["name"] = "production_date";
  }
  {
    JsonObject data = JSON["data"].createNestedObject();
    data["type"] = "select";
    data["title"] = "changer start on out 1 voltage";
    data["name"] = "changer_start";
    JsonObject variant = data.createNestedObject("variant");
    variant["0"] = "off";
    variant["10"] = "10%";
    variant["20"] = "20%";
    variant["30"] = "30%";
    variant["40"] = "40%";
    variant["50"] = "50%";
    variant["60"] = "60%";
    variant["70"] = "70%";
    variant["80"] = "80%";
    variant["85"] = "85%";
    variant["90"] = "90%";
    variant["95"] = "95%";
    variant["98"] = "98%";
  }
  {
    JsonObject data = JSON["data"].createNestedObject();
    data["type"] = "addr_out";
    data["title"] = "changer addr";
    data["name"] = "changer_addr";
  }
  {
    JsonObject data = JSON["data"].createNestedObject();
    data["type"] = "addr_out";
    data["title"] = "out addr";
    data["name"] = "out_addr";
  }
  {
    JsonObject data = JSON["data"].createNestedObject();
    data["type"] = "addr_in";
    data["title"] = "addr power state (if empty - not control)";
    data["name"] = "pwr_addr";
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

boolean JBD_BMSModel::load()
{
  tryLoad("JBD_BMS load config", "/config/" + url + ".json", root, 3064);
  loadInt(HWINFO_read_period, "HWINFO_read_period", root);
  loadInt(CELLINFO_read_period, "CELLINFO_read_period", root);
  loadStr(out_addr, "out_addr", root);
  loadStr(changer_addr, "changer_addr", root);
  loadInt(changer_start, "changer_start", root);
  loadStr(pwr_addr, "pwr_addr", root);
  wait_load_pw_state = 10;
  return true;
}

bool JBD_BMSModel::save()
{
  DynamicJsonDocument root(3064);
  root["HWINFO_read_period"] = HWINFO_read_period;
  root["CELLINFO_read_period"] = CELLINFO_read_period;
  root["out_addr"] = out_addr;
  root["changer_addr"] = changer_addr;
  root["changer_start"] = changer_start;
  root["pwr_addr"] = pwr_addr;

  trySave("JBD_BMS save config", "/config/" + url + ".json", root);
  wait_load_pw_state = 10;
  return true;
}

void JBD_BMSModel::send_command(uint8_t action, uint8_t function)
{
  uint8_t frame[7];
  uint8_t data_len = 0;

  frame[0] = JBD_PKT_START;
  frame[1] = action;
  frame[2] = function;
  frame[3] = data_len;
  auto crc = chksum_(frame + 2, data_len + 2);
  frame[4] = crc >> 8;
  frame[5] = crc >> 0;
  frame[6] = JBD_PKT_END;

  JBD_BMS.write(frame, 7);
  JBD_BMS.flush();
}

bool JBD_BMSModel::write_register(uint8_t address, uint16_t value)
{
  uint8_t frame[9];
  uint8_t data_len = 2;

  frame[0] = JBD_PKT_START;
  frame[1] = JBD_CMD_WRITE;
  frame[2] = address;
  frame[3] = data_len;
  frame[4] = value >> 8;
  frame[5] = value >> 0;
  auto crc = chksum_(frame + 2, data_len + 2);
  frame[6] = crc >> 8;
  frame[7] = crc >> 0;
  frame[8] = JBD_PKT_END;

  // ESP_LOGVV(TAG, "Send command: %s", format_hex_pretty(frame, sizeof(frame)).c_str());
  JBD_BMS.write(frame, 9);
  JBD_BMS.flush();

  return true;
}

bool JBD_BMSModel::change_mosfet_status(uint8_t address, uint8_t bitmask, bool state)
{
  if (mosfet_status_ == 255)
  {
    // ESP_LOGE(TAG, "Unable to change the Mosfet status because it's unknown");
    return false;
  }

  uint16_t value = (mosfet_status_ & (~(1 << bitmask))) | ((uint8_t)state << bitmask);

  mosfet_status_ = value;

  value ^= (1 << 0);
  value ^= (1 << 1);

  return write_register(address, value);
}

bool JBD_BMSModel::get_data(uint8_t command)
{
  send_command(JBD_CMD_READ, command);

  byte try_cnt = 8;
  while (!JBD_BMS.available() && try_cnt--)
  {
    delay(100);
  }
  if (try_cnt == 0)
    return false;

  input_buffer_pos = 0;
  // Serial.print("input_buffer: ");
  while (JBD_BMS.available())
  {
    JBD_BMS.readBytes(&input_buffer[input_buffer_pos], 1);
    // Serial.print(input_buffer[input_buffer_pos], HEX);
    input_buffer_pos++;
  }
  // Serial.println();

  if (input_buffer_pos < 5)
  {
    to_debug(2, "Received too short response");
    return false;
  }

  if (input_buffer[0] != JBD_PKT_START || input_buffer[input_buffer_pos - 1] != JBD_PKT_END || input_buffer[1] != command)
  {
    to_debug(2, "Invalid response frame");
    return false;
  }

  uint16_t crc = chksum_(input_buffer + 2, input_buffer_pos - 5);
  uint16_t crc_received = input_buffer[input_buffer_pos - 2] | (input_buffer[input_buffer_pos - 3] << 8);
  if (crc != crc_received)
  {
    to_debug(2, "CRC mismatch error");
    // Serial.print("CRC mismatch ");
    // Serial.print(crc, HEX);
    // Serial.print(" ");
    // Serial.println(crc_received, HEX);
    return false;
  }

  return true;
}

void JBD_BMSModel::get_hwinfo()
{
  if (!get_data(JBD_CMD_HWINFO))
  {
    to_debug(3, "Failed to get HWINFO");
    return;
  }

  update_val_float("voltage", jbd_get_16bit(0) * 0.01f, total_voltage);
  update_val_float("current", (int16_t)jbd_get_16bit(2) * 0.01f, current);
  update_val_float("power", total_voltage * current, power);

  //  4    2   0x01 0xF3              Residual Capacity                            499
  update_val_float("capacity", jbd_get_16bit(4) * 0.01f, capacity_remaining_sensor);

  //  6    2   0x01 0xF4              Nominal Capacity                             500
  update_val_float("max_capacity", jbd_get_16bit(6) * 0.01f, nominal_capacity_sensor);

  //  8    2   0x00 0x00              Cycle Life
  update_val_float("cycles", jbd_get_16bit(8), charging_cycles_sensor);

  // 10    2   0x2C 0x7C              Production date
  uint16_t production_date_ = jbd_get_16bit(10);
  update_val_str("date", String(2000 + (production_date_ >> 9)) + "/" + String((production_date_ >> 5) & 0x0f) + "/" + String(production_date_ & 0x1f),
                 production_date);
  // ESP_LOGD(TAG, "  Date of manufacture: %d.%d.%d", 2000 + (production_date >> 9), (production_date >> 5) & 0x0f,
  //          production_date & 0x1f);

  // 12    4   0x00 0x00 0x00 0x00    Balancer Status
  uint32_t balance_status_bitmask_ = jbd_get_32bit(12);
  update_val_float("balancer", balance_status_bitmask_, balancer_status_bitmask_sensor);
  update_val_bool("balancing", balance_status_bitmask_ > 0, balancing_binary_sensor);

  // 16    2   0x00 0x00              Protection Status
  uint16_t errors_bitmask = jbd_get_16bit(16);
  update_val_float("error", errors_bitmask, errors_bitmask_sensor);
  // errors_text_sensor = error_bits_to_string_(errors_bitmask);

  // 18    1   0x80                   Version                                      0x10 = 1.0, 0x80 = 8.0
  update_val_float("version", (jbd_get_8bit(18) >> 4) + ((jbd_get_8bit(18) & 0x0f) * 0.1f), software_version_sensor);

  // 19    1   0x64                   State of charge
  update_val_byte("on_charge", jbd_get_8bit(19), state_of_charge_sensor);

  // 20    1   0x03                   Mosfet bitmask
  uint8_t operation_status = jbd_get_8bit(20);
  update_val_byte("mosfets", operation_status, mosfet_status);
  update_val_byte("os_bit", operation_status, operation_status_bitmask_sensor);
  update_val_byte("charg_bin_sensor", operation_status & JBD_MOS_CHARGE, charging_binary_sensor);
  update_val_byte("charg", operation_status & JBD_MOS_CHARGE, charging_switch);
  update_val_byte("d_bin_sensor", operation_status & JBD_MOS_DISCHARGE, discharging_binary_sensor);
  update_val_byte("d_switch", operation_status & JBD_MOS_DISCHARGE, discharging_switch);

  // 21    2   0x04                   Cell count
  update_val_byte("cells", jbd_get_8bit(21), cell_count);

  // 22    3   0x03                   Temperature sensors
  // 23    2   0x0B 0x8D              Temperature 1
  // 25    2   0x0B 0x8C              Temperature 2
  // 27    2   0x0B 0x88              Temperature 3
  update_val_byte("t_cnt", min(jbd_get_8bit(22), (uint8_t)6), temperature_sensors);
  for (uint8_t i = 0; i < temperature_sensors; i++)
  {
    update_val_float("t_" + String(i + 1), (float)(jbd_get_16bit(23 + (i * 2)) - 2731) * 0.1f, temperatures[i]);
  }
}

void JBD_BMSModel::get_cellinfo()
{
  if (cell_count == 0)
  {
    to_debug(2, "Cell count is 0, skipping CELLINFO");
    return;
  }

  if (!get_data(JBD_CMD_CELLINFO))
  {
    to_debug(2, "Failed to get CELLINFO");
    return;
  }

  // Byte Len  Payload                Content              Coeff.      Unit        Example value
  // 0     2   0x0F 0x3B              Cell voltage 1       0.001       V           3899 = 3.899
  // 2     2   0x0F 0x30              Cell voltage 2       0.001       V
  // 4     2   0x0F 0x2D              Cell voltage 3       0.001       V
  // 6     2   0x0F 0x31              Cell voltage 4       0.001       V

  float min_cell_voltage = 100.0f;
  float max_cell_voltage = -100.0f;
  float average_cell_voltage = 0.0f;
  uint8_t min_voltage_cell = 0;
  uint8_t max_voltage_cell = 0;
  for (uint8_t i = 0; i < cell_count; i++)
  {
    float cell_voltage = (float)jbd_get_16bit(0 + (i * 2)) * 0.001f;
    average_cell_voltage = average_cell_voltage + cell_voltage;
    if (cell_voltage < min_cell_voltage)
    {
      min_cell_voltage = cell_voltage;
      min_voltage_cell = i + 1;
    }
    if (cell_voltage > max_cell_voltage)
    {
      max_cell_voltage = cell_voltage;
      max_voltage_cell = i + 1;
    }
    update_val_float("cell_" + String(i + 1), cell_voltage, cells_voltage[i]);
  }
  average_cell_voltage = average_cell_voltage / cell_count;
}

void JBD_BMSModel::get_hwver()
{
  if (!get_data(JBD_CMD_HWVER))
  {
    // ESP_LOGE(TAG, "Failed to get HWVER");
    return;
  }
}

void JBD_BMSModel::loop()
{
  if (HWINFO_read_timer >= HWINFO_read_period)
  {
    get_hwinfo();
    HWINFO_read_timer = 0;
  }
  else
  {
    HWINFO_read_timer++;
  }

  if (CELLINFO_read_timer >= CELLINFO_read_period)
  {
    get_cellinfo();
    CELLINFO_read_timer = 0;
  }
  else
  {
    CELLINFO_read_timer++;
  }

  if (changer_timer > 0)
  {
    changer_timer--;
  }
  else
  {
    test_changer();
    changer_timer = JBM_CHANGER_TIMER;
  }

  if (wait_load_pw_state)
  {
    wait_load_pw_state--;
    if (wait_load_pw_state == 0)
    {
      if (pwr_addr.length() > 3)
      {
        String v = getLocalVal(pwr_addr);
        Serial.println(v);
        if (v.length() > 0)
        {
          power_state = v.toInt();
        }
      }
    }
  }
}

void JBD_BMSModel::test_changer()
{
  bool need_change = (changer != 0);
  if (cell_count == 0)
    return;

  if (capacity_remaining_sensor < nominal_capacity_sensor * changer_start / 100)
  {
    need_change = true;
  }

  if (pwr_addr.length() > 3)
  {
    if (power_state == 0)
    {
      need_change = false;
    }
  }

  if (current <= 0 && changer != 0)
  {
    need_change = false;
  }

  if (changer == 0 && need_change)
  {
    set_changer(1);
    return;
  }

  if (changer != 0)
  {
    if (!need_change)
    {
      if (changer_state > 0)
      {
        changer_state--;
        if (changer_state == 0)
        {
          set_changer(0);
        }
      }
    }
    else
    {
      changer_state = 29;
    }
  }
  ModelSetLocalStart(url + ".changer_state", changer_state);
}

bool JBD_BMSModel::config_http(String url_)
{
  if (url_ != "/" + url)
    return false;

  if (server.hasArg("url"))
  {
    HWINFO_read_period = server.arg("HWINFO_read_period").toInt();
    CELLINFO_read_period = server.arg("CELLINFO_read_period").toInt();
    out_addr = server.arg("out_addr");
    changer_addr = server.arg("changer_addr");
    changer_start = server.arg("changer_start").toInt();
    pwr_addr = server.arg("pwr_addr");
    save();
  }
  if (server.hasArg("command"))
  {
    Serial.print("command: ");
    uint8_t command = server.arg("command").toInt();
    Serial.println(command);
    switch (command)
    {
    case JBD_CMD_HWINFO:
      get_hwinfo();
      break;
    case JBD_CMD_CELLINFO:
      get_cellinfo();
      break;
    case JBD_CMD_HWVER:
      get_hwver();
      break;
    default:
      break;
    }
  }

  DynamicJsonDocument root(3048);
  root["url"] = url;
  root["HWINFO_read_period"] = HWINFO_read_period;
  root["CELLINFO_read_period"] = CELLINFO_read_period;
  root["changer_start"] = changer_start;
  root["pwr_addr"] = pwr_addr;
  root["out_addr"] = out_addr;
  root["changer_addr"] = changer_addr;
  root["nominal_capacity_sensor"] = nominal_capacity_sensor;
  root["cell_count"] = cell_count;
  root["production_date"] = production_date;

  String out;
  serializeJson(root, out);
  server.send(200, "text/html", out);
  return true;
}

String JBD_BMSModel::valStr()
{
  String out = "{\"title\":\"" + name + "\",\"href\":\"/#" + url + "\",\"tpl\":\"bmc\",\"data\":[";

  out += "{\"code\":\"" + url + ".count\",\"type\":\"in.analog\",\"val\":\"" + cell_count + "\"}";

  out += ",{\"code\":\"" + url + ".need_change\",\"type\":\"out.analog\",\"val\":\"\"}";

  out += ",{\"code\":\"" + url + ".date\",\"type\":\"in.text\",\"val\":\"" + production_date + "\"}";
  out += ",{\"code\":\"" + url + ".changer_state\",\"type\":\"out.analog\",\"val\":\"" + changer_state + "\"}";
  out += ",{\"code\":\"" + url + ".changer\",\"type\":\"out.didgi\",\"val\":\"" + changer + "\"}";
  if (pwr_addr.length() > 3)
  {
    out += ",{\"code\":\"" + url + ".power_state\",\"type\":\"in.didgi\",\"val\":\"" + power_state + "\"}";
  }

  out += ",{\"code\":\"" + url + ".voltage\",\"type\":\"in.analog\",\"val\":\"" + total_voltage + "\",\"group\": \"block_0\",\"ch\": \"ch0\",\"unit_name\": \"Voltage\",\"unit\": \"V\",\"min\":" + String(cell_count * 2.5) + ",\"max\":" + String(cell_count * 3.45) + "}";
  out += ",{\"code\":\"" + url + ".level\",\"type\":\"in.analog\",\"val\":\"" + capacity_remaining_sensor + "\",\"group\": \"block_0\",\"ch\": \"ch0\",\"max\":\"" + nominal_capacity_sensor + "\",\"unit_name\": \"cap\",\"unit\": \"Ah\",\"min\":0}";
  out += ",{\"code\":\"" + url + ".power\",\"type\":\"in.analog\",\"val\":\"" + power + "\",\"group\": \"block_0\",\"ch\": \"ch0\",\"unit_name\": \"Power\",\"unit\": \"W\",\"min\":-2000,\"max\":2000}";
  out += ",{\"code\":\"" + url + ".current\",\"type\":\"in.analog\",\"val\":\"" + current + "\",\"group\": \"block_0\",\"ch\": \"ch0\",\"unit_name\": \"Current\",\"unit\": \"A\",\"min\":-100,\"max\":100}";

  for (uint8_t i = 0; i < cell_count; i++)
  {
    out += ",{\"code\":\"" + url + ".cell_" + i + "\",\"type\":\"in.analog\",\"val\":\"" + cells_voltage[i] + "\",\"group\": \"block_1\",\"ch\": \"ch" + i + "\",\"max\":3.4,\"unit_name\": \"Voltage\",\"unit\": \"V\",\"min\":2.5}";
  }

  for (uint8_t i = 0; i < temperature_sensors; i++)
  {
    out += ",{\"code\":\"" + url + ".t_" + i + "\",\"type\":\"in.analog\",\"val\":\"" + temperatures[i] + "\",\"group\": \"block_2\",\"ch\": \"ch" + i + "\",\"class\":\"temp\",\"unit_name\": \"Temperature\",\"unit\": \"°C\",\"max\":100,\"min\":0}";
  }
  return out + "]}";
}

void JBD_BMSModel::dataIn(String addr, String val)
{
  if (addr == pwr_addr)
  {
    power_state = val != "0" ? 255 : 0;
    ModelSetLocalStart(url + ".power_state", power_state);
  }
  if (addr == changer_addr or addr == String("l") + url + ".changer")
  {
    set_changer(val == "0" ? 0 : 1, addr == changer_addr ? 1 : 2);
  }
}

void JBD_BMSModel::set_changer(byte st, byte send_to)
{
  if ((st > 0) == (changer > 0))
    return;

  if (st == 0)
  {
    changer = 0;
    changer_state = 0;
  }
  else
  {
    changer = 255;
    changer_state = period_turn_on;
  }
  ModelSetLocalStart(url + ".changer_state", changer_state);

  if (send_to != 2)
  {
    ModelSetLocalStart(url + ".changer", changer);
  }
  if (send_to != 1)
  {
    pub_value(changer_addr, changer ? "255" : "0");
  }
}

void JBD_BMSModel_init()
{
  addModel(new JBD_BMSModel());
}
