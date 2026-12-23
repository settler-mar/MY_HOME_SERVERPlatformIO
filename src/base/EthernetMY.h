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
  uint8_t attempts = 0;
  uint32_t failedAt = 0;
  bool ipConfigured = false; // Track if static IP has been configured

  void setStatusLed(bool on) {
#ifdef ETH_STATUS_LED
#ifdef ETH_STATUS_LED_INVERTED
    digitalWrite(ETH_STATUS_LED, on ? LOW : HIGH);
#else
    digitalWrite(ETH_STATUS_LED, on ? HIGH : LOW);
#endif
#endif
  }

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
#ifndef ETH_BEGIN_POWER
#define ETH_BEGIN_POWER ETH_PHY_POWER
#endif
#ifndef ETH_BEGIN_CLK_MODE
#define ETH_BEGIN_CLK_MODE ETH_CLK_MODE
#endif

#ifdef ETH_PHY_ENABLE_PIN
    pinMode(ETH_PHY_ENABLE_PIN, OUTPUT);
    digitalWrite(ETH_PHY_ENABLE_PIN, HIGH);
    delay(500);
#endif

    // Power pin handling - set power pin before ETH.begin() if needed
#ifndef ETH_PHY_ENABLE_PIN
    if (ETH_PHY_POWER >= 0) {
      pinMode(ETH_PHY_POWER, OUTPUT);
#ifdef ETH_PHY_PROBE
      // Visible reset sequence so a multimeter can confirm the pin actually
      // moves: LOW 2 s -> HIGH 2 s -> LOW 2 s -> HIGH. Expected: ~0 V / ~3.3 V.
      to_debug(1, String("PHY probe: driving GPIO") + ETH_PHY_POWER + " LOW (2s)");
      digitalWrite(ETH_PHY_POWER, LOW);  delay(2000);
      to_debug(1, String("PHY probe: driving GPIO") + ETH_PHY_POWER + " HIGH (2s)");
      digitalWrite(ETH_PHY_POWER, HIGH); delay(2000);
      to_debug(1, String("PHY probe: driving GPIO") + ETH_PHY_POWER + " LOW (2s)");
      digitalWrite(ETH_PHY_POWER, LOW);  delay(2000);
      to_debug(1, String("PHY probe: driving GPIO") + ETH_PHY_POWER + " HIGH (hold)");
#endif
      digitalWrite(ETH_PHY_POWER, HIGH);
      // JL1101 on DT-R002 needs ~250 ms for its internal LDO/PLL to settle
      // before MDIO becomes reliable; shorter delay produces a PHY that
      // negotiates a link but refuses to transmit frames.
      delay(500);
    }
#endif

#ifdef ETH_PHY_PROBE
    // REF_CLK sniff on the RMII clock pin. With a live LAN8720 and
    // ETH_CLOCK_GPIO0_IN this pin toggles at 50 MHz, so 1000 random digitalRead
    // samples give roughly half ones and many transitions. 0 or 1000 ones with
    // zero transitions means no clock — PHY or its 25 MHz crystal is dead,
    // and no software change can recover MDIO.
    {
      const int clk_pin = 0;
      pinMode(clk_pin, INPUT);
      int ones = 0, transitions = 0, prev = digitalRead(clk_pin);
      for (int i = 0; i < 1000; i++) {
        int v = digitalRead(clk_pin);
        if (v) ones++;
        if (v != prev) transitions++;
        prev = v;
      }
      to_debug(1, String("REF_CLK probe GPIO") + clk_pin +
                   " ones=" + ones + "/1000 transitions=" + transitions +
                   " (healthy ~400-600 ones, many transitions)");
    }
#endif

#ifdef ETH_STATUS_LED
    pinMode(ETH_STATUS_LED, OUTPUT);
    setStatusLed(false);
#endif
    beginEthernet();
#endif
#endif
#endif
#endif
#endif
  }

private:
  void beginEthernet() {
#if defined(ETH_PHY_ADDR) && defined(ETH_PHY_MDC) && defined(ETH_PHY_MDIO) && defined(ETH_CLK_MODE)
    ++attempts;
    // Initialize Ethernet
    // Core 3: ETH.begin(type, phy_addr, mdc, mdio, power, clk_mode)
    to_debug(1, String("ETH.begin PHY type=") + String((int)ETH_PHY_TYPE) +
                 " addr=" + String(ETH_PHY_ADDR) +
                 " mdc=" + String(ETH_PHY_MDC) +
                 " mdio=" + String(ETH_PHY_MDIO) +
                 " pwr=" + String(ETH_BEGIN_POWER) +
                 " clk=" + String((int)ETH_BEGIN_CLK_MODE));
    eth_initialized = ETH.begin(
      (eth_phy_type_t)ETH_PHY_TYPE,
      ETH_PHY_ADDR,
      ETH_PHY_MDC,
      ETH_PHY_MDIO,
      ETH_BEGIN_POWER,
      ETH_BEGIN_CLK_MODE
    );

    if (!eth_initialized) {
      to_debug(1, "ETH.begin returned FAIL");
      // A partially installed driver must not be started twice.
      if (ETH.handle()) {
        attempts = 3;
      } else {
        ETH.end();
      }
      failedAt = millis();
      return;
    }
    to_debug(1, "ETH.begin returned OK");
    to_debug(1, String("ETH MAC=") + ETH.macAddress());
    to_debug(3, "Ethernet initialized");

    // Apply static configuration immediately after ETH.begin(). Some LAN8720
    // boards report link-up before the interface is ready to accept frames.
    if (!config.eth_use_dhcp && config.eth_ip[0] != 0 &&
        config.eth_gateway[0] != 0 && config.eth_subnet[0] != 0) {
      IPAddress staticDNS = config.eth_dns[0] != 0 ? config.eth_dns : config.eth_gateway;
      if (ETH.config(config.eth_ip, config.eth_gateway, config.eth_subnet, staticDNS)) {
        ipConfigured = true;
        to_debug(1, "Ethernet static IP configured", IpAddress2String(config.eth_ip));
      } else {
        to_debug(2, "Ethernet static IP configuration failed");
      }
    }
#endif
  }

public:
  bool ensureInitialized() {
    // Do not repeat the power sequence or delay the loop between attempts.
    if (!eth_initialized && attempts && attempts < 3 && millis() - failedAt >= 5000)
      beginEthernet();
    return eth_initialized;
  }

  // 0 = connected, 1 = link down, 2 = no IP, 3 = driver init failed.
  byte getProblemLevel() {
    if (!eth_initialized) {
      return 3;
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
    if (!ensureInitialized()) return;

    // Check Ethernet link status
    bool linkUp = ETH.linkUp();
    IPAddress localIP = ETH.localIP();
    setStatusLed(linkUp);

    static bool hasLastStatus = false;
    static bool prevLink = false;
    static bool prevDhcp = false;
    static IPAddress prevLocalIP(0, 0, 0, 0);
    static IPAddress prevConfigIP(0, 0, 0, 0);
    if (!hasLastStatus || linkUp != prevLink || localIP != prevLocalIP ||
        config.eth_use_dhcp != prevDhcp || config.eth_ip != prevConfigIP) {
      hasLastStatus = true;
      prevLink = linkUp;
      prevDhcp = config.eth_use_dhcp;
      prevLocalIP = localIP;
      prevConfigIP = config.eth_ip;
      to_debug(1, String("ETH status link=") + (linkUp ? "UP" : "DOWN") +
                   " ip=" + IpAddress2String(localIP) +
                   " spd=" + String(ETH.linkSpeed()) +
                   " fd=" + String(ETH.fullDuplex() ? 1 : 0) +
                   " dhcp=" + String(config.eth_use_dhcp ? 1 : 0) +
                   " cfgIP=" + IpAddress2String(config.eth_ip));
    }
    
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
