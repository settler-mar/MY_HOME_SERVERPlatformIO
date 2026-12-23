#define CONFIG_FILE "kc868_a2_curtain_master"

// -----------------------------------------------------------------------------
// Kincony KC868-A2 (V2.6) — мастер шины MY_HOME RS-485 для штор.
// Распиновка — по официальной блок-схеме Kincony (KC868-A2 System Block Diagram).
//
//   Ethernet (LAN8720):
//     MDC       GPIO23
//     MDIO      GPIO18
//     REF_CLK   GPIO17  (ETH_CLOCK_GPIO17_OUT — ESP32 генерит 50 МГц в PHY)
//     PHY addr  0
//     POWER     не разведён (-1)
//
//   RS-485:
//     RXD       GPIO35  (input-only, OK для UART RX)
//     TXD       GPIO32
//
//   Реле:    R1 GPIO15   R2 GPIO2
//   Входы:   DI1 GPIO36  DI2 GPIO39   (input-only, через оптопару)
//   I2C:     SDA GPIO4   SCL GPIO16   (разъём для внешних датчиков)
//   GSM:     RX GPIO34 / TX GPIO13    (на A2 без GSM — не используется)
//
//   Все GPIO — 3.3 В. Пины 17/18/23 заняты Ethernet, 32/35 — RS-485.
// -----------------------------------------------------------------------------

// --- Сеть: LAN8720A, Ethernet-only, DHCP ------------------------------------
#define NETWORK_ETHERNET_ONLY
#define ETH_PHY_TYPE  ETH_PHY_LAN8720
#define ETH_PHY_ADDR  0
#define ETH_PHY_MDC   23
#define ETH_PHY_MDIO  18
#define ETH_PHY_POWER -1
#define ETH_CLK_MODE  ETH_CLOCK_GPIO17_OUT

#define NETWORK_PRIORITY_DEFAULT NETWORK_PRIORITY_ETH_ONLY

#define RESENDER {"ReSender"}
#define RESENDER_DEFAULT_CONFIG "[]"
#define ENABLE_RESENDER_TRACE

// --- Общая шина RS-485: шторы MY_485 и счётчик KWS-303 -----------------------
// Оба модуля используют один UART и общий арбитраж шины.
#define SYSTEM_STATUS
#define ENABLE_MODULE_TIMING
#define ENABLE_ADAPTIVE_METER_POLL
#define RS485_SHARED_BUS
#define MY_485          "MY_485"
#define MY_485_SERIAL   Serial2
#define MY_485_BAUDRATE 9600       // совпадает с curtain_rs485_driver (8N1)
#define MY_485_RX_PIN   35
#define MY_485_TX_PIN   32
#define MY_485_NT18B07
#define MY_485_NT38D01_PROFILE 1

// KWS-303L на адресе 42 обслуживается штатным TAC11xx модулем.
#define TAC11xx_SERIAL Serial2
#define TAC11xx_MAX_CNT 1
#define TAC11xx_BAUDRATE 9600
#define TAC11xx_RX_PIN 35
#define TAC11xx_TX_PIN 32
#define TAC11xx_READ_PERIOD 30
#define TAC11xx_SMART_KWS_SCAN
#define TAC11xx_DEFAULT_ADDRS {42}
#define TAC11xx_DEFAULT_TYPES {TAC11XX_DEVICE_KWS303L}
#define TAC11xx_DEFAULT_PARAM_MASKS {8142887UL}
#define TAC11xx_DEFAULT_OUT_ADDR "mmy_home/heating/towel_warmers"

// --- Бортовые GPIO: 2 реле + 2 сухих контакта ------------------------------
// Единая didgi-модель (TYPE_DIDGI в gpio_exp): первая половина пинов по
// умолчанию назначается выходами, вторая — входами. Порядок {R1, R2, DI1, DI2}
// даёт роль 0b0011 — реле как выходы, оптопары как входы. Переназначить
// режим и инверсию можно потом из web-интерфейса без перепрошивки.
#define DIDGI_NAME           "io"
#define DIDGI_PINS           {15, 2, 36, 39}
// Маска ролей: 1 = input, 0 = output. Биты по порядку пинов из DIDGI_PINS.
// {R1=15, R2=2, DI1=36, DI2=39} → 0b1100 = 12 (реле на выход, оптопары на вход).
#define DIDGI_DEFAULT_ROLE   0b1100
#define DIDGI_DEFAULT_MODE   0
#define DIDGI_DEFAULT_INVERT 0

// --- I2C (разъём на плате) --------------------------------------------------
// Пины отличаются от стандартных ESP32 (21/22) — задаём явно, чтобы Wire.begin()
// в main.cpp стартовал на правильных GPIO. Сам bus «молчит», пока не включены
// модули конкретных датчиков (BH1750_ADDR, BME_280, CCS811 и т.п.).
#define I2C_SDA_PIN 4
#define I2C_SCL_PIN 16

