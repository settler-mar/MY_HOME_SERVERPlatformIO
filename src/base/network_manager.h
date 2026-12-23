#ifndef NETWORK_MANAGER_H
#define NETWORK_MANAGER_H

// Include config.h first to get enum definitions (PRESSURE_TXT is protected by guard)
#include "base/config.h"
#include "base/net_helper.h"

#ifdef ESP32
#ifdef ETH_PHY_TYPE
#include "base/EthernetMY.h"
// ethernetMulti is defined in EthernetMY.h
#endif
#endif

#ifdef ETHERNET_ONLY

void networkManager_init()
{
  ethernetMulti.init();
  set_host(config.hostname);
  config.network_priority = NETWORK_PRIORITY_ETH_ONLY;
}

bool networkManager_connected = false;

bool networkManager_run()
{
  ethernetMulti.run();
  networkManager_connected = ethIsConnected;
  config.net_main_state = ethIsConnected ? NETWORK_MAIN_ETH : NETWORK_MAIN_NONE;
  return networkManager_connected;
}

#else

// Forward declarations
void to_debug(int lavel, String txt, String param);
void to_debug(int lavel, String txt);
String networkPriorityToString(NetworkPriority p);
extern struct Config_srtuct config;
extern WiFiMultiMY wifiMulti;
extern bool wifiIsConnected;
extern bool ethIsConnected;

/**
 * Initialize network connections based on network priority
 * Called from setup()
 */
void networkManager_init()
{
#ifdef ESP32
#ifdef ETH_PHY_TYPE
  // Initialize Ethernet if enabled
  ethernetMulti.init();
#endif
#endif

#ifdef NETWORK_WIFI_AND_ETHERNET
  // The dual-interface profile has one fixed policy: Ethernet first, WiFi fallback.
  config.network_priority = NETWORK_PRIORITY_ETH;
  to_debug(2, "Network Priority: ETH - waiting for Ethernet connection");
#else
  // Check network priority and configure networks accordingly
  if (config.network_priority == NETWORK_PRIORITY_WIFI_ONLY)
  {
    // WiFi only - disable Ethernet
    #ifdef ESP32
    #ifdef ETH_PHY_TYPE
    // Ethernet already initialized, but won't be used
    #endif
    #endif
    wifiMulti.set_mode(WIFI_STA);
  }
  else if (config.network_priority == NETWORK_PRIORITY_ETH_ONLY)
  {
    // Ethernet only - disable WiFi
    WiFi.mode(WIFI_OFF);
  }
  else if (config.network_priority == NETWORK_PRIORITY_ETH)
  {
    // Priority Ethernet - don't start WiFi yet, wait for Ethernet check in loopDo()
    // WiFi will be started in loopDo() if Ethernet is not connected
    to_debug(2, "Network Priority: ETH - waiting for Ethernet connection");
  }
  else
  {
    // ALL, WIFI - enable WiFi STA mode
    // Priority logic will be handled in loopDo()
    wifiMulti.set_mode(WIFI_STA);
  }
#endif

#ifdef ESP32
#ifdef ETH_PHY_TYPE
  // Print network priority mode in debug
  to_debug(3, "Network Priority", networkPriorityToString(config.network_priority));
#endif
#endif
}

// Global variable to store network connection status
bool networkManager_connected = false;

/**
 * Run network connections and check connection status
 * Called cyclically from loop() regardless of core count
 * Updates global networkManager_connected variable
 * Returns true if at least one required network is connected
 */
bool networkManager_run()
{
  bool connected = false;
#ifdef ESP32
#ifdef ETH_PHY_TYPE
  // Network priority logic
#ifdef NETWORK_WIFI_AND_ETHERNET
  const NetworkPriority priority = NETWORK_PRIORITY_ETH;
#elif defined(NETWORK_WIFI_ONLY)
  const NetworkPriority priority = NETWORK_PRIORITY_WIFI_ONLY;
#else
  NetworkPriority priority = config.network_priority;
#endif
  
  if (priority == NETWORK_PRIORITY_WIFI_ONLY)
  {
    // WiFi only - don't run Ethernet
    wifiMulti.run();
    connected = wifiIsConnected;
  }
  else if (priority == NETWORK_PRIORITY_ETH_ONLY)
  {
    // Ethernet only - don't run WiFi
    if (WiFi.getMode() != WIFI_OFF)
    {
      WiFi.disconnect();
      WiFi.mode(WIFI_OFF);
    }
    ethernetMulti.run();
    connected = ethIsConnected;
  }
  else if (priority == NETWORK_PRIORITY_ALL)
  {
    // Both networks work together
    ethernetMulti.run();
    wifiMulti.run();
    connected = wifiIsConnected || ethIsConnected;
  }
  else if (priority == NETWORK_PRIORITY_WIFI)
  {
    // Priority WiFi, fallback to Ethernet
    wifiMulti.run();
    // Update main network state
    if (wifiIsConnected)
    {
      config.net_main_state = NETWORK_MAIN_WIFI;
    }
    // If WiFi is not connected, try Ethernet
    if (!wifiIsConnected)
    {
      ethernetMulti.run();
      // Update main network state - Ethernet is active as fallback
      if (ethIsConnected)
      {
        config.net_main_state = NETWORK_MAIN_ETH;
      }
      else
      {
        config.net_main_state = NETWORK_MAIN_NONE;
      }
    }
    connected = wifiIsConnected || ethIsConnected;
  }
  else if (priority == NETWORK_PRIORITY_ETH)
  {
    // Priority Ethernet, fallback to WiFi
    ethernetMulti.run();
    
    // Get Ethernet problem level: 0 = connected, 1 = no cable, 2 = cable but no IP, 3 = driver init failed
    byte problemLevel = ethernetMulti.getProblemLevel();
    
    // Log problem status only when it changes (connected status is logged in EthernetMY.h)
    static byte lastReportedProblemLevel = 255; // Initialize to invalid value
    if (lastReportedProblemLevel != problemLevel && problemLevel != 0) {
      lastReportedProblemLevel = problemLevel;
      if (problemLevel == 1) {
        to_debug(2, "Ethernet status: No cable (link down)");
      } else if (problemLevel == 2) {
        to_debug(2, "Ethernet status: Cable connected but no IP (connection problem)");
      } else if (problemLevel == 3) {
        to_debug(2, "Ethernet status: Driver init failed");
      }
    }
    if (problemLevel == 0 && lastReportedProblemLevel != 0) {
      lastReportedProblemLevel = 0; // Reset to track next problem
    }
    
    // Give Ethernet time to connect before starting WiFi fallback
    static unsigned long ethernetWaitStart = 0;
    static bool wifiFallbackStarted = false;
    static byte lastProblemLevel = 0;
    
    if (ethIsConnected)
    {
      // Ethernet is connected - update main network state
      config.net_main_state = NETWORK_MAIN_ETH;
      // Disable WiFi if enabled
      if (WiFi.getMode() != WIFI_OFF)
      {
        // Ethernet is active again: stop the fallback radio even if WiFi was
        // still connecting, so both interfaces never remain active together.
        to_debug(2, "Ethernet connected - disconnecting WiFi");
        WiFi.disconnect();
        WiFi.mode(WIFI_OFF);
      }
      wifiFallbackStarted = false;
      ethernetWaitStart = 0; // Reset timer
      lastProblemLevel = 0;
      connected = true;
    }
    else
    {
      // Ethernet not connected yet - check problem level and use appropriate timeout
      if (ethernetWaitStart == 0 || lastProblemLevel != problemLevel)
      {
        // Start/reset waiting timer when problem level changes
        ethernetWaitStart = millis();
        lastProblemLevel = problemLevel;
        
        // Timeout will be used below, no need to log here
      }
      
      // Use appropriate timeout based on problem level
      int timeoutSeconds = (problemLevel == 1 || problemLevel == 3) ? config.eth_timeout_no_cable : config.eth_timeout_no_ip;
      unsigned long waitTime = millis() - ethernetWaitStart;
      unsigned long timeoutMs = timeoutSeconds * 1000;
      
      if (waitTime > timeoutMs && !wifiFallbackStarted)
      {
        // Ethernet not connected after timeout - start WiFi fallback
        String problemDesc = problemLevel == 3 ? "driver init failed" :
                             problemLevel == 1 ? "no cable" : "no IP";
        to_debug(2, "Ethernet not connected - starting WiFi fallback", problemDesc);
        wifiFallbackStarted = true;
        if (WiFi.getMode() != WIFI_STA && WiFi.getMode() != WIFI_AP_STA)
        {
          wifiMulti.set_mode(WIFI_STA);
        }
      }
      
      // If WiFi fallback has been started, run it
      if (wifiFallbackStarted)
      {
        wifiMulti.run();
        // Update main network state - WiFi is active as fallback
        if (wifiIsConnected)
        {
          config.net_main_state = NETWORK_MAIN_WIFI;
        }
        else
        {
          config.net_main_state = NETWORK_MAIN_NONE;
        }
      }
      else
      {
        // Waiting for Ethernet - no main network yet
        config.net_main_state = NETWORK_MAIN_NONE;
      }
      connected = wifiIsConnected || ethIsConnected;
    }
  }
  else
  {
    // Default: try both
    ethernetMulti.run();
    wifiMulti.run();
    connected = wifiIsConnected || ethIsConnected;
  }
#else
  wifiMulti.run();
  connected = wifiIsConnected;
#endif
#else
  wifiMulti.run();
  connected = wifiIsConnected;
#endif
  
  // Update global connection status
  networkManager_connected = connected;
  return connected;
}

#endif // ETHERNET_ONLY

#endif // NETWORK_MANAGER_H
