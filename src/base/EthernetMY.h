#ifndef ETHERNET_MY
#define ETHERNET_MY

#ifdef ESP32
#ifdef ETH_PHY_TYPE

#include <ETH.h>

// Forward declarations - functions will be available after includes in main.cpp
void to_debug(int lavel, String txt, String param);
void to_debug(int lavel, String txt);
void to_debug(int lavel, const char* txt);
void to_debug(int lavel, String txt, IPAddress param);
String IpAddress2String(const IPAddress& ipAddress);
IPAddress StringToIp(String ip_addr);
void pub_value(String addr, String val);

// External variable - will be defined after includes
extern struct Config_srtuct config;

class EthernetMY {
private:
  bool eth_initialized = false;
  bool ipConfigured = false; // Track if static IP has been configured

public:
  EthernetMY() {
    ethIsConnected = false;
  }

  void init() {
#ifdef ETH_PHY_TYPE
#ifdef ETH_PHY_ADDR
#ifdef ETH_PHY_MDC
#ifdef ETH_PHY_MDIO
#ifdef ETH_CLK_MODE
    to_debug(3, "Initializing Ethernet...");
    
#ifndef ETH_PHY_POWER
#define ETH_PHY_POWER -1
#endif

    // Power pin handling - set power pin before ETH.begin() if needed
    if (ETH_PHY_POWER >= 0) {
      pinMode(ETH_PHY_POWER, OUTPUT);
      digitalWrite(ETH_PHY_POWER, HIGH);
      delay(100);
    }
    
    // Initialize Ethernet
    // ETH.begin(uint8_t phy_addr, int power, int mdc, int mdio, eth_phy_type_t type, eth_clock_mode_t clk_mode)
    ETH.begin(
      ETH_PHY_ADDR,
      ETH_PHY_POWER,
      ETH_PHY_MDC,
      ETH_PHY_MDIO,
      ETH_PHY_TYPE,
      ETH_CLK_MODE
    );

    eth_initialized = true;
    to_debug(3, "Ethernet initialized");
    
    // Configure static IP if set (will be applied when link comes up)
    // Note: ETH.config() should be called after link is up, so we'll do it in run()
#endif
#endif
#endif
#endif
#endif
  }

  // Get Ethernet problem level: 0 = connected, 1 = no cable (link down), 2 = cable but no IP (link up but no connection)
  byte getProblemLevel() {
    if (!eth_initialized) {
      return 1; // Not initialized = no cable problem
    }
    
    bool linkUp = ETH.linkUp();
    IPAddress localIP = ETH.localIP();
    
    if (!linkUp) {
      return 1; // No cable - link is down
    }
    
    if (linkUp && localIP[0] == 0) {
      return 2; // Cable connected but no IP - connection problem
    }
    
    return 0; // Connected and has IP
  }
  
  void run() {
    if (!eth_initialized) {
      static unsigned long lastNotInitDebug = 0;
      if (millis() - lastNotInitDebug > 10000) { // Every 10 seconds
        lastNotInitDebug = millis();
        to_debug(3, "Ethernet not initialized yet");
      }
      return;
    }

    // Check Ethernet link status
    bool linkUp = ETH.linkUp();
    IPAddress localIP = ETH.localIP();
    
    if (linkUp) {
      // Link is up - configure static IP if needed (only once when link first comes up)
      if (!ipConfigured) {
        // Link up for the first time - configure IP if static IP is set
        if (!config.eth_use_dhcp && config.eth_ip[0] != 0) {
          // Use IPAddress directly from config (no conversion needed)
          IPAddress staticIP = config.eth_ip;
          IPAddress staticGateway = config.eth_gateway;
          IPAddress staticSubnet = config.eth_subnet;
          IPAddress staticDNS;
          
          if (config.eth_dns[0] != 0) {
            staticDNS = config.eth_dns;
          } else if (config.eth_gateway[0] != 0) {
            staticDNS = staticGateway; // Use gateway as DNS if not specified
          } else {
            staticDNS = IPAddress(0, 0, 0, 0); // No DNS
          }
          
          if (staticIP[0] != 0 && staticGateway[0] != 0 && staticSubnet[0] != 0) {
            if (ETH.config(staticIP, staticGateway, staticSubnet, staticDNS)) {
              to_debug(1, "Ethernet static IP configured", IpAddress2String(config.eth_ip));
              ipConfigured = true;
              // Wait a bit for IP to be assigned
              delay(500);
            } else {
              to_debug(2, "Ethernet static IP configuration failed");
              ipConfigured = true; // Mark as configured to avoid retrying
            }
          } else {
            to_debug(2, "Ethernet static IP configuration: invalid IP addresses");
            ipConfigured = true;
          }
        } else {
          // Using DHCP - mark as configured
          ipConfigured = true;
        }
        // Wait for IP assignment (DHCP or static) before continuing
        return;
      }
      
      if (localIP[0] != 0) {
        // Link up and has IP
        if (!ethIsConnected) {
          onEthernetConnected();
          onEthernetGotIP();
          ethIsConnected = true;
          to_debug(1, "Ethernet connected");
          to_debug(1, "IP", localIP);
          config.my_ip = IpAddress2String(localIP);
          pub_value("lip", config.my_ip);
        }
        return;
      }
    } else {
      // Link down - reset IP configuration flag
      ipConfigured = false;
    }

    // Problem: link down or no IP
    if (!linkUp) {
      // Problem level 1: No cable (link down)
      if (ethIsConnected) {
        // Was connected, but now disconnected
        onEthernetDisconnected();
        ethIsConnected = false;
        to_debug(2, "Ethernet disconnected: no cable (link down)");
      }
    } else if (linkUp && localIP[0] == 0) {
      // Problem level 2: Cable connected but no IP (connection problem)
      if (ethIsConnected) {
        // Was connected, but lost IP
        onEthernetDisconnected();
        ethIsConnected = false;
        to_debug(2, "Ethernet disconnected: lost IP address");
      }
    }
  }

  bool isConnected() {
    return ethIsConnected && ETH.linkUp();
  }

  IPAddress getIP() {
    if (ethIsConnected) {
      return ETH.localIP();
    }
    return IPAddress(0, 0, 0, 0);
  }

private:
  void onEthernetConnected() {
    // Called when Ethernet is connected
  }

  void onEthernetGotIP() {
    // Called when Ethernet gets IP address
    config.mac = ETH.macAddress();
  }

  void onEthernetDisconnected() {
    // Called when Ethernet is disconnected
  }
};

EthernetMY ethernetMulti;

#endif // ETH_PHY_TYPE
#endif // ESP32

#endif // ETHERNET_MY

