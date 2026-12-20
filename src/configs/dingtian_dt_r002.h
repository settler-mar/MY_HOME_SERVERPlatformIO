#define CONFIG_FILE "dingtian_dt_r002"

// Dingtian DT-R002: ESP32 + JL1101 Ethernet.
#define NETWORK_ETHERNET_ONLY
#define NETWORK_PRIORITY_DEFAULT NETWORK_PRIORITY_ETH_ONLY
#define ETH_PHY_TYPE ETH_PHY_JL1101
#define ETH_PHY_ADDR 1 // Dingtian DT-R002 JL1101 lives at PHY address 1 (Tasmota default)
#define ETH_PHY_MDC 23
#define ETH_PHY_MDIO 18
#define ETH_PHY_POWER 0
#define ETH_CLK_MODE ETH_CLOCK_GPIO17_OUT
#define ETH_STATUS_LED 32
#define ETH_STATUS_LED_INVERTED

// Static IP left unset so the device requests DHCP on first boot.
// Change ETH_DEFAULT_IP (e.g. 192, 168, 1, 100) if a fixed address is wanted.
#ifndef ETH_DEFAULT_GATEWAY
#define ETH_DEFAULT_GATEWAY 192, 168, 1, 1
#endif
#ifndef ETH_DEFAULT_SUBNET
#define ETH_DEFAULT_SUBNET 255, 255, 255, 0
#endif
#ifndef ETH_DEFAULT_DNS
#define ETH_DEFAULT_DNS 192, 168, 1, 1
#endif

#define MQTT_CLIENT
#define MQTT_BUFFER_SIZE 1024
#define MQTT_SERVER_DEFAULT "192.168.1.199"
#define HA_DISCOVERY

// Relays 1/2 drive the two motor directions; inputs are the two local switches.
#define DIDGI_NAME "dt_r002_io"
#define DIDGI_PINS {16, 2, 36, 39}
#define DIDGI_DEFAULT_ROLE 0b1100
#define DIDGI_DEFAULT_MODE 0
#define DIDGI_DEFAULT_INVERT 0

// KWS-303L on the onboard half-duplex RS-485 interface.
// NOTE: Serial2 is remapped onto GPIO1/3 which are also the USB-service UART0 pins.
// Enabling TAC11xx therefore kills the USB serial console; keep it off during
// bring-up and re-enable once Ethernet is confirmed working.
#define TAC11xx_DISABLED_FOR_BRINGUP
#ifndef TAC11xx_DISABLED_FOR_BRINGUP
#define RS485_SHARED_BUS
#define TAC11xx_SERIAL Serial2
#define TAC11xx_MAX_CNT 1
#define TAC11xx_BAUDRATE 9600
#define TAC11xx_RX_PIN 3
#define TAC11xx_TX_PIN 1
#define TAC11xx_DE_PIN 33
#define TAC11xx_DEFAULT_ADDRS {1}
#define TAC11xx_DEFAULT_TYPES {TAC11XX_DEVICE_KWS303L}
#define TAC11xx_DEFAULT_PARAM_MASKS {278543UL}
#define TAC11xx_DEFAULT_OUT_ADDR "mmy_home/panel/power/kws303l"
#endif // TAC11xx_DISABLED_FOR_BRINGUP
