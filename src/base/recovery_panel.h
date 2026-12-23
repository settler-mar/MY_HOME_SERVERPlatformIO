#ifndef MY_HOME_RECOVERY_PANEL_H
#define MY_HOME_RECOVERY_PANEL_H

#include "boot_recovery.h"
#ifdef ENABLE_RECOVERY_OTA
#include "recovery_ota.h"
#endif

static bool recoveryActive;
static bool recoveryWatchdog, recoveryHttp;
static uint32_t recoveryProcessing, recoveryMain;

// Supervisor также обновляет свои метки во время отсрочки запуска.
static void recoveryCheck(uint32_t now) {
  static bool done, tracking;
  static uint32_t since, last;
  if (done) return;
  const uint32_t processing = __atomic_load_n(&recoveryProcessing, __ATOMIC_RELAXED);
  const uint32_t mainLoop = __atomic_load_n(&recoveryMain, __ATOMIC_RELAXED);
  const bool fresh = processing && mainLoop && int32_t(now - processing) <= 2000 &&
                     int32_t(now - mainLoop) <= 2000;
  if (!fresh || now - last > 2000) tracking = false;
  last = now;
  if (!fresh) return;
  if (!tracking) {
    since = now;
    tracking = true;
  } else if (now - since >= 60000) {
    recoveryStable();
    done = true;
  }
}

static void recoveryStatus() {
  Serial.printf("RECOVERY stage=%u reset=%u. Modules stopped. UART: RETRY\n",
                unsigned(recoveryStage), unsigned(recoveryReason));
}

static void recoveryStartHttp();

static void recoveryBegin() {
#ifdef MY_485_DE_PIN
  pinMode(MY_485_DE_PIN, OUTPUT);
  digitalWrite(MY_485_DE_PIN, LOW);
#endif
  recoveryStatus();
  // Не повторяем аварийный запуск сети. Настройки из LittleFS не читаем.
  if (recoveryStage == BOOT_NETWORK || recoveryStage == BOOT_SERVER)
    recoverySerialOnly = true;
  if (recoverySerialOnly) return;
  const bool initialized = supervisorInit();
  recoveryWatchdog = esp_task_wdt_status(NULL) == ESP_OK;
  if (!initialized || !recoveryWatchdog) {
    recoverySerialOnly = true;
    return;
  }
  config.eth_use_dhcp = true;
  ethernetMulti.init();
  if (ethernetMulti.ensureInitialized()) recoveryStartHttp();
}

static void recoveryStartHttp() {
  server.on("/", HTTP_GET, []() {
    char text[384];
    snprintf(text, sizeof(text),
             "Аварийный режим MY_HOME\nЭтап загрузки %u. Причина сброса ESP %u.\n"
             "Модули остановлены.\n"
#ifdef COUNTER_PINS
             "Учёт импульсов приостановлен.\n"
#endif
#ifdef ENABLE_RECOVERY_OTA
             "Обновление через recovery_ota.py.\n"
#endif
             "Для пробного запуска отправьте RETRY через UART.\n",
             unsigned(recoveryStage), unsigned(recoveryReason));
    server.sendHeader("Cache-Control", "no-store");
    server.send(200, "text/plain; charset=utf-8", text);
  });
#ifdef ENABLE_RECOVERY_OTA
  recoveryOtaInit();
#endif
  server.begin();
  recoveryHttp = true;
}

static bool recoveryCommand(char c) {
  static uint8_t pos;
  static const char command[] = "RETRY";
  if (c == '\r' || c == '\n') {
    const bool match = pos == sizeof(command) - 1;
    pos = 0;
    return match;
  }
  if (pos < sizeof(command) - 1 && c == command[pos]) ++pos;
  else pos = sizeof(command);
  return false;
}

static void recoveryLoop() {
  for (int i = 0; i < 32 && Serial.available(); ++i) {
    if (recoveryCommand(Serial.read())) {
      recoveryTrial();
      ESP.restart();
      return;
    }
  }
  static uint32_t last;
  if (millis() - last >= 10000) {
    last = millis();
    recoveryStatus();
    if (recoveryHttp) Serial.println(ETH.localIP());
    else if (!recoverySerialOnly) Serial.println("Ethernet init failed");
  }
  if (!recoverySerialOnly && !recoveryHttp && ethernetMulti.ensureInitialized())
    recoveryStartHttp();
  if (recoveryHttp) server.handleClient();
  delay(10);
}

#endif
