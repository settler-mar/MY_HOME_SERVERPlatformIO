#define CONFIG_FILE  "oled32"

#define DIDGI_PINS  {0,4,5}

//Пересылка сообщений между адресами(можно с протакола в протакол) + простые условия
#define RESENDER {"Resender"}

//PinA PinB Name="encoder"; PinA with interapt
#define ENCODER_CNT 1
#define ENCODER_TYPE2
#define ENCODER {{18,19,"энкодер"}}

// //датчик температуры, влажности, давления. питание 3.3В(платки 6 пинов); питание 5В(платки 4 пинов)
#define BME_280 { 0x76 }
#define BME_280_NAME {"BME_280"}/**/

//HDC1080 
//влажности и температуры. 3.3v
#define hdc1080_ADDR { 0x40 }
#define HDC1080_NAME {"hdc1080"}

// //качества воздуха
// //eCO2: от 400 до 8 192 частей на миллион. Питание 3.3В
#define CCS811 {0x5a}
#define CCS811_resert {14}
#define CCS811_NAME {"CCS811*"}

//ЦАП 0x2f
//http://www.kosmodrom.com.ua/el.php?name=MCP4017T-502E_LT
//http://www.kosmodrom.com.ua/el.php?name=MCP4018T-103E-LT
//http://www.kosmodrom.com.ua/el.php?name=MCP4017T-503ELT
#define MCP4017_INIT
#define MCP4017_NAME "Resist"

//Датчик освещенности x23(addr LOW) x5c(addr HIGH)
#define BH1750_ADDR {0}
#define BH1750_NAME {"BH1750"}/**/

//Датчик растояния 0x29
#define VL53L0X_
#define VL53L0X_NAME "VL53L0X"
// #define VL53L0X_TimingBudget 20000 // default = 33000; HIGH_SPEED = 20000; HIGH_ACCURACY = 200000
// #define VL53L0X_LONG_RANGE

// //RFID считыватель
#define RDM6300_  Serial2
#define RDM6300_NAME "RDM6300*"/**/

#define WS_COLOR_ORDER GRB
#define WS_CHIPSET WS2811 

#define WS_INDICATOR_PINS 23
#define WS_INDICATOR_LESD 10
#define WS_INDICATOR_NAME "ws-indicator"