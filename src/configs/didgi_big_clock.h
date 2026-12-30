#define CONFIG_FILE "didgi_big_clock"
#define WIFI_DIRECT_CONNECT

//Пересылка сообщений между адресами(можно с протакола в протакол) + простые условия
#define RESENDER {"Resender"}

// Планировщик
#define CRONE_NAME "CRONE"

//Датчик освещенности
#define BH1750_ADDR {0}
#define BH1750_NAME {"Light*"}/**/

//Семсигметный вывод на основе WS2812
#define WS_DIDGI_PINS 14

#define WS_DIDGI_NAME "ws-Clock"

#define TIME_C 2
// 0 - NO RTC
// URTCLIB_MODEL_DS1307 1
// URTCLIB_MODEL_DS3231 2
// URTCLIB_MODEL_DS3232 3
#define TIME_C_ADDR 0x68
