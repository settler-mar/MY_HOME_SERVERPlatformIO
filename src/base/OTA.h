#include <ArduinoOTA.h>

void supervisorMarkProcessing();
void supervisorMarkMain();
void supervisorFeedTask();

volatile bool ota_update_in_progress = false;
volatile uint32_t ota_update_last_progress = 0;

void OTA_init() {
  // строчка для номера порта по умолчанию
  // можно вписать «8266»:
  // ArduinoOTA.setPort(8266);

  // строчка для названия хоста по умолчанию;
  // можно вписать «esp8266-[ID чипа]»:
  // ArduinoOTA.setHostname("myesp8266");

  // строчка для аутентификации
  // (по умолчанию никакой аутентификации не будет):
  // ArduinoOTA.setPassword((const char *)"123");

  //  "Начало OTA-апдейта"
  ArduinoOTA.onStart([]()
    {
      ota_update_in_progress = true;
      ota_update_last_progress = millis();
      supervisorMarkProcessing();
      supervisorMarkMain();
      supervisorFeedTask();
      Serial.println("Start");
    });

//  "Завершение OTA-апдейта"
  ArduinoOTA.onEnd([]()
    {
      supervisorMarkProcessing();
      supervisorMarkMain();
      supervisorFeedTask();
      ota_update_in_progress = false;
      Serial.println("\nEnd");
    });
  ArduinoOTA.onProgress([](unsigned int progress, unsigned int total)
    {
      ota_update_last_progress = millis();
      supervisorMarkProcessing();
      supervisorMarkMain();
      supervisorFeedTask();
      Serial.printf("Progress: %u%%\r", total ? (progress * 100 / total) : 0);
    });
  ArduinoOTA.onError([](ota_error_t error)
    {
      ota_update_in_progress = false;
      Serial.printf("Error[%u]: ", error);
      if (error == OTA_AUTH_ERROR)
        Serial.println("Auth Failed");
      //  "Ошибка при аутентификации"
      elif(error == OTA_BEGIN_ERROR)
        Serial.println("Begin Failed");
      //  "Ошибка при начале OTA-апдейта"
      elif(error == OTA_CONNECT_ERROR)
        Serial.println("Connect Failed");
      //  "Ошибка при подключении"
      elif(error == OTA_RECEIVE_ERROR)
        Serial.println("Receive Failed");
      //  "Ошибка при получении данных"
      elif(error == OTA_END_ERROR)
        Serial.println("End Failed");
      //  "Ошибка при завершении OTA-апдейта"
    });
}

void OTA_loop() {
#ifdef wifi_ota_autostart
  if (!wifi_ota_run && config.net_main_state != NETWORK_MAIN_NONE) {
    wifi_ota_run = true;
    ArduinoOTA.begin();
  }
#endif
  if (!wifi_ota_run)
    return;
  ArduinoOTA.handle();
}

void wifi_ota_start() {
  wifi_ota_run = true;
  ArduinoOTA.begin();
}

void wifi_ota_init() {
  wifi_ota_start();
  server.send(200, "text/html", "OTA start");
}
