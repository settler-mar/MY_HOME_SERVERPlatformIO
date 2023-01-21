#define CONFIG_FILE "box_fingerprint"
// #define ESP32

//Пересылка сообщений между адресами(можно с протакола в протакол) + простые условия
#define RESENDER {"Resender"}

#define DIDGI_PINS  {0,32}

#define GPIO_EXP {{0x27,TYPE_MCP23017,"MCP23017"}}

#define FPM_CONTROL "FPM"
#define FPM_CONTROL_SERIAL Serial2