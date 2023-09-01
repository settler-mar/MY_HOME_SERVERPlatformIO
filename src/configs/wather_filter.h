#define CONFIG_FILE  "wather_filter"

#define UN_drebizg 4

#define TIME_C 0

#define WIFI_STATUS_LED 5
 
// Планировщик
#define CRONE_NAME "CRONE"

// модуль для логирования локальных переменных
#define LOGS "LOGS"
#define MAX_LOGS_TASK 50

// Аналоговые входы
#define ANALOG_PINS  { A6, A5, A7}
#define ANALOG_NAME {"T", "TDS in", "TDS out"}

// Дискретные входы
#define DIDGI_PINS  { 4, 16} // 4 16

// счетчик импульсов
#define COUNTER_PINS {23,18} //5 18
#define COUNTER_MODE {CHANGE, CHANGE}
#define COUNTER_NAME {"in", "out"}

//Пересылка сообщений между адресами(можно с протакола в протакол) + простые условия + логика
#define RESENDER {"Resender"} 