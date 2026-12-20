/**
 * Internal ESP32 sensors and chip diagnostics.
 *
 * Enable with INTERNAL_SENSORS and select one or more:
 *   INTERNAL_SENSORS_TEMPERATURE
 *   INTERNAL_SENSORS_HALL
 *   INTERNAL_SENSORS_EFUSE
 *   INTERNAL_SENSORS_BROWNOUT
 *
 * INTERNAL_SENSORS_INTERVAL is measured in seconds and defaults to 10.
 */

#ifdef ESP32

#include <stdio.h>
#include <esp_system.h>
#include <esp_chip_info.h>
#ifdef INTERNAL_SENSORS_HALL
#if !defined(CONFIG_IDF_TARGET_ESP32)
#error "INTERNAL_SENSORS_HALL is supported only on the original ESP32"
#endif
#include <driver/adc.h>
#include <hal/adc_ll.h>
#endif
#ifdef INTERNAL_SENSORS_EFUSE
#include <esp_efuse.h>
#include <esp_adc/adc_cali_scheme.h>
#endif

#ifndef INTERNAL_SENSORS_INTERVAL
#define INTERNAL_SENSORS_INTERVAL 10
#endif

#if !defined(INTERNAL_SENSORS_TEMPERATURE) && !defined(INTERNAL_SENSORS_HALL) && !defined(INTERNAL_SENSORS_EFUSE) && !defined(INTERNAL_SENSORS_BROWNOUT)
#error "INTERNAL_SENSORS requires at least one INTERNAL_SENSORS_* source"
#endif

class InternalSensorsModel : public BaseModule {
public:
  InternalSensorsModel();
  boolean sensor();
  void val(JsonDocument& root);
  bool config_http(String url);

private:
  unsigned long prev_period = 0;
  float temperature = 0;
  int hall = 0;
  bool brownout_reset = false;
  String efuse_mac;
  int chip_revision = 0;
  String chip_model;
  int chip_cores = 0;
  uint32_t efuse_pkg_version = 0;
  String adc_calibration;
};

#ifdef INTERNAL_SENSORS_HALL
static int internalSensorsHallRead() {
  // The Hall element in the original ESP32 is read through ADC1 channels 0 and 3.
  // Arduino-ESP32 Core 3 removed the public hallRead() wrapper, so keep the
  // small hardware-specific sequence local to this module.
  adc1_config_width(ADC_WIDTH_BIT_12);
  adc1_config_channel_atten(ADC1_CHANNEL_0, ADC_ATTEN_DB_0);
  adc1_config_channel_atten(ADC1_CHANNEL_3, ADC_ATTEN_DB_0);
  adc_ll_set_hall_controller(ADC_HALL_CTRL_RTC);
  adc_ll_hall_enable();
  adc_ll_hall_phase_disable();
  int first = adc1_get_raw(ADC1_CHANNEL_0);
  adc_ll_hall_phase_enable();
  int second = adc1_get_raw(ADC1_CHANNEL_3);
  adc_ll_hall_disable();
  return first - second;
}
#endif

InternalSensorsModel::InternalSensorsModel() {
  name = "Internal sensors";
  url = "sensors";

#ifdef INTERNAL_SENSORS_EFUSE
  uint64_t mac = ESP.getEfuseMac();
  char mac_text[17];
  snprintf(mac_text, sizeof(mac_text), "%llX", (unsigned long long)mac);
  efuse_mac = mac_text;
  chip_model = ESP.getChipModel();
  esp_chip_info_t chip_info;
  esp_chip_info(&chip_info);
  chip_revision = chip_info.revision;
  chip_cores = ESP.getChipCores();
  efuse_pkg_version = esp_efuse_get_pkg_ver();
#if ADC_CALI_SCHEME_LINE_FITTING_SUPPORTED && defined(CONFIG_IDF_TARGET_ESP32)
  adc_cali_line_fitting_efuse_val_t cal;
  esp_err_t cal_result = adc_cali_scheme_line_fitting_check_efuse(&cal);
  if (cal_result != ESP_OK)
    cal = ADC_CALI_LINE_FITTING_EFUSE_VAL_DEFAULT_VREF;
  switch (cal) {
    case ADC_CALI_LINE_FITTING_EFUSE_VAL_EFUSE_TP:
      adc_calibration = "efuse_two_point";
      break;
    case ADC_CALI_LINE_FITTING_EFUSE_VAL_EFUSE_VREF:
      adc_calibration = "efuse_vref";
      break;
    default:
      adc_calibration = "default_vref";
      break;
  }
#else
  adc_calibration = "driver_managed";
#endif
#endif

#ifdef INTERNAL_SENSORS_BROWNOUT
  brownout_reset = esp_reset_reason() == ESP_RST_BROWNOUT;
#endif
}

boolean InternalSensorsModel::sensor() {
  sensor_test(INTERNAL_SENSORS_INTERVAL);

#ifdef INTERNAL_SENSORS_TEMPERATURE
  temperature = temperatureRead();
  ModelSetLocalStart(url + ".temperature", temperature);
  pub_value(url + ".temperature", temperature);
#endif

#ifdef INTERNAL_SENSORS_HALL
  hall = internalSensorsHallRead();
  ModelSetLocalStart(url + ".hall", hall);
  pub_value(url + ".hall", hall);
#endif

#ifdef INTERNAL_SENSORS_EFUSE
  ModelSetLocalStart(url + ".efuse.mac", efuse_mac);
  ModelSetLocalStart(url + ".efuse.chip_revision", chip_revision);
  ModelSetLocalStart(url + ".efuse.chip_model", chip_model);
  ModelSetLocalStart(url + ".efuse.chip_cores", chip_cores);
  ModelSetLocalStart(url + ".efuse.pkg_version", efuse_pkg_version);
  ModelSetLocalStart(url + ".efuse.adc_calibration", adc_calibration);
  pub_value(url + ".efuse.mac", efuse_mac);
  pub_value(url + ".efuse.chip_revision", chip_revision);
  pub_value(url + ".efuse.chip_model", chip_model);
  pub_value(url + ".efuse.chip_cores", chip_cores);
  pub_value(url + ".efuse.pkg_version", (unsigned int)efuse_pkg_version);
  pub_value(url + ".efuse.adc_calibration", adc_calibration);
#endif

#ifdef INTERNAL_SENSORS_BROWNOUT
  ModelSetLocalStart(url + ".brownout.last_reset", brownout_reset ? 1 : 0);
  pub_value(url + ".brownout.last_reset", brownout_reset ? 1 : 0);
#endif

  return true;
}

void InternalSensorsModel::val(JsonDocument& root) {
  // The values are included in the combined status card. Keep this module's
  // sensors.* addresses for MQTT/MY_HOME, but do not render a duplicate card.
  return;

  JsonObject data = root.createNestedObject();
  data["title"] = name;
  data["href"] = "/#" + url;
  JsonArray values = data.createNestedArray("data");

#ifdef INTERNAL_SENSORS_TEMPERATURE
  {
    JsonObject item = values.createNestedObject();
    item["type"] = "in.analog";
    item["val"] = temperature;
    item["code"] = url + ".temperature";
  }
#endif

#ifdef INTERNAL_SENSORS_HALL
  {
    JsonObject item = values.createNestedObject();
    item["type"] = "in.analog";
    item["val"] = hall;
    item["code"] = url + ".hall";
  }
#endif

#ifdef INTERNAL_SENSORS_EFUSE
  {
    JsonObject item = values.createNestedObject();
    item["type"] = "in.text";
    item["title"] = "eFuse MAC";
    item["val"] = efuse_mac;
    item["code"] = url + ".efuse.mac";
  }
  {
    JsonObject item = values.createNestedObject();
    item["type"] = "in.text";
    item["title"] = "Chip";
    item["val"] = chip_model + " rev " + String(chip_revision);
    item["code"] = url + ".efuse.chip";
  }
  {
    JsonObject item = values.createNestedObject();
    item["type"] = "in.text";
    item["title"] = "Package version";
    item["val"] = efuse_pkg_version;
    item["code"] = url + ".efuse.pkg_version";
  }
  {
    JsonObject item = values.createNestedObject();
    item["type"] = "in.text";
    item["title"] = "ADC calibration";
    item["val"] = adc_calibration;
    item["code"] = url + ".efuse.adc_calibration";
  }
#endif

#ifdef INTERNAL_SENSORS_BROWNOUT
  {
    JsonObject item = values.createNestedObject();
    item["type"] = "in.text";
    item["title"] = "Last brownout";
    item["val"] = brownout_reset ? "yes" : "no";
    item["code"] = url + ".brownout.last_reset";
  }
#endif
}

bool InternalSensorsModel::config_http(String url_) {
  if (url_ != "/" + url)
    return false;
  DynamicJsonDocument reply(1024);
#ifdef INTERNAL_SENSORS_TEMPERATURE
  reply["temperature"] = temperature;
#endif
#ifdef INTERNAL_SENSORS_EFUSE
  reply["efuse.mac"] = efuse_mac;
  reply["efuse.chip"] = chip_model + " rev " + String(chip_revision);
  reply["efuse.pkg_version"] = efuse_pkg_version;
  reply["efuse.adc_calibration"] = adc_calibration;
#endif
#ifdef INTERNAL_SENSORS_BROWNOUT
  reply["brownout.last_reset"] = brownout_reset ? 1 : 0;
#endif
  String out;
  serializeJson(reply, out);
  server.send(200, "application/json", out);
  return true;
}

void InternalSensorsModel_init() {
  addModel(new InternalSensorsModel());
}

#endif
