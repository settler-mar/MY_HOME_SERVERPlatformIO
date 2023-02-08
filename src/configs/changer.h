#define CONFIG_FILE  "changer"

#define UN_drebizg 4

#define TIME_C 0

// Планировщик
#define CRONE_NAME "CRONE"

// модуль для логирования локальных переменных
#define LOGS "LOGS"
#define MAX_LOGS_TASK 50

#define GPIO_EXP {{0x27,TYPE_MCP23017,"MCP23017"}}

// Датчик тока/напряжения INA3221 (0x40)
#define INA3221_COUNT 1
#define INA3221_ADDR {0}
#define INA3221_NAME "INA3221"

