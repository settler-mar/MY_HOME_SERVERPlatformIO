#if defined(ETHERNET_ONLY) && !defined(NETWORK_ETHERNET_ONLY)
#define NETWORK_ETHERNET_ONLY
#endif

#if (defined(NETWORK_WIFI_ONLY) + defined(NETWORK_ETHERNET_ONLY) + defined(NETWORK_WIFI_AND_ETHERNET)) > 1
#error "Select only one network transport profile"
#endif

#if !defined(NETWORK_WIFI_ONLY) && !defined(NETWORK_ETHERNET_ONLY) && !defined(NETWORK_WIFI_AND_ETHERNET)
#define NETWORK_WIFI_ONLY
#endif

#if defined(NETWORK_ETHERNET_ONLY) && !defined(ETHERNET_ONLY)
// Compatibility alias for existing platform guards.
#define ETHERNET_ONLY
#endif

#if (defined(NETWORK_ETHERNET_ONLY) || defined(NETWORK_WIFI_AND_ETHERNET)) && !defined(ETH_PHY_TYPE)
#error "Ethernet network profile requires ETH_PHY_TYPE"
#endif

#ifndef NETWORK_PRIORITY_DEFAULT
#ifdef NETWORK_ETHERNET_ONLY
#define NETWORK_PRIORITY_DEFAULT NETWORK_PRIORITY_ETH_ONLY
#elif defined(NETWORK_WIFI_AND_ETHERNET)
// The only supported dual-interface policy: Ethernet primary, WiFi fallback.
#define NETWORK_PRIORITY_DEFAULT NETWORK_PRIORITY_ETH
#elif defined(NETWORK_WIFI_ONLY)
#define NETWORK_PRIORITY_DEFAULT NETWORK_PRIORITY_WIFI_ONLY
#endif
#endif

#ifndef SYSTEM_SUPERVISOR_DISABLED
#ifndef SYSTEM_SUPERVISOR
#define SYSTEM_SUPERVISOR
#endif
#endif
#ifndef SYSTEM_SUPERVISOR_TIMEOUT_MS
#define SYSTEM_SUPERVISOR_TIMEOUT_MS 45000UL
#endif

#define VCC 3.3
#ifndef wifi_ota
#define wifi_ota // Нет файла
#endif
// Pull-based HTTP/HTTPS updates are disabled by default for every device config.
// ENABLE_WIFI_UPDATE restores the legacy updater:
//   /auto_update        - downloads <update_dir>/<update_file>.bin and flashes firmware;
//   /auto_update_spiffs - downloads the SPIFFS/LittleFS file list and listed files.
// It does NOT disable ArduinoOTA (/wifi_ota).
// WARNING: enable only if the device must pull firmware/files from update_dir;
// server-initiated OTA does not require this feature and avoids its TLS flash cost.
#ifdef ENABLE_WIFI_UPDATE
#define wifi_update
#endif
#define WIFI_SCAN_TIMEOUT 10000
#define WIFI_CONNECT_TIMEOUT 5500
#ifndef MQTT_SERVER_DEFAULT
#define MQTT_SERVER_DEFAULT ""
#endif
#ifndef MQTT_RECONNECT_INTERVAL_MS
#define MQTT_RECONNECT_INTERVAL_MS 5000UL
#endif
#ifndef MQTT_RECONNECT_MAX_INTERVAL_MS
#define MQTT_RECONNECT_MAX_INTERVAL_MS 60000UL
#endif

// MY_HOME_LINK defaults. Device configs may override these before including config.h.
// MQTT-only channels allow Peer ID = 0 mappings:
//   receive: MQTT topic (m...) -> local MY_HOME address (l...)
//   transmit: local MY_HOME address (l...) -> MQTT topic (m...)
// Set MY_HOME_LINK_MQTT_ONLY_CHANNELS to 0 in a device config to reject such
// standalone MQTT bridges and keep MY_HOME_LINK limited to paired boards.
#ifndef MY_HOME_LINK_MAX_PEERS
#define MY_HOME_LINK_MAX_PEERS 12
#endif
#ifndef MY_HOME_LINK_MAX_CHANNELS
#define MY_HOME_LINK_MAX_CHANNELS 24
#endif
#ifndef MY_HOME_LINK_MAX_DISCOVERED
#define MY_HOME_LINK_MAX_DISCOVERED 4
#endif
#ifndef MY_HOME_LINK_PACKET_SIZE
#define MY_HOME_LINK_PACKET_SIZE 64
#endif
#ifndef MY_HOME_LINK_MQTT_ONLY_CHANNELS
#define MY_HOME_LINK_MQTT_ONLY_CHANNELS 1
#endif
#if defined(DISABLE_MQTT)
// A direct-only build must not retain MQTT-only channels from an older
// LittleFS configuration. Peer-to-peer UDP channels remain available.
#undef MY_HOME_LINK_MQTT_ONLY_CHANNELS
#define MY_HOME_LINK_MQTT_ONLY_CHANNELS 0
#endif

// Floor-heating boiler feedback interlock. Device configs may override the
// default; the saved web setting can still change it at runtime.
#ifndef FLOOR_HEATING_BOILER_FEEDBACK_DEFAULT
#define FLOOR_HEATING_BOILER_FEEDBACK_DEFAULT 0
#endif
// #define WIFI_STATUS_LED 16
// Enable only in a build configuration that explicitly needs browser diagnostics.
#if defined(ENABLE_WEB_DEBUG) && !defined(DISABLE_WEB_DEBUG)
#define WEB_DEBUG
#endif
// Enable read-only web access to the ESP32 core dump partition.
#ifdef ENABLE_WEB_COREDUMP
#define WEB_COREDUMP
#endif
// #define Multicast
// #define NetBios
// #define NOT_DEVISE_ON_DEBUG // Не грузить перефирию при дебаг режиме
// DISABLE_SSDP removes UPnP/SSDP discovery. It does not disable ArduinoOTA/mDNS.
#ifndef DISABLE_SSDP
#define SSDP_MODE
#endif
// #define LLMNR
#define HTTP_PORT 80
// #define TWO_CORE

// Ethernet configuration
// Uncomment and configure for Ethernet support
// #define ETHERNET_ENABLED
// Ethernet PHY Type: ETH_PHY_LAN8720, ETH_PHY_TLK110, ETH_PHY_JL1101
// #define ETH_PHY_TYPE ETH_PHY_LAN8720
// Ethernet PHY Address (0 or 1)
// #define ETH_PHY_ADDR 0
// Ethernet MDC pin
// #define ETH_PHY_MDC 23
// Ethernet MDIO pin
// #define ETH_PHY_MDIO 18
// Ethernet Power pin (-1 if not used)
// #define ETH_PHY_POWER -1
// Ethernet Clock mode: ETH_CLOCK_GPIO0_IN, ETH_CLOCK_GPIO0_OUT, ETH_CLOCK_GPIO16_OUT, ETH_CLOCK_GPIO17_OUT
// #define ETH_CLK_MODE ETH_CLOCK_GPIO17_OUT

// The default software UART is opt-in: define ENABLE_SOFTWARE_SERIAL0 only in
// a device config that really uses SoftwareSerial0 on GPIO 12/14.
// Hardware Serial/Serial2 are not affected.
#ifdef ENABLE_SOFTWARE_SERIAL0
#define SoftwareSerialPortPins0 (12, 14)
#define SoftwareSerial0 sserial0
#endif

// ARDUHAL_LOG_LEVEL = 0-5
#ifndef ARDUHAL_LOG_LEVEL
#define ARDUHAL_LOG_LEVEL 5
#endif
#ifndef CONFIG_ARDUHAL_LOG_COLORS
#define CONFIG_ARDUHAL_LOG_COLORS 1
#endif

#define wifi_ssid "MHOME-AP"
#define wifi_password "12345678"

// DISABLE_FILE_EDIT removes the browser file manager (/status, /list and /edit).
// Module configuration pages and ArduinoOTA remain available.
#ifndef DISABLE_FILE_EDIT
#define FILE_EDIT //+
#endif
// #define SDA D2
// #define SCL D1

// #define SDA 21
// #define SCL 22

// #define DEBUG_ENABLE
#ifndef UN_drebizg
#define UN_drebizg 4 // //
#endif
#define MIN_INTERVAL 1    // минимальный интервал в секундах
#define T_PERIOD 10       // период кратности для опроса датчиков (раз в секунду)
#define UART_SPEAD 115200 //
#define pulse_perion 10   // Через сколько опросов датчика/выключить включенный вывод
#define maxLineCount 30   // ограничение количества в списках

#ifndef localAddrMaxCnt
#define localAddrMaxCnt 100 // максимальное количество сохранных адресов
#endif

// #define PRESSURE_TYPE 2 //единица имерения давления 1-Pa 2-mm.rt.st

// #define ESP_auth_def

// Протаколы
//  #define MQTT_CLIENT //+
// #define NARODMON_CLIENT //+
//  #define MODULE2MODULE

#ifndef CONFIG_FILE
// #define PID_NAME {"Kotel PID"}
// #define TERMOSTAT_NAME {"test"}

// #define WATCH_DOG {"WatchDog"}

// постраничная настройка переменных
//  #define MODES_NAME {"MODES"}

// #define PROGRESS_BAR_NAME {"Progressbar"}

// Пересылка сообщений между адресами(можно с протакола в протакол) + простые условия + логика
#define RESENDER {"Resender"}

// связывает json и отдельные адреса (в работе)
// #define JSON_PARSER {"JSON" }

// Планировщик
#define CRONE_NAME "CRONE"

// модуль для логирования локальных переменных
#define LOGS "LOGS"
#define MAX_LOGS_TASK 50

// Управление кнопками
//  #define BTN_MIN_INTERVAL 2
//  #define BUTTON_CTRL {"BTN"}
//  #define BUTTON_LONG {"BTN LONG"}

// счетчик импульсов
// mode:
// LOW - по ризкому укровню
// HIGH - по высокому уровню
// CHANGE - по любому изменению
// FALLING - по падению
// RISING - по нарастанию
// #define COUNTER_PINS {5,18}
// #define COUNTER_MODE {CHANGE, CHANGE}
// #define COUNTER_NAME {"in","out"}

// модуль радио приемника FM
// 1 - SI4703
// 2 - TEA5767
// #define radio 2

// 4-digit 7-Segment
//  #define TM1637_PINS {{12,14}}
//  #define TM1637_NAME {"TM1637"}/**/

// Аналоговые входы
// #define ANALOG_PINS  { A5, A6, A7}
// #define ANALOG_NAME {"T","TDS in","TDS out"}/**/

// Внутренние датчики и диагностика ESP32.
// Выберите один или несколько источников данных:
// #define INTERNAL_SENSORS
// #define INTERNAL_SENSORS_TEMPERATURE
// #define INTERNAL_SENSORS_HALL       // только классический ESP32
// #define INTERNAL_SENSORS_EFUSE      // eFuse MAC, ревизия, package и ADC calibration
// #define INTERNAL_SENSORS_BROWNOUT   // признак последнего сброса по просадке питания
// #define INTERNAL_SENSORS_INTERVAL 10
// https://wiki.iarduino.ru/page/TDS-EC-i2c/
// https://www.thinksrs.com/downloads/programs/Therm%20Calc/NTCCalibrator/NTCcalculator.htm
// https://www.electronicwings.com/arduino/thermistor-interfacing-with-arduino-uno
// https://www.ametherm.com/blog/thermistor/arduino-and-thermistors
// https://www.circuitbasics.com/arduino-thermistor-temperature-sensor-tutorial/
// #define ANALOG_TO_TEMPERATURE_A 3.822592456
// #define ANALOG_TO_TEMPERATURE_B -1.865400299
// #define ANALOG_TO_TEMPERATURE_C -9.693597682
// #define ANALOG_TO_TEMPERATURE_R 10000 //in om
// #define ANALOG_TO_TEMPERATURE_R_balast 470 //in om

// Цифровые входы
// cant use GPIO 6,7,8,11 for esp8266
// #define DIDGI_PINS  {0,14}
// #define DIDGI_PINS  { 16,13,0,10,2,14 }
// #define DIDGI_PINS  {13, 0,10,14}
// #define DIDGI_PINS  { 16,0,2 ,14}
// #define DIDGI_NAME {"D0","D2"}/**/
// #define DIDGI_PINS  {9,0,10,14,2,13,12}
// #define DIDGI_PINS  {0,34, 5,25,26,27,32,33,35,14,12}
// #define DIDGI_PINS  {14,12,13,0} //WatchDog

// esp32
// #define DIDGI_PINS  { 4,16,0,17,18,5 }
// #define DIDGI_PINS  {0,4,5}
// #define DIDGI_PINS  {32,0,33,25,26,27,14,12}
// #define DIDGI_PINS  {0,2}

// dimer 220V (в разработке)
//  #define DIMER_ZC D5
//  #define DIMER_OUT_CNT 1
//  #define DIMER_OUT_PINS {D7}
//  #define DIMER_OUT_PIN D7
//  #define DIMER_NAME "Dimer"
//  #define DIMER_INTERRUPT_METHOD RISING

// Сервопривод
// #define SERVO_PINS {0}
// #define SERVO_NAME {"D0"}

// PinA PinB Name="encoder"; PinA with interapt
//  #define ENCODER_CNT 1
//  #define ENCODER_TYPE2
//  #define ENCODER {{13,10,"энкодер"}}
//  #define ENCODER {{16,17,"энкодер"}}
//  #define ENCODER {{18,19,"энкодер"}}

//*
// датчик температуры, влажности, давления. питание 3.3В(платки 6 пинов); питание 5В(платки 4 пинов)
// #define BME_280 { 0x76 }
// #define BME_280_NAME {"BME_280"}/**/

// датчик температуры, давления
//  #define BMP_180 { 0x76 }
// #define BMP_180_NAME {"BMP_180"}/**/

// AIR_TH - влажность и температура
// mode:
// 0 - HDC1080 3.3v. 0x40
// 1 - HT21/SI7021 0x40
// 2 - AHT(AHT10/AHT15/AHT20/AHT21/AHT25/AM2301B/AM2311B) 0x38/0x39
// #define AIR_TH_MODE 2
// #define AIR_TH_ADDR
// #define AIR_TH_NAME "AIR TH*"

// влажности и температуры
//  #define DHT_PIN { D2 }
//  #define DHT_TYPE {DHT11}
//  #define DHT_NAME {"DHT11"}/**/

//  DHT_TYPE:
//  DHT11     // DHT 11
//  DHT22     // DHT 22 (AM2302)
//  DHT21     // DHT 21 (AM2301)

// ENS160 - качество воздух: Index (1-5); Total Volatile Organic Compounds; CO2 concentration
// нужно подключить напряжение 3.3В и Vin(5В)
// #define ENS160_ADDR 0x53
// #define ENS160_NAME "ENS160" /**/

// GP2Y10 - загрязнение воздуха, определяя концентрацию пыли в окружающей среде
/*
Критерии загрязнённости воздуха микрочастицами пыли
Значения индекса AQI	Концентрация частиц PM2.5	Качество воздуха
0–50	0–12,0	Хорошее
51–100	12,1–35,4	Умеренное
101–150	35,5–55,4	Нездоровое для чувствительных групп
151–200	55,5–150,4	Нездоровое
201–300	150,5–250,4	Очень нездоровое
301–500	250,5–500	Опасное
*/
// #define GP2Y10_PINS_ANALOG A0
// #define GP2Y10_PINS_LED 0
// #define GP2Y10_NAME "GP2Y10*"/**/

// #define ONE_WIRE_PORT { D3 }
// #define ONE_WIRE_NAME {"ONE WIRE"}/**/

/*
 * {addr,type,name}
 * type:
 */
// #define GPIO_EXP {{0x20,TYPE_MCP23017,"MCP23017"}}
// #define GPIO_EXP {{0x21,TYPE_PCF8574,"PCF8574*"}}
// #define GPIO_EXP {{0x21,TYPE_PCA9555,"PCA9555"}}
// #define GPIO_EXP {{0x27,TYPE_MCP23017,"MCP23017"}}
/**/

// качества воздуха
// eCO2: от 400 до 8 192 частей на миллион. Питание 3.3В
// #define CCS811 {0x5a}
//  #define CCS811 {0x2f}
//  #define CCS811_resert {14}
//  #define CCS811_NAME {"CCS811*"}

// Модуль АЦП - не раотает
//  #define ADS1115_ADDR {0}
// #define ADS1115_NAME {"ADS1115*"}/**/
// #define ADS1115_MODE {2}
//  mode:
//  0 - без конвертации
//  1 - to U
//  2 - ADC to U to R to temp
//  3 - ADC to temp

// ЦАП  0x2f
// http://www.kosmodrom.com.ua/el.php?name=MCP4017T-502E_LT
// http://www.kosmodrom.com.ua/el.php?name=MCP4018T-103E-LT
// http://www.kosmodrom.com.ua/el.php?name=MCP4017T-503ELT
//  #define MCP4017_INIT
// #define MCP4017_NAME "Resist"

// Датчик освещенности  x23(addr LOW) x5c(addr HIGH)
//  #define BH1750_ADDR {0}
//  #define BH1750_NAME {"BH1750*"}/**/

// Датчик растояния 0x29
//  #define VL53L0X_
//  #define VL53L0X_NAME "VL53L0X"
//  #define VL53L0X_TimingBudget 20000 // default = 33000; HIGH_SPEED = 20000; HIGH_ACCURACY = 200000
//  #define VL53L0X_LONG_RANGE

// Датчик тока/напряжения INA3221 (0x40)
// #define INA3221_COUNT 1
// #define INA3221_ADDR {0}
// #define INA3221_NAME "INA3221"/**/

// jbd-bms
// #define JBD_BMS_NAME "LiFePo4"
// #define JBD_BMS Serial2

// PWM
//  #define PCA9685_ADDR {0}
// #define PCA9685_NAME {"PCA9685"}/**/

// #define RC433_PINS {D7}
// #define RC433_NAME {"RC433"}/**/

// RFID считыватель
//  #define RDM6300_  Serial2
// #define RDM6300_NAME "RDM6300*"/**/

// #define WS_COLOR_ORDER GRB
// #define WS_CHIPSET WS2811

// #define WS2812_PINS {D3}
// #define WS2812_PINS {}
// #define WS2812_NAME "WS2812*"

// Семсигметный вывод на основе WS2812
//  #define WS_DIDGI_PINS D3
//  #define WS_DIDGI_PINS 23
//  #define WS_DIDGI_NAME "ws-Clock"

// #define WS_INDICATOR_PINS 23
// #define WS_INDICATOR_LESD 8
// #define WS_INDICATOR_NAME "ws-indicator"

/** управление роликовыми ролетами
 * параметры: pin_moto_dir, pin_moto_on, pin_move_counter, Interrupt_method_counter, end_min_stop,
 * Interrupt_method_end,name
 *
 * метод прерывания
 * false – чтение в ускоренном цикле контроллера(без прерывания с вклююченым анитидребезгом)
 * CHANGE – прерывание будет срабатывать всякий раз, когда меняется состояние вывода
 * RISING – прерывание сработает, когда состояние вывода изменится с низкого уровня на высокий
 * FALLING – прерывание сработает, когда состояние вывода изменится с высокого уровня на низкий.
 */
// #define ROLLER_BLINDS_COUNT 1
// #define ROLLER_BLINDS {{7,9,0,false,10,false,"roller blinds 1"}}
// #define ROLLER_BLINDS {{6,8,14,false,11,false,"roller blinds 2"}}
// #define ROLLER_BLINDS {{6,8,14,false,11,false,"roller blinds 2"}}

// #define MOTOR_STEP_TYPE STEPPER2WIRE
// #define MOTOR_STEP {{GStepper<MOTOR_STEP_TYPE>(100,10,12,13),"Motor1"}}

// Модуль времени
#define TIME_C 0 // 2
// 0 - NO RTC
// URTCLIB_MODEL_DS1307 1
// URTCLIB_MODEL_DS3231 2
// URTCLIB_MODEL_DS3232 3
// #define TIME_C_ADDR 0x68

// Сканер отпечатков пальцев
// #define FPM_CONTROL "FPM"
// #define FPM_CONTROL_SERIAL SoftwareSerial0

// Счетчик электроэнергии TAC11xx/21xx
// #define TAC11xx_SERIAL Serial2
// #define TAC11xx_MAX_CNT 3

// Счетчик электроэнергии KWS-306L (3-фазный, Modbus RTU)
// Протокол: Modbus RTU, 9600 8N1, RS-485
// Поддерживает чтение измерений (R), настройки (RW) и команды (W)
// RW параметры читаются отдельно: при старте и каждые 60 секунд
// W команды (Clear Energy, Clear Timer) доступны как кнопки
// Пример:
#define KWS306L_SERIAL Serial2
#define KWS306L_MAX_CNT 1

// Модуль RS-485 для работы с устройствами air_control
// #define MY_485 "MY_485"
// #define MY_485_SERIAL Serial2
// #define MY_485_BAUDRATE 9600

// OLED дисплей (в разработке)
// #define SCREEN_BTN 5
// #define SCREEN_NAME "OLED"
// #define SCREEN_TYPE U8G2_SSD1306_128X64_NONAME_F_SW_I2C - белая полоса справа в 2 px
// #define SCREEN_TYPE U8G2_SSD1306_128X64_NONAME_1_SW_I2C - белая полоса справа в 2 px + режит горизонталь
// #define SCREEN_TYPE U8G2_SSD1306_128X64_NONAME_1_HW_I2C - не работвет
// #define SCREEN_TYPE U8G2_SSD1306_128X64_NONAME_2_SW_I2C - белая полоса справа в 2 px
// #define SCREEN_TYPE U8G2_SSD1306_128X64_NONAME_2_HW_I2C  - не работвет

// #define SCREEN_TYPE U8G2_SH1106_128X64_NONAME_F_SW_I2C
// #define SCREEN_DISPLAY SCREEN_TYPE(U8G2_R0, /* clock=*/ SCL, /* data=*/ SDA, /* reset=*/ U8X8_PIN_NONE)

// #define SCREEN_TYPE U8G2_SH1106_128X64_NONAME_F_HW_I2C
// #define SCREEN_DISPLAY SCREEN_TYPE(U8G2_R0);

// #define SCREEN_TYPE U8G2_SH1106_128X64_NONAME_F_HW_I2C
// #define SCREEN_DISPLAY SCREEN_TYPE(U8G2_R2)

// интересные идеи
// https://docs.espressif.com/projects/esp-idf/en/latest/esp32/api-guides/mesh.html
#endif
