#define CONFIG_FILE  "changer"

#define WEB_REBOOT
#define UN_drebizg 4

#define TIME_C 0

// Планировщик
#define CRONE_NAME "CRONE"

// модуль для логирования локальных переменных
#define LOGS "LOGS"
#define MAX_LOGS_TASK 50

// #define GPIO_EXP {{0x27,TYPE_MCP23017,"MCP23017"}}

// Датчик тока/напряжения INA3221 (0x40)
// #define INA3221_COUNT 1
// #define INA3221_ADDR {0}
// #define INA3221_NAME "INA3221"

#define JBD_BMS_NAME "LiFePo4"
#define JBD_BMS Serial2

// Счетчик электроэнергии TAC11xx/21xx
#define TAC11xx_SERIAL Serial2
#define TAC11xx_MAX_CNT 3

// Планировщик
#define CRONE_NAME "CRONE"

// servo
#define SERVO_PINS {13}


// Модуль АЦП - не раотает
 #define ADS1115_ADDR {0}
// #define ADS1115_NAME {"ADS1115*"}/**/
#define ADS1115_MODE {1}
//  mode:
//  0 - без конвертации
//  1 - to U
//  2 - ADC to U to R to temp
//  3 - ADC to temp

#define DIDGI_PINS  {5, 18}

// Пересылка сообщений между адресами(можно с протакола в протакол) + простые условия + логика
#define RESENDER {"Resender"}