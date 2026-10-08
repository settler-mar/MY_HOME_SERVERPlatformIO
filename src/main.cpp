// #include <Arduino.h> //Увеличивает объем памяти на 12% для esp12 и замедляет скорость работы
#include "base/define.h"
#include "base/init.h"

#include <ArduinoJson.h> //https://github.com/bblanchon/ArduinoJson
#include <SPI.h>

#include <WebSocketsServer.h>

#include "Ticker.h"

#include "../config.h"
#include "base/pre.h"

#include "base/base_module_pre.h"
#include "base/global.h"
#include "base/convert.h"
#include "base/config.h"
#include "base/helpers.h"
#include "base/local_tasks.h"
#include "base/debuger.h"

uint16_t last_sec, last_sec2, t_sec;

#ifdef SSDP_MODE
#ifdef ESP32
#include <ESP32SSDP.h>
#else
#include <ESP8266SSDP.h>
#endif
#ifdef ETHERNET_ONLY
bool ssdp_started = false;
uint32_t ssdp_last_attempt = 0;
#endif
#endif

#ifdef Multicast
#include "base/Multicast.h"
#endif

#ifdef NetBios
#include "base/NetBios.h"
#endif

#ifdef MQTT_CLIENT
#include <MQTTClient.h>
#include "base/mqtt_client.h"
#endif

#ifdef NARODMON_CLIENT
#include "base/narodmon.h"
#endif

#ifdef SoftwareSerialPortPins0
#include <SoftwareSerial.h>
SoftwareSerial SoftwareSerial0 SoftwareSerialPortPins0;
#endif

#ifdef ESP_auth_def
#include "base/auth_pre.h"
#endif

#include "base/web_server.h"
#include "base/net_helper.h"
#include "base/network_manager.h"

#ifdef wifi_ota
#include "base/OTA.h"
#endif

#ifdef wifi_update
#include "base/wifi_updater.h"
#endif

#ifdef ESP_auth_def
#include "base/auth.h"
#endif

#include "base/config_f.h"

#include "base/base_module.h"
#include "base/entity_registry.h"
#if defined(HA_DISCOVERY) && defined(MQTT_CLIENT)
#include "module/ha_discovery.h"
#endif
// #include "module/test.h"

#ifdef WATCH_DOG
#include "module/watch_dog.h"
#endif

#ifdef WS2812_PINS
#include "module/ws2812.h"
#endif

#ifdef WS_DIDGI_PINS
#include "module/ws_didgi.h"
#endif

#ifdef WS_INDICATOR_PINS
#include "module/ws_indicator.h"
#endif

#ifdef PID_NAME
#include "module/pid.h"
#endif

#ifdef TERMOSTAT_NAME
#include "module/termostat.h"
#endif

#ifdef RESENDER
#include "module/resender.h"
#endif

#ifdef CRONE_NAME
#include "module/crone.h"
#endif

#ifdef LOGS
#include "module/logs.h"
#endif

#ifdef TM1637_PINS
#include "module/tm1637.h"
#endif

#ifdef ANALOG_PINS
#include "module/analog.h"
#endif

#ifdef COUNTER_PINS
#include "module/counter.h"
#endif

#ifdef SERVO_PINS
#include "module/servo.h"
#endif

#ifdef CCS811
#include "module/ccs811.h"
#endif

#ifdef BME_280
#include <Adafruit_BME280.h>
#include "module/bme280.h"
#endif

#ifdef BMP_180
#include "Adafruit_BMP085.h"
#include "module/bmp180.h"
#endif

#ifdef AIR_TH_MODE
#include "module/AIR_TH.h"
#endif

#ifdef ENS160_ADDR
#include "module/ENS160.h"
#endif

#ifdef GP2Y10_PINS_ANALOG
#include "module/GP2Y10.h"
#endif

#ifdef ENCODER
#include "module/encoderMy.h"
#endif

#ifdef MODES_NAME
#include "module/modes.h"
#endif

#ifdef PROGRESS_BAR_NAME
#include "module/progressbar.h"
#endif

#ifdef DHT_PIN
#include <DHT.h>
#include <DHT_U.h>
#include "module/dht.h"
#endif

#ifdef ONE_WIRE_PORT
#include <OneWire.h>
#include "base/ow_module_pre.h"

#include "module/one-wire/ds18b20.h"
#include "module/one-wire/ds2408.h"
#include "module/one-wire/ds2450.h"

#include "module/one-wire.h"
#include "base/ow_module.h"
#endif

#ifdef RC433_PINS
#include "module/rc433.h"
#endif

#ifdef RDM6300_
#include "module/rdm6300.h"
#endif

#ifdef radio
#include "module/radio_.h"
#endif

#ifdef ADS1115_ADDR
// #include "ADS1115.h"
#include "Adafruit_ADS1015.h"
#include "module/ads1115.h"
#endif

#ifdef MCP4017_INIT
#include "module/MCP4017.h"
#endif

#ifdef BH1750_ADDR
#include <BH1750.h>
#include "module/bh1750.h"
#endif

#ifdef VL53L0X_
#include "module/vl53l0x.h"
#endif

#ifdef DIMER_ZC
#include "module/dimer.h"
#endif

#if defined(GPIO_EXP) || defined(DIDGI_PINS)
#include "module/gpio_exp.h"
#endif

#ifdef INA3221_ADDR
#include <INA3221.h>
#include "module/INA3221_.h"
#endif

#ifdef JBD_BMS
#include "module/JBD_BMS_.h"
#endif

#ifdef PCA9685_ADDR
#include <PCA9685.h>
#include "module/pca9685_.h"
#endif

#ifdef TIME_C
#include "module/time.h"
#endif

#ifdef ROLLER_BLINDS
#include "module/roller_binds.h"
#endif

#ifdef SCREEN_TYPE
#include "module/screen.h"
#endif

#ifdef BUTTON_CTRL
#include "module/buttons.h"
#endif

#ifdef BUTTON_LONG
#include "module/buttons_long.h"
#endif

#ifdef JSON_PARSER
#include "module/json.h"
#endif

#ifdef FPM_CONTROL
#include "module/fpm_control.h"
#endif

#ifdef MOTOR_STEP
#include "module/motor_step.h"
#endif

#ifdef TAC11xx_SERIAL
#include "module/tac11xx.h"
#endif

#ifdef KWS306L_SERIAL
#include "module/kws_306l.h"
#endif
#ifdef MY_485
#include "module/my_485.h"
#endif

#ifdef MY_HOME_LINK
#include "module/my_home_link.h"
#endif

#ifdef MQTT_CLIENT
void loopMQTT();
#endif

boolean start_s;
byte longInterval;
void loopProcessing();
void loopMain();

#ifdef TWO_CORE
void loopCore0(void *parameter)
{
  for (;;)
  {
    loopProcessing();
    delay(10);
  }
}
void loopCore1(void *parameter)
{
  for (;;)
  {
    loopMain();
    delay(10);
  }
}
#endif

void initModel()
{
#if defined(HA_DISCOVERY) && defined(MQTT_CLIENT)
  HA_Discovery_Model_init();
#endif
#ifdef WS2812_PINS
  WS2812Model_init();
#endif

#ifdef WS_DIDGI_PINS
  WS_DIDGI_Model_init();
#endif

#ifdef WS_INDICATOR_PINS
  WS_INDICATOR_Model_init();
#endif

#ifdef SCREEN_TYPE
  SCREEN_Model_init();
#endif

#ifdef WATCH_DOG
  WATCH_DOG_Model_init();
#endif

#ifdef ANALOG_PINS
  AnalogModel_init();
#endif

#ifdef COUNTER_PINS
  CounterModel_init();
#endif

#ifdef SERVO_PINS
  ServoModel_init();
#endif

#ifdef ENCODER
  EncoderMY_Model_init();
#endif

#ifdef TM1637_PINS
  TM1637_Model_init();
#endif

#ifdef CCS811
  CCS811Model_init();
#endif

#ifdef BH1750_ADDR
  BH1750Model_init();
#endif

#ifdef VL53L0X_
  VL53L0X_init();
#endif

#ifdef BME_280
  Bme280Model_init();
#endif

#ifdef BMP_180
  Bmp180Model_init();
#endif

#ifdef AIR_TH_MODE
  AIR_TH_Model_init();
#endif

#ifdef ENS160_ADDR
  ENS160_Model_init();
#endif

#ifdef GP2Y10_PINS_ANALOG
  GP2Y10_Model_init();
#endif

#ifdef DHT_PIN
  DHTModel_init();
#endif

#ifdef ONE_WIRE_PORT
  oneWireModel_init();
#endif

#ifdef RC433_PINS
  RC433Model_init();
#endif

#ifdef RDM6300_
  RDM6300Model_init();
#endif

#ifdef radio
  RADIO_init();
#endif

#ifdef ADS1115_ADDR
  ADS1115_init();
#endif

#ifdef MCP4017_INIT
  MCP4017_init();
#endif

#ifdef DIMER_ZC
  DIMER_Model_init();
#endif

#if defined(GPIO_EXP) || defined(DIDGI_PINS)
  GPIO_EXP_Model_init();
#endif

#ifdef INA3221_ADDR
  INA3221Model_init();
#endif

#ifdef JBD_BMS
  JBD_BMSModel_init();
#endif

#ifdef PCA9685_ADDR
  PCA9685Model_init();
#endif

#ifdef PID_NAME
  PIDModel_init();
#endif

#ifdef MODES_NAME
  MODES_init();
#endif

#ifdef PROGRESS_BAR_NAME
  Progressbar_Model_init();
#endif

#ifdef RESENDER
  ReSender_Model_init();
#endif

#ifdef CRONE_NAME
  CRONE_Model_init();
#endif

#ifdef LOGS
  LOGSModel_init();
#endif

#ifdef TERMOSTAT_NAME
  TERMOSTATModel_init();
#endif

#ifdef TIME_C
  TIME_Model_init();
#endif

#ifdef ROLLER_BLINDS
  ROLLER_BLINDS_init();
#endif

#ifdef BUTTON_CTRL
  BUTTON_Model_init();
#endif

#ifdef BUTTON_LONG
  BUTTON_LONG_Model_init();
#endif

#ifdef JSON_PARSER
  JSON_PARSER_Model_init();
#endif

#ifdef FPM_CONTROL
  FPM_Model_init();
#endif

#ifdef MOTOR_STEP
  MotorStep_Model_init();
#endif

#ifdef TAC11xx_SERIAL
  TAC11xx_Model_init();
#endif

#ifdef KWS306L_SERIAL
  KWS306L_Model_init();
#endif
#ifdef MY_485
  MY_485_Model_init();
#endif
#ifdef MY_HOME_LINK
  MY_HOME_LINK_Model_init();
#endif
}
/*
void printFiles() {
  Dir dir = FileFS.openDir("");
  while (dir.next()) {
    Serial.print(dir.fileName());
    Serial.print(" - ");
    Serial.println(formatBytes(dir.fileSize()));
  }
}*/

void setup()
{
  Serial.begin(UART_SPEAD);
#ifndef ETHERNET_ONLY
  WiFi.mode(WIFI_OFF);
#endif
  delay(20);

// ESP.wdtDisable();
#if defined(I2C_SDA_PIN) && defined(I2C_SCL_PIN)
  Wire.begin(I2C_SDA_PIN, I2C_SCL_PIN);
#elif defined(SDA) && defined(SCL)
  Wire.begin(SDA, SCL);
#else
  Wire.begin();
#endif

  to_debug();
  to_debug();

  to_debug(3, "firmware name", FR_NAME);
  to_debug(3, "firmware version", VERSION);
  to_debug(3, "Compile count", __COUNTER__);
  to_debug(3, "Compile date", __DATE__);
  to_debug(3, "Compile TIMESTAMP", __TIMESTAMP__);
  to_debug(3, "Chip id", getChipId());
  to_debug(3, "Chip size", getFlashSize());
  to_debug(3, "Chip Speed", ESP.getFlashChipSpeed());
  to_debug(3, "Chip mode", ESP.getFlashChipMode());
  to_debug(3, "Chip revision", getChipRevision());
#ifdef ESP8266
  to_debug(3, "Reset info", ESP.getResetInfo());
  to_debug(3, "SDK version", system_get_sdk_version());
#endif
#ifdef ESP32
  to_debug(3, "Chip cores", ESP.getChipCores());
  to_debug(3, "Sketch Size", ESP.getSketchSize());
  to_debug(3, "SDK version", esp_get_idf_version());
#endif

  // to_debug();
  // listNetworks();

  to_debug(3, "Mounting FS...");
  to_debug(3, "FS type", FS_Name);
  if (!FileFS.begin())
  {
    to_debug(3, "Failed to mount file system");
  }
  else
  {
#ifdef ESP8266
    FSInfo fs_info;
    FileFS.info(fs_info);
    to_debug(3, "FS size total", formatBytes(fs_info.totalBytes));
    to_debug(3, "FS size used ", formatBytes(fs_info.usedBytes));
    to_debug(3, "FS max path length ", fs_info.maxPathLength);
#endif
  }

  if (!loadConfig())
  {
    defaultConfig();
    debug_mode = true;
    // saveConfig();
  };
#ifndef ETHERNET_ONLY
  set_host(config.hostname);
#endif
  to_debug(3, "Hostname ", config.hostname);

  init_global();

#ifndef NOT_DEVISE_ON_DEBUG
  start_s = true;
#else
  start_s = !debug_mode;
#endif
  if (start_s)
  {
    // timerLoop.start();

#ifdef NARODMON_CLIENT
    timerNarodmon.start();
#endif

    initModel();
    to_debug(3, "start addr arhive");
    startInitAddrArhive();

    to_debug(3, "start first loop");
    loopModel(_firstModel);
    to_debug(3, "model init finish");
  }

#ifdef wifi_ota
  OTA_init();
#endif

#ifdef TWO_CORE
  to_debug(3, "multi core init start");
  xTaskCreatePinnedToCore(
      loopCore0,   // Имя функции для задачи
      "loopCore0", // Имя задачи (строка)
      40000,       // Размер стека под задачу в word(1 word = 2bytes)
      NULL,        // Входящий параметр задачи (может быть NULL)
      1,           // Приоритет задачи (0 самый маленький)
      NULL,        // Описатель задачи (может быть NULL)
      0);          // Идентификатор ядра, на котором будет выполняться задача (0 или 1)

  xTaskCreatePinnedToCore(
      loopCore1,   // Имя функции для задачи
      "loopCore1", // Имя задачи (строка)
      40000,       // Размер стека под задачу в word(1 word = 2bytes)
      NULL,        // Входящий параметр задачи (может быть NULL)
      0,           // Приоритет задачи (0 самый маленький)
      NULL,        // Описатель задачи (может быть NULL)
      1);          // Идентификатор ядра, на котором будет выполняться задача (0 или 1)
#else

#endif

#ifdef ETHERNET_ONLY
  networkManager_init();
#else
  if (debug_mode)
  {
    wifiMulti.set_mode(WIFI_AP);
// printFiles();
#ifdef NOT_DEVISE_ON_DEBUG
    return;
#endif
  }
  else
  {
    // Initialize network connections based on priority
    networkManager_init();
  }
#endif

  server_init();
  to_debug(3, "server start");

#ifdef Multicast
  mDNS_init();
#endif

#ifdef NetBios
  NetBios_init();
#endif

#ifdef LLMNR
  LLMNR_init();
#endif

#ifdef SSDP_MODE
  server.on("/description.xml", HTTP_GET, [&]()
            { SSDP.schema(server.client()); });

  SSDP.setSchemaURL("description.xml");
  SSDP.setHTTPPort(80);
  // SSDP.setName("Philips hue clone");
  // SSDP.setSerialNumber("001788102201");
  SSDP.setURL("/");
  SSDP.setModelName(FR_NAME);
  // SSDP.setModelNumber("929000226503");
  // SSDP.setModelURL("http://www.meethue.com");
  // SSDP.setManufacturer("Royal Philips Electronics");
  // SSDP.setManufacturerURL("http://www.philips.com");
  char str1[30] = "upnp:";
  strcat(str1, FR_NAME);
  SSDP.setDeviceType(str1);
#ifndef ETHERNET_ONLY
  SSDP.begin();
#endif
#endif
  to_debug(3, "setup finish");
  to_debug(3);
}

void loopDo()
{
  loopModel(_firstModel);

  longInterval++;
  if (longInterval > 100)
  {
#ifdef ETHERNET_ONLY
    config.rssi = -100;
#else
    if (wifiIsConnected)
    {
      config.rssi = (String)WiFi.RSSI();
    }
    else
    {
      config.rssi = -100;
    }
#endif
    pub_value("lrssi", config.rssi);
    longInterval = 0;
  }

  if (start_init)
  {
    start_init = start_init - 1;
  }
  renderModel(_firstModel);
}

void sensorDo()
{
  sensorModel(_lastSensor);
}

#ifdef MQTT_CLIENT
void loopMQTT()
{
  bool was_connected = mqtt_connect;
  mqtt.loop();
  mqtt_connect = mqtt.connected();

  if (!mqtt_connect)
  {
    if (was_connected)
    {
      mqtt_last_connect_attempt = 0;
      mqtt_reconnect_interval = MQTT_RECONNECT_INTERVAL_MS;
    }
    if (mqtt_last_connect_attempt == 0 ||
        millis() - mqtt_last_connect_attempt >= mqtt_reconnect_interval)
    {
      bool is_retry = mqtt_last_connect_attempt != 0;
      mqtt_init();
      if (!mqtt_connect && is_retry)
      {
        mqtt_reconnect_interval = min(mqtt_reconnect_interval * 2UL,
                                      MQTT_RECONNECT_MAX_INTERVAL_MS);
      }
    }
  }
  else
  {
    if (subsribe == 0)
    {
      mqtt_subscribe();
    }
  }
}
#endif

void loopProcessing()
{
  if (!start_s)
    return;

  t_sec = millis() / (1000 / T_PERIOD);
  local_pub_reset();

  if (t_sec != last_sec)
  {
    last_sec = t_sec;
    loopDo();
    sensorDo();
  }
  else
  {
    pub_value_t_send();
  }

  loopModelFast(_firstModel);

  server.handleClient();
  webSocket.loop();
}

void loopMain()
{
  if (start_s and last_sec2 != t_sec)
  {
    last_sec2 = t_sec;
    loopSecondModel(_firstModel);
  }

  // Check network connection based on priority
  // networkManager_run() is called cyclically in loop() and updates networkManager_connected
  if (!networkManager_connected)
  {
    return;
  }
  if (start_s)
  {
#ifdef MQTT_CLIENT
    // MQTT works with any network (WiFi or Ethernet)
    if (networkManager_connected)
    {
      loopMQTT();
    }
#endif

#ifdef NARODMON_CLIENT
    timerNarodmon.update();
#endif

#ifdef Multicast
    mDNS_update();
#endif
  }

#ifdef DELAY_SEND
  delaySendLoopStart();
#endif
  // webSocket.loop();
  // server.handleClient();

#ifdef wifi_ota
  OTA_loop();
#endif
}

void loop()
{
  // Run network manager cyclically regardless of core count
  networkManager_run();

#if defined(SSDP_MODE) && defined(ETHERNET_ONLY)
  if (!networkManager_connected)
  {
    if (ssdp_started)
    {
      SSDP.end();
      ssdp_started = false;
    }
  }
  else if (!ssdp_started &&
           (ssdp_last_attempt == 0 || millis() - ssdp_last_attempt >= 5000))
  {
    ssdp_last_attempt = millis();
    ssdp_started = SSDP.begin();
  }
#endif
  
#ifdef TWO_CORE
  // vTaskDelete(NULL); // отключает loop
  delay(100);
#else
  if (start_s)
  {
    loopProcessing();
  }
  loopMain();
#endif
}
