#define CONFIG_FILE "hkl_ea8"

// Модуль времени (NTP, без RTC)
#define TIME_C 0

// Планировщик
#define CRONE_NAME "CRONE"

// Модуль для логирования локальных переменных
#define LOGS "LOGS"
#define MAX_LOGS_TASK 50

// Пересылка сообщений между адресами + простые условия + логика
#define RESENDER {"Resender"}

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
#define ETH_DEFAULT_IP 192, 168, 0, 222
#endif
#ifndef ETH_DEFAULT_GATEWAY
// Default gateway
#define ETH_DEFAULT_GATEWAY 192, 168, 0, 1
#endif
#ifndef ETH_DEFAULT_SUBNET
// Default subnet mask
#define ETH_DEFAULT_SUBNET 255, 255, 255, 0
#endif
#ifndef ETH_DEFAULT_DNS
// Default DNS server
#define ETH_DEFAULT_DNS 192, 168, 0, 1
#endif
