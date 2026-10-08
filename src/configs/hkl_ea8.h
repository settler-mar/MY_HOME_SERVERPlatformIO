#define CONFIG_FILE "hkl_ea8"

// Ethernet-only production profile. SSDP, WebSocket and the browser file manager stay enabled.
#define ETHERNET_ONLY
#define NETWORK_PRIORITY_DEFAULT NETWORK_PRIORITY_ETH_ONLY

// Ethernet configuration - LAN8720 PHY
#define ETH_PHY_TYPE ETH_PHY_LAN8720
#define ETH_PHY_ADDR 0
#define ETH_PHY_MDC 23
#define ETH_PHY_MDIO 18
#define ETH_PHY_POWER -1
#define ETH_CLK_MODE ETH_CLOCK_GPIO17_OUT

// Ethernet IP configuration (default values - can be changed via WEB interface)
// Leave empty to use DHCP, or set static IP addresses
#ifndef ETH_DEFAULT_IP
// Default static IP (empty for DHCP)
#define ETH_DEFAULT_IP 192, 168, 1, 222
#endif
#ifndef ETH_DEFAULT_GATEWAY
// Default gateway
#define ETH_DEFAULT_GATEWAY 192, 168, 1, 1
#endif
#ifndef ETH_DEFAULT_SUBNET
// Default subnet mask
#define ETH_DEFAULT_SUBNET 255, 255, 255, 0
#endif
#ifndef ETH_DEFAULT_DNS
// Default DNS server
#define ETH_DEFAULT_DNS 192, 168, 1, 1
#endif

#define MY_485 "MY_485"
#define MY_485_SERIAL Serial2
#define MY_485_BAUDRATE 9600

// Direct MY_HOME node-to-node link. Runtime role, peers and channels are stored in LittleFS.
#define MY_HOME_LINK
#define MY_HOME_LINK_MQTT_BACKUP
#define MQTT_CLIENT
