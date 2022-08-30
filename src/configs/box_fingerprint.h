#define CONFIG_FILE "box_fingerprint"
// #define ESP32

//Пересылка сообщений между адресами(можно с протакола в протакол) + простые условия
#define RESENDER {"Resender"}

//#define DIDGI_PINS  { 4,16,0,17,18,5 }
//#define DIDGI_PINS  {0,4,5}
// #define DIDGI_PINS  {32,0,33,25,26,27,14,12}
#define DIDGI_PINS  {0,2}

//#define GPIO_EXP {{0x20,TYPE_MCP23017,"MCP23017"}}
//#define GPIO_EXP {{0x21,TYPE_PCF8574,"PCF8574*"}}
//#define GPIO_EXP {{0x21,TYPE_PCA9555,"PCA9555"}}
// #define GPIO_EXP {{0x27,TYPE_MCP23017,"MCP23017"}}

#define FPM_CONTROL "FPM"
#define FPM_CONTROL_SERIAL Serial2