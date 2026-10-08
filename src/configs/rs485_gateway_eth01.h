#define CONFIG_FILE "rs485_gateway_eth01"

// Wireless-Tag WT32-ETH01 / LAN8720 RMII
#define ETH_PHY_TYPE ETH_PHY_LAN8720
#define ETH_PHY_ADDR 1
#define ETH_PHY_MDC 23
#define ETH_PHY_MDIO 18
#define ETH_PHY_POWER 16
#define ETH_CLK_MODE ETH_CLOCK_GPIO0_IN

// Initial gateway mode: Ethernet only, DHCP by default
#define NETWORK_PRIORITY_DEFAULT NETWORK_PRIORITY_ETH_ONLY

#define MY_485 "MY_485"
#define MY_485_SERIAL Serial2
#define MY_485_BAUDRATE 9600
#define MY_485_RX_PIN 5
#define MY_485_TX_PIN 17
#define MY_485_DE_PIN 33

#define MQTT_CLIENT
#define MQTT_BUFFER_SIZE 1024
#define MQTT_SERVER_DEFAULT "192.168.1.199"
#define HA_DISCOVERY
