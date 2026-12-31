// #include <Arduino.h> //Увеличивает объем памяти на 12% для esp12 и замедляет скорость работы
#include "base/define.h"
#include "base/init.h"
#include "base/boot_stage.h"

#ifdef ENABLE_BOOT_RECOVERY
#if !defined(ESP32) || !defined(ENABLE_BOOT_STAGE) || !defined(ETHERNET_ONLY) || !defined(TWO_CORE)
#error "Boot recovery requires the ESP32 Ethernet panel with boot stages and task supervisor"
#endif
// Сохраняем адрес RTC счётчиков. Проверять размещение по ELF.
#include "base/boot_recovery.h"
#endif

#include <ArduinoJson.h> //https://github.com/bblanchon/ArduinoJson
#include <SPI.h>
#include <utility>

#include <WebSocketsServer.h>

#include "Ticker.h"

#include "../config.h"
#if defined(ESP8266) && !defined(SYSTEM_STATUS)
#define SYSTEM_STATUS
#endif
#include "base/debug_scope.h"
#include "base/pre.h"

#include "base/base_module_pre.h"
#include "base/global.h"
#include "base/convert.h"
#include "base/config.h"
#include "base/helpers.h"
#if defined(ESP32) && defined(TWO_CORE)
#include <lwip/sockets.h>
#include <esp_heap_caps.h>
#include <new>

class DeviceWebSocketsServer : public WebSocketsServer {
public:
  using WebSocketsServer::WebSocketsServer;

  __attribute__((noinline)) void loop() {
    if (!_runnning)
      return;

    WEBSOCKETS_YIELD();
    if (_server->hasClient()) {
      auto *tcp = new (std::nothrow) WEBSOCKETS_NETWORK_CLASS(_server->accept());
      if (tcp) {
        auto *client = handleNewClient(tcp);
        if (client) {
          // A reused slot must not inherit an old queued frame.
          pendingBroadcast &= ~clientBit(client->num);
          queuedSkip[client->num] = 0;
          auto &upgrade = upgrades[client->num];
          clearUpgrade(upgrade);
          upgrade.started = millis();
          // WebSockets 2.7.3 can reuse an authorization header from a prior TCP client.
          client->base64Authorization = "";
        }
      }
    }

    size_t budget = 4096;
    for (auto &client : _clients) {
      if (clientIsConnected(&client)) {
        if (client.status == WSC_HEADER) {
          readUpgrade(&client, budget);
        } else if (client.tcp->available() > 0) {
          if (client.status == WSC_CONNECTED)
            handleWebsocket(&client);
          else
            WebSockets::clientDisconnect(&client, 1002);
        }
        if (client.tcp && client.status != WSC_NOT_CONNECTED) {
          handleHBPing(&client);
          if (client.tcp && client.status != WSC_NOT_CONNECTED)
            handleHBTimeout(&client);
        }
      }
      auto &upgrade = upgrades[client.num];
      if (client.status != WSC_HEADER && (upgrade.received || upgrade.started))
        clearUpgrade(upgrade);
      WEBSOCKETS_YIELD();
    }
  }

  bool broadcastReady() {
    const uint32_t now = millis();
    if (broadcastBackoff && now - broadcastRetryMs < 100UL)
      return false;
    broadcastBackoff = false;
    const uint32_t caps = MALLOC_CAP_INTERNAL | MALLOC_CAP_DMA;
    const size_t free_bytes = heap_caps_get_free_size(caps);
    const size_t largest = heap_caps_get_largest_free_block(caps);
    broadcastLowHeap = broadcastLowHeap ? free_bytes < 24000 || largest < 12000
                                       : free_bytes < 16000 || largest < 8000;
    if (broadcastLowHeap) {
      broadcastBackoff = true;
      broadcastRetryMs = now;
    }
    return !broadcastLowHeap;
  }

  bool sendQueuedBroadcast(char *frame, size_t length, uint8_t attempt, uint8_t maxAttempts) {
    if (attempt == 0)
      pendingBroadcast = allBroadcastClients;
    sendBroadcast(frame, length, pendingBroadcast, attempt + 1 >= maxAttempts, attempt == 0);
    return pendingBroadcast == 0;
  }

  void beginInitialSnapshot(uint8_t num, uint16_t queued) {
    // Keep the pending FIFO for existing peers, not for the joining client.
    pendingBroadcast &= ~clientBit(num);
    queuedSkip[num] = queued;
    batchingSnapshot = true;
  }

  bool endInitialSnapshot(bool complete) {
    batchingSnapshot = false;
    const bool sent = complete && flushSnapshot();
    snapshotSize = 0;
    snapshotClient = nullptr;
    return sent;
  }

protected:
  size_t write(WSclient_t *client, uint8_t *out, size_t size) override {
    if (!client || !client->tcp || !out || size == 0)
      return 0;
    if (!batchingSnapshot)
      return writeToSocket(client, out, size);

    if (!snapshotClient)
      client->tcp->setNoDelay(true);

    // Consecutive WebSocket frames can share a single TCP write.
    if (snapshotSize + size > sizeof(snapshotBuffer) && !flushSnapshot())
      return 0;
    if (size > sizeof(snapshotBuffer))
      return writeToSocket(client, out, size);
    snapshotClient = client;
    memcpy(snapshotBuffer + snapshotSize, out, size);
    snapshotSize += size;
    return size;
  }

private:
  struct Upgrade {
    String line;
    uint32_t started = 0;
    uint16_t received = 0;
  };
  Upgrade upgrades[WEBSOCKETS_SERVER_CLIENT_MAX];

  void clearUpgrade(Upgrade &upgrade) {
    upgrade.line = static_cast<const char *>(nullptr);
    upgrade.started = 0;
    upgrade.received = 0;
  }

  __attribute__((noinline)) void readUpgrade(WSclient_t *client, size_t &budget) {
    auto &upgrade = upgrades[client->num];
    constexpr uint32_t timeoutMs = 5000;
    constexpr uint16_t maxHeader = 4096;
    constexpr size_t maxLine = 1024;
    constexpr size_t maxRead = 1024;
    if (millis() - upgrade.started >= timeoutMs) {
      clientDisconnect(client);
      return;
    }

    // Read only bytes that are ready. Keep a partial line for the next loop.
    int available = client->tcp->available();
    if (available > static_cast<int>(maxRead))
      available = maxRead;
    if (available > static_cast<int>(budget))
      available = budget;
    while (available-- > 0 && client->status == WSC_HEADER) {
      const int value = client->tcp->read();
      if (value < 0)
        break;
      --budget;
      ++upgrade.received;
      if (millis() - upgrade.started >= timeoutMs) {
        clientDisconnect(client);
        return;
      }
      if (value == '\n') {
        handleHeader(client, &upgrade.line);
        if (client->status != WSC_HEADER)
          return;
        upgrade.line = "";
      } else if (upgrade.line.length() >= maxLine || !upgrade.line.concat(static_cast<char>(value))) {
        clientDisconnect(client);
        return;
      }
      if (upgrade.received >= maxHeader) {
        clientDisconnect(client);
        return;
      }
    }
  }

  static_assert(WEBSOCKETS_SERVER_CLIENT_MAX <= 8, "Broadcast client mask");
  static constexpr uint8_t allBroadcastClients = (1U << WEBSOCKETS_SERVER_CLIENT_MAX) - 1U;
  uint8_t pendingBroadcast = 0;
  uint16_t queuedSkip[WEBSOCKETS_SERVER_CLIENT_MAX] = {};

  static uint8_t clientBit(uint8_t num) {
    return 1U << num;
  }

  bool sendBroadcast(char *frame, size_t length, uint8_t &pending, bool lastAttempt, bool first = false) {
    sendingBroadcast = true;
    bool sent = true;
    for (auto &client : _clients) {
      const uint8_t bit = clientBit(client.num);
      if (first && queuedSkip[client.num]) {
        --queuedSkip[client.num];
        pending &= ~bit;
        continue;
      }
      if (!(pending & bit))
        continue;
      if (!clientIsConnected(&client) || client.status != WSC_CONNECTED) {
        pending &= ~bit;
      } else {
        broadcastWriteFailed = false;
        if (sendFrame(&client, WSop_text, reinterpret_cast<uint8_t *>(frame), length, true, true)) {
          pending &= ~bit;
        } else {
          sent = false;
          if (lastAttempt || broadcastWriteFailed) {
            pending &= ~bit;
            // Do not try to write a close frame to a failed or full socket.
            clientDisconnect(&client);
          }
        }
      }
      WEBSOCKETS_YIELD();
    }
    sendingBroadcast = false;
    if (!sent) {
      broadcastBackoff = true;
      broadcastRetryMs = millis();
    }
    return sent;
  }

  bool batchingSnapshot = false;
  bool sendingBroadcast = false;
  bool broadcastWriteFailed = false;
  bool broadcastBackoff = false;
  bool broadcastLowHeap = false;
  uint32_t broadcastRetryMs = 0;
  WSclient_t *snapshotClient = nullptr;
  uint8_t snapshotBuffer[1024];
  size_t snapshotSize = 0;

  bool flushSnapshot() {
    if (snapshotSize == 0)
      return true;
    const size_t size = snapshotSize;
    snapshotSize = 0;
    return writeToSocket(snapshotClient, snapshotBuffer, size) == size;
  }

  size_t writeToSocket(WSclient_t *client, const uint8_t *out, size_t size) {
    const int fd = client->tcp->fd();
    if (fd < 0) {
      if (sendingBroadcast)
        broadcastWriteFailed = true;
      return 0;
    }

    // Bound retries while lwIP drains its send buffer.
    constexpr uint32_t writeTimeoutMs = 500;
    const uint32_t started = millis();
    size_t written = 0;
    int socketError = 0;
    do {
      const ssize_t sent = lwip_send(fd, out + written, size - written, MSG_DONTWAIT);
      if (sent > 0) {
        written += static_cast<size_t>(sent);
        if (written == size)
          return written;
      } else {
        socketError = sent < 0 ? errno : 0;
        const bool retryable = socketError == EAGAIN || socketError == EWOULDBLOCK ||
                               socketError == ENOBUFS || socketError == ENOMEM;
        if (!retryable)
          break;
        // The caller supplied one complete frame. If no bytes reached TCP,
        // it can retry the frame in the next iteration without breaking it.
        if (sendingBroadcast && written == 0)
          return 0;
      }
      delay(1);
    } while (static_cast<uint32_t>(millis() - started) < writeTimeoutMs);

    // A partial frame cannot be retried by the server.
    Serial.printf("WebSocket write failed: errno=%d sent=%u/%u\n",
                  socketError, static_cast<unsigned>(written), static_cast<unsigned>(size));
    lwip_shutdown(fd, SHUT_RDWR);
    if (sendingBroadcast)
      broadcastWriteFailed = true;
    return 0;
  }
};
#else
using DeviceWebSocketsServer = WebSocketsServer;
#endif
extern DeviceWebSocketsServer webSocket;
void queueSocketBroadcast(const String &message);
void webSocketEvent(uint8_t, WStype_t, uint8_t*, size_t);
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

// Arduino-ESP32 Core 2.x pulls ETH.h from ESP32SSDP and ETH.h defines
// ETH_PHY_TYPE by default. Do not let that library default turn a WiFi-only
// device into an Ethernet profile in the configuration and network manager.
#if defined(ESP32) && !defined(ETHERNET_ONLY) && !defined(NETWORK_WIFI_AND_ETHERNET)
#ifdef ETH_PHY_TYPE
#undef ETH_PHY_TYPE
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
#include "base/local_tasks.h"
#include "base/entity_registry.h"
#if defined(HA_DISCOVERY) && defined(MQTT_CLIENT)
#include "module/ha_discovery.h"
#endif
// #include "module/test.h"

#ifdef WATCH_DOG
#include "module/watch_dog.h"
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

#if defined(ESP32) && defined(INTERNAL_SENSORS)
#include "module/internal_sensors.h"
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

#ifdef ADS1115_ADDR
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

#ifdef SYSTEM_STATUS
#include "module/system_status.h"
#endif

#ifdef FLOOR_HEATING
#include "module/floor_heating.h"
#endif

#ifdef OPENTHERM
#include "module/opentherm.h"
#endif

#ifdef BOILER_CTRL
#include "module/boiler_ctrl.h"
#endif

#ifdef MQTT_CLIENT
void loopMQTT();
#endif

boolean start_s;
byte longInterval;
void loopProcessing();
void loopMain();

#if defined(ESP32) && defined(TWO_CORE)
TaskHandle_t loop_core0_handle = NULL;
TaskHandle_t loop_core1_handle = NULL;
#endif

#if defined(ESP32) && defined(SYSTEM_SUPERVISOR)
#include <esp_system.h>
#include <esp_task_wdt.h>
#ifndef SYSTEM_SUPERVISOR_TIMEOUT_MS
#define SYSTEM_SUPERVISOR_TIMEOUT_MS 60000UL
#endif
#ifndef SYSTEM_SUPERVISOR_BOOT_GRACE_MS
#define SYSTEM_SUPERVISOR_BOOT_GRACE_MS 120000UL
#endif
static uint32_t supervisor_loop_processing_seen;
static uint32_t supervisor_loop_main_seen;

void supervisorMarkProcessing()
{
  __atomic_store_n(&supervisor_loop_processing_seen, millis(), __ATOMIC_RELAXED);
}

void supervisorMarkMain()
{
  __atomic_store_n(&supervisor_loop_main_seen, millis(), __ATOMIC_RELAXED);
}

bool supervisorInit()
{
  supervisorMarkProcessing();
  supervisorMarkMain();
  esp_err_t task_status = esp_task_wdt_status(NULL);
#if ESP_IDF_VERSION_MAJOR >= 5
  esp_task_wdt_config_t wdt_config = {
      .timeout_ms = SYSTEM_SUPERVISOR_TIMEOUT_MS,
      .idle_core_mask = 0,
      .trigger_panic = true,
  };
  if (task_status == ESP_ERR_INVALID_STATE) {
    task_status = esp_task_wdt_init(&wdt_config);
  } else {
    // Keep the idle tasks selected by Arduino's SDK configuration.
#if CONFIG_ESP_TASK_WDT_CHECK_IDLE_TASK_CPU0
    wdt_config.idle_core_mask |= 1U << 0;
#endif
#if CONFIG_ESP_TASK_WDT_CHECK_IDLE_TASK_CPU1
    wdt_config.idle_core_mask |= 1U << 1;
#endif
    task_status = esp_task_wdt_reconfigure(&wdt_config);
  }
#else
  if (task_status == ESP_ERR_INVALID_STATE)
    task_status = esp_task_wdt_init(SYSTEM_SUPERVISOR_TIMEOUT_MS / 1000, true);
  else if (task_status == ESP_ERR_NOT_FOUND)
    task_status = ESP_OK;
#endif
  if (task_status != ESP_OK) {
    to_debug(1, "SYSTEM_SUPERVISOR init failed", String((int)task_status));
    return false;
  }
  task_status = esp_task_wdt_status(NULL);
  if (task_status == ESP_ERR_NOT_FOUND)
    task_status = esp_task_wdt_add(NULL);
  if (task_status != ESP_OK) {
    to_debug(1, "SYSTEM_SUPERVISOR task registration failed", String((int)task_status));
    return false;
  }
  to_debug(2, "ESP reset reason", String((int)esp_reset_reason()));
  return true;
}

bool supervisorRegisterTask(TaskHandle_t handle)
{
  return handle && esp_task_wdt_add(handle) == ESP_OK;
}

void supervisorFeedTask()
{
  esp_task_wdt_reset();
}

void supervisorCheck()
{
#ifdef wifi_ota
  if (ota_update_in_progress) {
    supervisorMarkProcessing();
    supervisorMarkMain();
    return;
  }
#endif
  static bool bootGrace = true;
  if (bootGrace && millis() >= SYSTEM_SUPERVISOR_BOOT_GRACE_MS)
    bootGrace = false;
  if (!start_s || bootGrace) {
    supervisorMarkProcessing();
    supervisorMarkMain();
    return;
  }
  // Другое ядро может обновить метку между чтениями. Время берём последним.
  const uint32_t processing = __atomic_load_n(&supervisor_loop_processing_seen, __ATOMIC_RELAXED);
  const uint32_t mainLoop = __atomic_load_n(&supervisor_loop_main_seen, __ATOMIC_RELAXED);
  const uint32_t now = millis();
  if (now - processing > SYSTEM_SUPERVISOR_TIMEOUT_MS ||
      now - mainLoop > SYSTEM_SUPERVISOR_TIMEOUT_MS) {
    to_debug(1, "SYSTEM_SUPERVISOR restart");
    delay(100);
#ifdef ENABLE_BOOT_RECOVERY
    recoverySupervisorReset();
#endif
    ESP.restart();
  }
}
#else
void supervisorMarkProcessing() {}
void supervisorMarkMain() {}
bool supervisorInit() { return true; }
bool supervisorRegisterTask(void *) { return true; }
void supervisorFeedTask() {}
void supervisorCheck() {}
#endif

#ifdef ENABLE_BOOT_RECOVERY
#ifndef SYSTEM_SUPERVISOR
#error "Boot recovery requires the task supervisor"
#endif
#include "base/recovery_panel.h"
#endif

static void startupFailed(const char *operation)
{
  Serial.println(operation);
#ifdef ENABLE_BOOT_RECOVERY
  recoverySupervisorReset();
#endif
  ESP.restart();
}

#ifdef TWO_CORE
static bool loopTasksReady;

void loopCore0(void *parameter)
{
  while (!__atomic_load_n(&loopTasksReady, __ATOMIC_ACQUIRE)) vTaskDelay(1);
  for (;;)
  {
    loopProcessing();
    supervisorMarkProcessing();
#ifdef ENABLE_BOOT_RECOVERY
    __atomic_store_n(&recoveryProcessing, millis(), __ATOMIC_RELAXED);
#endif
    supervisorFeedTask();
    delay(10);
  }
}
void loopCore1(void *parameter)
{
  while (!__atomic_load_n(&loopTasksReady, __ATOMIC_ACQUIRE)) vTaskDelay(1);
  for (;;)
  {
    loopMain();
    supervisorMarkMain();
#ifdef ENABLE_BOOT_RECOVERY
    __atomic_store_n(&recoveryMain, millis(), __ATOMIC_RELAXED);
#endif
    supervisorFeedTask();
    delay(10);
  }
}
#endif

void initModel()
{
#if defined(HA_DISCOVERY) && defined(MQTT_CLIENT)
  HA_Discovery_Model_init();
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

#if defined(ESP32) && defined(INTERNAL_SENSORS)
  InternalSensorsModel_init();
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

#ifdef ADS1115_ADDR
  ADS1115_init();
#endif

#ifdef MCP4017_INIT
  MCP4017_init();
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

#ifdef FLOOR_HEATING
  FLOOR_HEATING_Model_init();
#endif

#ifdef OPENTHERM
  OpenThermModel_init();
#endif

#ifdef BOILER_CTRL
  BOILER_CTRL_Model_init();
#endif

#ifdef SYSTEM_STATUS
  SYSTEM_STATUS_Model_init();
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

#if defined(ESP32) && defined(HEAP_FAILURE_DIAGNOSTICS)
struct HeapFailureRecord {
  uint32_t count;
  uint32_t largestRequest;
  uint32_t capabilities;
};

constexpr uint32_t heapFailureMagic = 0x48454150;
RTC_NOINIT_ATTR uint32_t heapFailureMarker;
RTC_NOINIT_ATTR volatile HeapFailureRecord heapFailures[2];

void recordHeapFailure(size_t size, uint32_t caps, const char *) {
  volatile HeapFailureRecord &record = heapFailures[xPortGetCoreID()];
  if (size > record.largestRequest) {
    record.largestRequest = size;
    record.capabilities = caps;
  }
  record.count = record.count + 1;
}

void reportHeapFailurePhase(const char* phase) {
  static uint32_t previous = 0;
  const uint32_t count = heapFailures[0].count;
  if (count == previous)
    return;
  const uint32_t caps = MALLOC_CAP_INTERNAL | MALLOC_CAP_DMA;
  char report[150];
  snprintf(report, sizeof(report),
           "Heap failure ms=%lu phase=%s count=+%lu max_request=%lu dma=%u min=%u",
           (unsigned long)millis(), phase, (unsigned long)(count - previous),
           (unsigned long)heapFailures[0].largestRequest,
           (unsigned)heap_caps_get_free_size(caps),
           (unsigned)heap_caps_get_minimum_free_size(caps));
  previous = count;
  Serial.println(report);
}

void reportHeapDiagnostics() {
  static uint32_t last_report_ms = 0;
  const uint32_t now_ms = millis();
  if (now_ms - last_report_ms < 30000UL)
    return;
  last_report_ms = now_ms;
  const uint32_t caps = MALLOC_CAP_INTERNAL | MALLOC_CAP_DMA;
  char report[145];
  snprintf(report, sizeof(report), "Heap ms=%lu dma=%u min=%u largest=%u failures=%lu/%lu",
           (unsigned long)now_ms, (unsigned)heap_caps_get_free_size(caps),
           (unsigned)heap_caps_get_minimum_free_size(caps),
           (unsigned)heap_caps_get_largest_free_block(caps),
           (unsigned long)heapFailures[0].count, (unsigned long)heapFailures[1].count);
  Serial.println(report);
}

void initHeapFailureDiagnostics() {
  // Initialize the UART VFS lock before the Ethernet driver needs to log.
  fputs("Heap diagnostics ready\n", stderr);
  fflush(stderr);
  for (unsigned core = 0; core < 2; ++core) {
    volatile HeapFailureRecord &record = heapFailures[core];
    if (heapFailureMarker == heapFailureMagic && record.count) {
      Serial.printf("Heap failures before reset: core=%u count=%lu largest=%lu caps=0x%lx\n",
                    core, static_cast<unsigned long>(record.count),
                    static_cast<unsigned long>(record.largestRequest),
                    static_cast<unsigned long>(record.capabilities));
    }
    record.count = 0;
    record.largestRequest = 0;
    record.capabilities = 0;
  }
  heapFailureMarker = heapFailureMagic;
  heap_caps_register_failed_alloc_callback(recordHeapFailure);
}
#endif

void setup()
{
#if defined(ESP32) && defined(ENABLE_BOOT_STAGE)
  bootStageInit();
#endif
#ifdef ENABLE_BOOT_RECOVERY
  recoveryActive = recoveryInit();
#endif
  bootStageMark(BOOT_UART);
  Serial.begin(UART_SPEAD);
#ifdef ENABLE_BOOT_RECOVERY
  if (recoveryActive) {
    recoveryBegin();
    return;
  }
#endif
#if defined(ESP32) && defined(ENABLE_BOOT_STAGE)
  // До инициализации сети не ставим сообщение в очередь WebSocket.
  if (3 > debug_lavel) {
    Serial.print("Previous boot stage    ");
    Serial.println(previousBootStage);
  }
#endif
#if defined(ESP32) && defined(HEAP_FAILURE_DIAGNOSTICS)
  initHeapFailureDiagnostics();
#endif
#ifndef ETHERNET_ONLY
  WiFi.mode(WIFI_OFF);
#endif
  delay(20);

// ESP.wdtDisable();
  bootStageMark(BOOT_I2C);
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

  bootStageMark(BOOT_FS);
  to_debug(3, "Mounting FS...");
  to_debug(3, "FS type", FS_Name);
  if (!FileFS.begin())
  {
    to_debug(3, "Failed to mount file system");
  }
  else
  {
#ifdef MY_HOME_RESOURCE_PROFILE
    resourceRecover();
#endif
#ifdef ESP8266
    FSInfo fs_info;
    FileFS.info(fs_info);
    to_debug(3, "FS size total", formatBytes(fs_info.totalBytes));
    to_debug(3, "FS size used ", formatBytes(fs_info.usedBytes));
    to_debug(3, "FS max path length ", fs_info.maxPathLength);
#endif
  }

#ifdef PANEL_SIGNAL_MIGRATION
  {
    SignalStore::panelAliases = false;
    DynamicJsonDocument rules(10000);
    SignalStore::panelAliases = loadJsonFile("/config/rewriter-0.json", rules) &&
                               SignalStore::panelLayout(rules.as<JsonVariantConst>());
    SignalStore::panelChannel2 = rules.is<JsonArray>() ? rules.size() == 3 : rules["configs"].size() == 3;
  }
#endif
  bootStageMark(BOOT_CONFIG);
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

#if defined(ESP8266) && defined(WIFI_DIRECT_CONNECT)
  if (!debug_mode && wifi_cnt && config.network_priority != NETWORK_PRIORITY_ETH_ONLY)
  {
    wifiMulti.set_mode(WIFI_STA);
    wifiMulti.startDirectConnect();
    // Let the radio associate before initializing the display and sensors.
    unsigned long wifiStart = millis();
    while (WiFi.status() != WL_CONNECTED && millis() - wifiStart < 8000)
      delay(20);
  }
#endif

  bootStageMark(BOOT_GLOBAL);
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

    bootStageMark(BOOT_MODELS);
    initModel();
    to_debug(3, "start addr arhive");
    startInitAddrArhive();

    bootStageMark(BOOT_FIRST_LOOP);
    to_debug(3, "start first loop");
    loopModel(_firstModel);
    to_debug(3, "model init finish");
  }

#ifdef wifi_ota
  bootStageMark(BOOT_OTA);
  OTA_init();
#endif

#ifdef SYSTEM_SUPERVISOR
  bootStageMark(BOOT_SUPERVISOR);
#endif
  if (!supervisorInit())
    return startupFailed("Supervisor init failed");

#ifdef TWO_CORE
#ifndef LOOP_CORE0_STACK_BYTES
#define LOOP_CORE0_STACK_BYTES 40000
#endif
#ifndef LOOP_CORE1_STACK_BYTES
#define LOOP_CORE1_STACK_BYTES 40000
#endif
  bootStageMark(BOOT_TASKS);
  to_debug(3, "multi core init start");
  if (xTaskCreatePinnedToCore(
      loopCore0,   // Имя функции для задачи
      "loopCore0", // Имя задачи (строка)
      LOOP_CORE0_STACK_BYTES, // Размер стека задачи в байтах (ESP32)
      NULL,        // Входящий параметр задачи (может быть NULL)
      1,           // Приоритет задачи (0 самый маленький)
      &loop_core0_handle, // Описатель задачи
      0) != pdPASS)
    return startupFailed("loopCore0 create failed");

  if (xTaskCreatePinnedToCore(
      loopCore1,   // Имя функции для задачи
      "loopCore1", // Имя задачи (строка)
      LOOP_CORE1_STACK_BYTES, // Размер стека задачи в байтах (ESP32)
      NULL,        // Входящий параметр задачи (может быть NULL)
      0,           // Приоритет задачи (0 самый маленький)
      &loop_core1_handle, // Описатель задачи
      1) != pdPASS)
    return startupFailed("loopCore1 create failed");
  if (!supervisorRegisterTask(loop_core0_handle))
    return startupFailed("loopCore0 WDT registration failed");
  if (!supervisorRegisterTask(loop_core1_handle))
    return startupFailed("loopCore1 WDT registration failed");
  __atomic_store_n(&loopTasksReady, true, __ATOMIC_RELEASE);
#endif

#if defined(SYSTEM_STATUS) && defined(ESP32)
  if (!storageInfoInit())
    to_debug(1, "storageInfo task create failed");
#endif

  bootStageMark(BOOT_NETWORK);
#ifdef ETHERNET_ONLY
  networkManager_init();
#else
  if (debug_mode)
  {
    wifiMulti.set_mode(WIFI_AP);
// printFiles();
#ifdef NOT_DEVISE_ON_DEBUG
    bootStageMark(BOOT_DEBUG_EXIT);
    return;
#endif
  }
  else
  {
    // Initialize network connections based on priority
    networkManager_init();
  }
#endif

  bootStageMark(BOOT_SERVER);
  server_init();
#ifdef MY_HOME_RESOURCE_PROFILE
  if (start_s) resourceFormsBooted();
#endif
  to_debug(3, "server start");

#if defined(Multicast) || defined(NetBios) || defined(LLMNR) || defined(SSDP_MODE)
  bootStageMark(BOOT_SERVICES);
#endif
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
            {
#ifdef ESP32
              if (httpGuardRequest()) return;
#endif
              SSDP.schema(server.client());
            });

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
  bootStageMark(BOOT_COMPLETE);
}

void loopDo()
{
  loopModel(_firstModel);

  longInterval++;
  if (longInterval > 100)
  {
#ifdef ETHERNET_ONLY
    // Wi-Fi is not present in ETH_ONLY mode. Do not publish a fake RSSI.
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
#if !defined(ETHERNET_ONLY) && !defined(NETWORK_ETHERNET_ONLY)
    pub_value("lrssi", config.rssi);
#endif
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
  mqttReceiveTopics();
  if (!config.mqtt_enabled || mqttReconnect)
  {
    mqttReconnect = false;
    if (mqtt_connect || mqtt.connected()) {
      mqtt.disconnect();
      mqttResetTopics();
    }
    mqtt_connect = false;
    mqtt_last_connect_attempt = 0;
    return;
  }
  bool was_connected = mqtt_connect;
  mqtt.loop();
  mqtt_connect = mqtt.connected();

  if (!mqtt_connect)
  {
    if (was_connected)
    {
      mqttResetTopics();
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
    mqtt_subscribe();
}
#endif

void loopProcessing()
{
  if (!start_s)
    return;
#ifdef SYSTEM_STATUS
  SystemLoopTimer timer(processing_us);
#ifdef SYSTEM_CPU_STATS
  sampleSystemCpu();
#endif
#endif

  t_sec = millis() / (1000 / T_PERIOD);
  local_pub_reset();

  if (t_sec != last_sec)
  {
    last_sec = t_sec;
    loopDo();
    sensorDo();
  }
#ifdef DELAY_SEND
  // Drain timers on the HTTP task even when each cycle exceeds the polling period.
  delaySendLoopStart();
  pub_value_t_send();
#else
  else
  {
    pub_value_t_send();
  }
#endif

#if defined(ENABLE_ADAPTIVE_METER_POLL) && defined(RS485_SHARED_BUS) && defined(KWS306L_SERIAL) && defined(TAC11xx_SERIAL)
  meterProbeSent = false;
#endif
  loopModelFast(_firstModel);
#if defined(ESP32) && defined(HEAP_FAILURE_DIAGNOSTICS)
  reportHeapFailurePhase("modules");
#endif
  server.handleClient();
#ifdef MQTT_CLIENT
  mqttRefreshTopics();
#endif
#if defined(ESP32) && defined(HEAP_FAILURE_DIAGNOSTICS)
  reportHeapFailurePhase("http");
#endif
  webSocket.loop();
#ifdef RESENDER_TRACE
  ruleTrace.expire();
#endif
#if defined(ESP32) && defined(HEAP_FAILURE_DIAGNOSTICS)
  reportHeapFailurePhase("ws_loop");
#endif
  loopSocketUptime();
  loopSocketBroadcast();
#if defined(ESP32) && defined(HEAP_FAILURE_DIAGNOSTICS)
  reportHeapFailurePhase("ws_send");
  reportHeapDiagnostics();
#endif
}

void loopMain()
{
#ifdef SYSTEM_STATUS
  SystemLoopTimer timer(main_us);
#endif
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

  // webSocket.loop();
  // server.handleClient();

#ifdef wifi_ota
  OTA_loop();
#endif
}

void loop()
{
#ifdef ENABLE_BOOT_RECOVERY
  if (recoveryActive) {
    recoveryLoop();
    if (recoveryWatchdog) supervisorFeedTask();
    return;
  }
#endif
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
  supervisorCheck();
  supervisorFeedTask();
#ifdef ENABLE_BOOT_RECOVERY
  if (start_s) recoveryCheck(millis());
#endif
  delay(100);
#else
  if (start_s)
  {
    loopProcessing();
    supervisorMarkProcessing();
  }
  loopMain();
  supervisorMarkMain();
  supervisorFeedTask();
#if defined(ESP8266) && defined(WIFI_DIRECT_CONNECT)
  delay(1);
#endif
#endif
}
