#ifndef HKL_EA8_BASE_H
#define HKL_EA8_BASE_H

#include "boards/hkl_ea8_io.h"

// Ethernet-only production profile. SSDP, WebSocket and the browser file manager stay enabled.
#define NETWORK_ETHERNET_ONLY
#define NETWORK_PRIORITY_DEFAULT NETWORK_PRIORITY_ETH_ONLY

// Ethernet configuration - LAN8720 PHY
#define ETH_PHY_TYPE ETH_PHY_LAN8720
#define ETH_PHY_ADDR 0
#define ETH_PHY_MDC 23
#define ETH_PHY_MDIO 18
#define ETH_PHY_POWER -1
#define ETH_CLK_MODE ETH_CLOCK_GPIO17_OUT

// Ethernet IP configuration (values can be changed via WEB interface).
// Each board gets a deterministic static address in 192.168.1.200-254 from its MAC,
// so the same firmware can be flashed to master and slave without an IP collision.
#define ETH_DEFAULT_IP_FROM_MAC 200
// This board is the heating master.  Its previous persisted configuration
// incorrectly contained the slave address 192.168.1.243.
#define ETH_PRIMARY_DEVICE_MAC 0x4417936ba83cULL
#define ETH_PRIMARY_DEVICE_CHIP_ID "7055420"
#define ETH_PRIMARY_DEVICE_IP 192, 168, 1, 222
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

#define MY_485
#define MY_485_SERIAL Serial2
#define MY_485_BAUDRATE 9600
#define MY_485_NT18B07
#define MY_485_NT18B07_CHANNEL_COUNT 7
#define MY_485_NT18B07_SCAN_LAST_ADDR 16
// NT38D01 profile: 0 = 4800 baud, 1 = 9600 baud.
#define MY_485_NT38D01_PROFILE 0

// Direct MY_HOME node-to-node link. Runtime role, peers and channels are stored in LittleFS.
#define MY_HOME_LINK
// MQTT and MQTT-based Home Assistant discovery are disabled for this profile.
#define DISABLE_MQTT
#define SYSTEM_SUPERVISOR
#define SYSTEM_SUPERVISOR_TIMEOUT_MS 45000UL

// Floor heating controller. Zones, valves, sensors and runtime links live in LittleFS.
#define FLOOR_HEATING
// Set to 1 in a device config when an independent boiler-ready feedback path
// is available. The runtime web setting can temporarily override this.
#define FLOOR_HEATING_BOILER_FEEDBACK_DEFAULT 0

#define SYSTEM_STATUS

// Chip diagnostics shown in the main values page.
#define INTERNAL_SENSORS
#define INTERNAL_SENSORS_TEMPERATURE
#define INTERNAL_SENSORS_EFUSE
#define INTERNAL_SENSORS_BROWNOUT
#define INTERNAL_SENSORS_INTERVAL 10


#endif
