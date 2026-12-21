#ifndef CONF_CPP
#define CONF_CPP

#include "storage_stats.h"
#ifndef MY_JSON_FILE_HELPERS
#define MY_JSON_FILE_HELPERS
inline bool loadJsonFile(const String& path, JsonDocument& json)
{
  const String candidates[2] = {path, path + ".bak"};
  for (uint8_t i = 0; i < 2; i++)
  {
    if (!FileFS.exists(candidates[i]))
      continue;
    File file = FileFS.open(candidates[i], "r");
    if (!file)
      continue;
    json.clear();
    DeserializationError error = deserializeJson(json, file);
    file.close();
    if (!error && !json.isNull())
      return true;
  }
  return false;
}

// Compare the serialized stream without building a second JSON document.
class JsonFileComparison {
  File& file;
  char buffer[128];
  size_t offset = 0, available = 0, remaining;
public:
  bool equal = true;
  JsonFileComparison(File& source, size_t length) : file(source), remaining(length) {}
  size_t write(uint8_t value) { return write(&value, 1); }
  size_t write(const uint8_t* data, size_t count) {
    size_t done = 0;
    while (equal && done < count) {
      if (offset == available) {
        available = remaining < sizeof(buffer) ? remaining : sizeof(buffer);
        if (!available || file.readBytes(buffer, available) != available) {
          equal = false;
          break;
        }
        remaining -= available;
        offset = 0;
      }
      size_t part = available - offset;
      if (part > count - done) part = count - done;
      equal = !memcmp(buffer + offset, data + done, part);
      done += part;
      offset += part;
    }
    return done;
  }
};

inline bool matchesJsonFile(const String& path, JsonDocument& json, size_t length) {
  File file = FileFS.open(path, "r");
  if (!file || file.size() != length)
    return false;
  JsonFileComparison comparison(file, length);
  return serializeJson(json, comparison) == length && comparison.equal;
}

inline bool saveJsonFileAtomic(const String& path, JsonDocument& json, StorageGroup group = StorageOther,
                               bool preserveBackup = false)
{
  StorageWrite stats(group);
  const size_t expected = measureJson(json);
  if (json.overflowed() || expected <= 2 || !path.length())
    return false;
  if (group == StorageHeating && matchesJsonFile(path, json, expected)) {
    stats.skip();
    return true;
  }
  const String temp = path + ".tmp";
  const String backup = path + ".bak";
  if (temp.length() != path.length() + 4 || backup.length() != path.length() + 4)
    return false;
  File file = FileFS.open(temp, "w");
  if (!file)
    return false;
  const size_t written = serializeJson(json, file);
  stats.bytes(written, expected);
  file.flush();
  file.close();
  if (written != expected || (group == StorageHeating && !matchesJsonFile(temp, json, expected)))
  {
    FileFS.remove(temp);
    return false;
  }
  const bool hadPrimary = !preserveBackup && FileFS.exists(path);
  if (hadPrimary)
  {
    FileFS.remove(backup);
    stats.renameAttempt();
    if (!FileFS.rename(path, backup))
    {
      FileFS.remove(temp);
      return false;
    }
  }
  stats.renameAttempt();
  if (!FileFS.rename(temp, path))
  {
    if (hadPrimary) {
      stats.renameAttempt();
      FileFS.rename(backup, path);
    }
    FileFS.remove(temp);
    return false;
  }
  stats.success();
  return true;
}
#endif

// Network priority conversion functions
NetworkPriority stringToNetworkPriority(const String& s) {
  if (s == "ALL") return NETWORK_PRIORITY_ALL;
  if (s == "WIFI") return NETWORK_PRIORITY_WIFI;
  if (s == "ETH") return NETWORK_PRIORITY_ETH;
  if (s == "WIFI_ONLY") return NETWORK_PRIORITY_WIFI_ONLY;
  if (s == "ETH_ONLY") return NETWORK_PRIORITY_ETH_ONLY;
  return NETWORK_PRIORITY_ALL; // Default
}

String networkPriorityToString(NetworkPriority p) {
  switch (p) {
    case NETWORK_PRIORITY_ALL: return "ALL";
    case NETWORK_PRIORITY_WIFI: return "WIFI";
    case NETWORK_PRIORITY_ETH: return "ETH";
    case NETWORK_PRIORITY_WIFI_ONLY: return "WIFI_ONLY";
    case NETWORK_PRIORITY_ETH_ONLY: return "ETH_ONLY";
    default: return "ALL";
  }
}

#ifdef ESP32
#ifdef ETH_PHY_TYPE
#ifdef ETH_DEFAULT_IP_FROM_MAC
IPAddress ethernetDefaultIp() {
#ifdef ETH_PRIMARY_DEVICE_MAC
  // Some ESP32 Ethernet configurations expose the Ethernet MAC (Wi-Fi MAC + 3)
  // through the efuse helper. Accept both forms for stable board identity.
  const uint64_t efuseMac = ESP.getEfuseMac();
  if (efuseMac == ETH_PRIMARY_DEVICE_MAC ||
      efuseMac == (ETH_PRIMARY_DEVICE_MAC + 3ULL)
#ifdef ETH_PRIMARY_DEVICE_CHIP_ID
      || getChipId() == String(ETH_PRIMARY_DEVICE_CHIP_ID)
#endif
      ) {
    return IPAddress(ETH_PRIMARY_DEVICE_IP);
  }
#endif
  const uint8_t host = ETH_DEFAULT_IP_FROM_MAC +
                       (uint8_t)(ESP.getEfuseMac() % (255 - ETH_DEFAULT_IP_FROM_MAC));
  return IPAddress(192, 168, 1, host);
}
#endif
#endif
#endif

void defaultConfig()
{

#ifdef MQTT_CLIENT
  config.mqtt_user = "";
  config.mqtt_pass = "";
  config.mqtt_server = MQTT_SERVER_DEFAULT;
  config.mqtt_topic_on_connect = "myhome/connected";
#endif

  config.name = "ESP";

  config.temp_interval = 10;
  config.update_dir = "http://192.168.0.78:1881/update";
  config.update_file = CONFIG_FILE;
  config.rssi = "0";
  config.hostname = GetNmName(); // WiFi.hostname();
#ifdef ESP32
#ifdef ETH_PHY_TYPE
  // If Ethernet is enabled, default to ETH priority (Ethernet priority, WiFi fallback)
#ifdef NETWORK_PRIORITY_DEFAULT
  config.network_priority = NETWORK_PRIORITY_DEFAULT;
#else
  config.network_priority = NETWORK_PRIORITY_ETH;
#endif
  // Main network state - initially none (will be updated during runtime)
  config.net_main_state = NETWORK_MAIN_NONE;
  // Ethernet timeout delays (in seconds)
  config.eth_timeout_no_cable = 5;   // Wait 5 seconds for cable connection (link down)
  config.eth_timeout_no_ip = 10;     // Wait 10 seconds for IP when cable connected (link up but no IP)
  // Ethernet IP configuration - use defaults from hkl_ea8.h if defined, otherwise DHCP
#ifdef ETH_DEFAULT_IP_FROM_MAC
  config.eth_ip = ethernetDefaultIp();
  config.eth_gateway = IPAddress(ETH_DEFAULT_GATEWAY);
  config.eth_subnet = IPAddress(ETH_DEFAULT_SUBNET);
  config.eth_dns = IPAddress(ETH_DEFAULT_DNS);
  config.eth_use_dhcp = false;
#elif defined(ETH_DEFAULT_IP)
  // Use static IP from hkl_ea8.h if defined (macros are comma-separated numbers)
  config.eth_ip = IPAddress(ETH_DEFAULT_IP);
  config.eth_gateway = IPAddress(ETH_DEFAULT_GATEWAY);
  config.eth_subnet = IPAddress(ETH_DEFAULT_SUBNET);
  config.eth_dns = IPAddress(ETH_DEFAULT_DNS);
  config.eth_use_dhcp = (config.eth_ip[0] == 0); // Use DHCP if IP is 0.0.0.0
#else
  // No default IP defined - use DHCP
  config.eth_use_dhcp = true;        // Use DHCP by default
  config.eth_ip = IPAddress(0, 0, 0, 0);      // 0.0.0.0 = use DHCP
  config.eth_gateway = IPAddress(0, 0, 0, 0);
  config.eth_subnet = IPAddress(0, 0, 0, 0);
  config.eth_dns = IPAddress(0, 0, 0, 0);
#endif
#else
  config.network_priority = NETWORK_PRIORITY_ALL;
#endif
#else
  config.network_priority = NETWORK_PRIORITY_ALL;
#endif

#ifdef ESP_auth_def
  config.www_login = "admin";
  config.www_password = "admin";
#endif
  /*
  config.ssid = WIFI_SSID;
  config.password = WIFI_PASSWORD;
  config.mqtt_server = "192.168.0.78";
  config.mqtt_user = "";
  config.mqtt_pass = "";
  config.name = MQTT_NAME;
  config.temp_interval=10;
  config.update_dir = UPDATE_DIR;
  config.update_file=UPDATE_FILE;
  config.www_login = WWW_LOGIN;
  config.www_password=WWW_PASS;
   */
  return;
}

#ifndef ETHERNET_ONLY
void saveConfigWiFi()
{
  File configFile = FileFS.open("/config/wifi.jsonl", "w");

  for (int i = 0; i < wifi_cnt; i++)
  {
    DynamicJsonDocument root(128);

    root["ssid"] = wifi_cfg[i].ssid;
    root["password"] = wifi_cfg[i].password;

    serializeJson(root, configFile);
    configFile.println();
  }
}
#endif

void saveConfig()
{
  {
    DynamicJsonDocument configJSON(1024);
    configJSON["name"] = config.name;
    configJSON["hostname"] = config.hostname;
    configJSON["temp_interval"] = config.temp_interval;
    configJSON["update_dir"] = config.update_dir;
    configJSON["update_file"] = config.update_file;
    configJSON["network_priority"] = networkPriorityToString(config.network_priority);
#ifdef ESP32
#ifdef ETH_PHY_TYPE
    configJSON["eth_timeout_no_cable"] = config.eth_timeout_no_cable;
    configJSON["eth_timeout_no_ip"] = config.eth_timeout_no_ip;
    // Save IP addresses as strings in JSON
    configJSON["eth_ip"] = (config.eth_ip[0] == 0) ? "" : IpAddress2String(config.eth_ip);
    configJSON["eth_gateway"] = (config.eth_gateway[0] == 0) ? "" : IpAddress2String(config.eth_gateway);
    configJSON["eth_subnet"] = (config.eth_subnet[0] == 0) ? "" : IpAddress2String(config.eth_subnet);
    configJSON["eth_dns"] = (config.eth_dns[0] == 0) ? "" : IpAddress2String(config.eth_dns);
#endif
#endif

    File configFile = FileFS.open("/config/main.json", "w");
    if (!configFile)
    {
      to_debug(3, "Failed to open config file for writing");
      return;
    }
    serializeJson(configJSON, configFile);
  }

#ifdef MQTT_CLIENT
  {
    DynamicJsonDocument configJSON(256);
    configJSON["mqtt_server"] = config.mqtt_server;
    configJSON["mqtt_user"] = config.mqtt_user;
    configJSON["mqtt_pass"] = config.mqtt_pass;
    configJSON["mqtt_topic_on_connect"] = config.mqtt_topic_on_connect;

    File configFile = FileFS.open("/config/mqtt.json", "w");
    if (!configFile)
    {
      to_debug(3, "Failed to open config file for writing");
      return;
    }
    serializeJson(configJSON, configFile);
  }
#endif

#ifdef ESP_auth_def
  {
    DynamicJsonDocument configJSON(256);
    configJSON["www_login"] = config.www_login;
    configJSON["www_password"] = config.www_password;

    File configFile = FileFS.open("/config/user.json", "w");
    if (!configFile)
    {
      to_debug(3, "Failed to open config file for writing");
      return;
    }
    serializeJson(configJSON, configFile);
  }
#endif

  to_debug(3, "Save config fo file");
}

void loadConfigMain()
{
  String path = "/config/main.json";
  File configFile = FileFS.open(path, "r");
  if (!configFile)
  {
    to_debug(3, "Failed to open config file");
    return;
  }
  DynamicJsonDocument configJSON(1024);
  DeserializationError error = deserializeJson(configJSON, configFile);

  if (error)
  {
    to_debug(3, "Failed to parse config file", error.c_str());
    return;
  }
  config.name = clearString(configJSON["name"]);
  loadStr(config.hostname, "hostname", configJSON);
  config.hostname = clearString(config.hostname);
  config.temp_interval = StringToInt(configJSON["temp_interval"]);
  config.update_dir = clearString(configJSON["update_dir"]);
  config.update_file = clearString(configJSON["update_file"]);
  String network_priority_str;
  loadStr(network_priority_str, "network_priority", configJSON);
#ifdef NETWORK_ETHERNET_ONLY
  config.network_priority = NETWORK_PRIORITY_ETH_ONLY;
#elif defined(NETWORK_WIFI_AND_ETHERNET)
  config.network_priority = NETWORK_PRIORITY_ETH;
#elif defined(NETWORK_WIFI_ONLY)
  config.network_priority = NETWORK_PRIORITY_WIFI_ONLY;
#else
  if (network_priority_str == "") {
    // Set default based on Ethernet support
#ifdef ESP32
#ifdef ETH_PHY_TYPE
#ifdef NETWORK_PRIORITY_DEFAULT
    config.network_priority = NETWORK_PRIORITY_DEFAULT;
#else
    config.network_priority = NETWORK_PRIORITY_ETH; // Default to ETH priority if Ethernet is enabled
#endif
#else
    config.network_priority = NETWORK_PRIORITY_ALL;
#endif
#else
    config.network_priority = NETWORK_PRIORITY_ALL;
#endif
  } else {
    config.network_priority = stringToNetworkPriority(network_priority_str);
  }
#endif
#ifdef ESP32
#ifdef ETH_PHY_TYPE
  // Load Ethernet timeout delays
  config.eth_timeout_no_cable = StringToInt(configJSON["eth_timeout_no_cable"]);
  if (config.eth_timeout_no_cable <= 0) {
    config.eth_timeout_no_cable = 5; // Default: 5 seconds
  }
  config.eth_timeout_no_ip = StringToInt(configJSON["eth_timeout_no_ip"]);
  if (config.eth_timeout_no_ip <= 0) {
    config.eth_timeout_no_ip = 10; // Default: 10 seconds
  }
  // Load Ethernet IP configuration (from JSON strings to IPAddress)
  String eth_ip_str, eth_gateway_str, eth_subnet_str, eth_dns_str;
  loadStr(eth_ip_str, "eth_ip", configJSON);
  loadStr(eth_gateway_str, "eth_gateway", configJSON);
  loadStr(eth_subnet_str, "eth_subnet", configJSON);
  loadStr(eth_dns_str, "eth_dns", configJSON);
  
  // Convert strings to IPAddress
  if (eth_ip_str != "") {
    config.eth_ip = StringToIp(eth_ip_str);
  } else {
    config.eth_ip = IPAddress(0, 0, 0, 0);
  }
  if (eth_gateway_str != "") {
    config.eth_gateway = StringToIp(eth_gateway_str);
  } else {
    config.eth_gateway = IPAddress(0, 0, 0, 0);
  }
  if (eth_subnet_str != "") {
    config.eth_subnet = StringToIp(eth_subnet_str);
  } else {
    config.eth_subnet = IPAddress(0, 0, 0, 0);
  }
  if (eth_dns_str != "") {
    config.eth_dns = StringToIp(eth_dns_str);
  } else {
    config.eth_dns = IPAddress(0, 0, 0, 0);
  }
  
  // If IP settings are empty/zero, use defaults from hkl_ea8.h
  if (config.eth_ip[0] == 0 && config.eth_gateway[0] == 0 && config.eth_subnet[0] == 0) {
#ifdef ETH_DEFAULT_IP_FROM_MAC
    config.eth_ip = ethernetDefaultIp();
    config.eth_gateway = IPAddress(ETH_DEFAULT_GATEWAY);
    config.eth_subnet = IPAddress(ETH_DEFAULT_SUBNET);
    config.eth_dns = IPAddress(ETH_DEFAULT_DNS);
    config.eth_use_dhcp = false;
#elif defined(ETH_DEFAULT_IP)
    config.eth_ip = IPAddress(ETH_DEFAULT_IP);
    config.eth_gateway = IPAddress(ETH_DEFAULT_GATEWAY);
    config.eth_subnet = IPAddress(ETH_DEFAULT_SUBNET);
    config.eth_dns = IPAddress(ETH_DEFAULT_DNS);
    config.eth_use_dhcp = (config.eth_ip[0] == 0); // Use DHCP if IP is 0.0.0.0
#else
    config.eth_use_dhcp = true; // Use DHCP if no defaults defined
    config.eth_ip = IPAddress(0, 0, 0, 0);
    config.eth_gateway = IPAddress(0, 0, 0, 0);
    config.eth_subnet = IPAddress(0, 0, 0, 0);
    config.eth_dns = IPAddress(0, 0, 0, 0);
#endif
  } else {
    // Determine if using DHCP (if IP is 0.0.0.0, use DHCP)
    config.eth_use_dhcp = (config.eth_ip[0] == 0);
#ifdef ETH_DEFAULT_IP_FROM_MAC
    // Migrate the old shared default once; explicit non-default IPs stay untouched.
    const String legacyDefaultIp = String("192.168.1.") + String(ETH_DEFAULT_IP_FROM_MAC);
    const bool wasSharedDefault = eth_ip_str == legacyDefaultIp ||
                                   eth_ip_str == "192.168.1.201" ||
                                   eth_ip_str == "192.168.1.227";
    if (wasSharedDefault) {
      IPAddress autoIp = ethernetDefaultIp();
      if (autoIp != config.eth_ip) {
        config.eth_ip = autoIp;
        config.eth_use_dhcp = false;
        saveConfig();
        to_debug(2, "Migrated shared Ethernet IP", IpAddress2String(config.eth_ip));
      }
    }
#ifdef ETH_PRIMARY_DEVICE_MAC
    // Repair the known master after it retained the slave address.
    const uint64_t efuseMac = ESP.getEfuseMac();
    if ((efuseMac == ETH_PRIMARY_DEVICE_MAC ||
         efuseMac == (ETH_PRIMARY_DEVICE_MAC + 3ULL)
#ifdef ETH_PRIMARY_DEVICE_CHIP_ID
         || getChipId() == String(ETH_PRIMARY_DEVICE_CHIP_ID)
#endif
         ) &&
        config.eth_ip != ethernetDefaultIp()) {
      config.eth_ip = ethernetDefaultIp();
      config.eth_use_dhcp = false;
      saveConfig();
      to_debug(2, "Migrated master Ethernet IP", IpAddress2String(config.eth_ip));
    }
#endif
#endif
  }
#endif
#endif
}

#ifdef MQTT_CLIENT
void loadConfigMQTT()
{
  String path = "/config/mqtt.json";
  File configFile = FileFS.open(path, "r");
  if (!configFile)
  {
    to_debug(3, "Failed to open mqtt config file");
  }
  else
  {
    DynamicJsonDocument configJSON(256);
    DeserializationError error = deserializeJson(configJSON, configFile);

    if (error)
    {
      to_debug(3, "Failed to parse mqtt config file", error.c_str());
    }
    else
    {
      config.mqtt_user = clearString(configJSON["mqtt_user"]);
      config.mqtt_pass = clearString(configJSON["mqtt_pass"]);
      config.mqtt_server = clearString(configJSON["mqtt_server"]);
      config.mqtt_topic_on_connect = clearString(configJSON["mqtt_topic_on_connect"]);
    }
  }
}
#endif

#ifdef ESP_auth_def
void loadConfigAuth()
{
  String path = "/config/user.json";
  File configFile = FileFS.open(path, "r");
  if (!configFile)
  {
    to_debug(3, "Failed to open user config file");
  }
  else
  {
    DynamicJsonDocument configJSON(256);
    DeserializationError error = deserializeJson(configJSON, configFile);

    if (error)
    {
      to_debug(3, "Failed to parse user config file", error.c_str());
    }
    else
    {
      config.www_login = StringToCharH(configJSON["www_login"].as<String>());
      config.www_password = StringToCharH(configJSON["www_password"].as<String>());

      if (String(config.www_login).length() < 3)
        config.www_login = "admin";
      if (String(config.www_password).length() < 3)
        config.www_password = "admin";

      to_debug();
      to_debug(3, "WWW login:");
      to_debug(3, "user: ", config.www_login);
      to_debug(3, "password: ", config.www_password);
    }
  }
}
#endif

#ifndef ETHERNET_ONLY
void loadConfigWIFI()
{
  wifi_cnt = 0;
  String path = "/config/wifi.jsonl";
  File configFile = FileFS.open(path, "r");
  if (!configFile)
  {
    // wifiMulti.addAP(wifi_ssid, wifi_password);
    debug_mode = true;
    to_debug(3, "Failed to open wifi config file");
  }
  else
  {
    while (configFile.available())
    {
      String line = configFile.readStringUntil('\n');
      DynamicJsonDocument configJSON(256);
      deserializeJson(configJSON, line);

      if (configJSON.isNull())
      {
        to_debug(3, "Failed to parse wifi config line file");
      }
      else
      {
        if (wifi_cnt >= WIFI_CONFIG_MAX)
        {
          to_debug(2, "Too many WiFi networks in config", String(WIFI_CONFIG_MAX));
          break;
        }
        wifi_cfg[wifi_cnt].ssid = configJSON["ssid"].as<String>();
        wifi_cfg[wifi_cnt].password = configJSON["password"].as<String>();
        wifi_cnt++;
      }
    }
  }
}
#endif

bool loadConfig()
{
  to_debug(3, "Load config file");
  defaultConfig();

  loadConfigMain();
#ifdef MQTT_CLIENT
  loadConfigMQTT();
#endif

#ifdef ESP_auth_def
  loadConfigAuth();
#endif

#ifndef ETHERNET_ONLY
  loadConfigWIFI();
#endif
  to_debug(3, "Load config file successfully");
  return true;
}

void main_config()
{
  // Flag to indicate if reboot is needed after sending response (for Ethernet IP changes)
  bool rebootAfterResponse = false;

#ifdef MQTT_CLIENT
  if (server.hasArg("mqtt_server"))
  {
    config.mqtt_server = server.arg("mqtt_server");
    config.mqtt_user = clearString(server.arg("mqtt_user"));
    config.mqtt_pass = clearString(server.arg("mqtt_pass"));
    config.mqtt_topic_on_connect = clearString(server.arg("mqtt_topic_on_connect"));
    saveConfig();
  }
#endif

#ifndef ETHERNET_ONLY
  if (server.hasArg("network") || server.hasArg("network[]"))
  {
    byte ssid_cnt = 0;
    byte pass_cnt = 0;
    for (uint8_t i = 0; i < server.args(); i++)
    {
      if ((server.argName(i) == "network") || (server.argName(i) == "network[]"))
      {
        if (ssid_cnt < WIFI_CONFIG_MAX)
        {
          wifi_cfg[ssid_cnt].ssid = (String)server.arg(i);
          ssid_cnt++;
        }
      }
      if ((server.argName(i) == "network_pass") || (server.argName(i) == "network_pass[]"))
      {
        if (pass_cnt < WIFI_CONFIG_MAX)
        {
          wifi_cfg[pass_cnt].password = (String)server.arg(i);
          pass_cnt++;
        }
      }
    }

    wifi_cnt = ssid_cnt;
    to_debug(3, "add wifi", wifi_cnt);
    saveConfigWiFi();
  }
#endif

  if (server.hasArg("name"))
  {
    config.temp_interval = StringToInt(server.arg("temp_interval"));
    if (config.temp_interval < 3)
    {
      config.temp_interval = 3;
    }

    config.name = clearString(server.arg("name"));
    config.hostname = clearString(server.arg("hostname"));
    set_host(config.hostname);

    config.update_dir = clearString(server.arg("update_dir"));
    config.update_file = clearString(server.arg("update_file"));

    saveConfig();
  }

  // Process network priority and Ethernet settings together
  bool ethernetSettingsChanged = false;
  NetworkPriority oldPriority = config.network_priority;
  
#if defined(NETWORK_WIFI_AND_ETHERNET)
  config.network_priority = NETWORK_PRIORITY_ETH;
#elif defined(NETWORK_WIFI_ONLY)
  config.network_priority = NETWORK_PRIORITY_WIFI_ONLY;
#elif !defined(NETWORK_ETHERNET_ONLY)
  if (server.hasArg("network_priority"))
  {
    String priority_str = clearString(server.arg("network_priority"));
    NetworkPriority newPriority = stringToNetworkPriority(priority_str);
    if (config.network_priority != newPriority) {
      config.network_priority = newPriority;
      ethernetSettingsChanged = true;
      to_debug(2, "Network priority changed", networkPriorityToString(newPriority));
    }
  }
#else
  config.network_priority = NETWORK_PRIORITY_ETH_ONLY;
#endif

#ifdef ESP32
#ifdef ETH_PHY_TYPE
  // Process Ethernet timeout settings
  if (server.hasArg("eth_timeout_no_cable"))
  {
    int newTimeout = StringToInt(server.arg("eth_timeout_no_cable"));
    if (newTimeout < 1) newTimeout = 1; // Minimum 1 second
    if (newTimeout > 300) newTimeout = 300; // Maximum 300 seconds
    if (config.eth_timeout_no_cable != newTimeout) {
      config.eth_timeout_no_cable = newTimeout;
      ethernetSettingsChanged = true;
    }
  }
  if (server.hasArg("eth_timeout_no_ip"))
  {
    int newTimeout = StringToInt(server.arg("eth_timeout_no_ip"));
    if (newTimeout < 1) newTimeout = 1; // Minimum 1 second
    if (newTimeout > 300) newTimeout = 300; // Maximum 300 seconds
    if (config.eth_timeout_no_ip != newTimeout) {
      config.eth_timeout_no_ip = newTimeout;
      ethernetSettingsChanged = true;
    }
  }
  
  // Process Ethernet IP configuration (group all IP settings together)
  bool ipSettingsChanged = false;
  IPAddress oldEthIP = config.eth_ip;
  IPAddress oldEthGateway = config.eth_gateway;
  IPAddress oldEthSubnet = config.eth_subnet;
  IPAddress oldEthDNS = config.eth_dns;
  
  if (server.hasArg("eth_ip") || server.hasArg("eth_gateway") || server.hasArg("eth_subnet") || server.hasArg("eth_dns"))
  {
    // Get all IP settings from form
    String ipStr = server.hasArg("eth_ip") ? clearString(server.arg("eth_ip")) : "";
    String gwStr = server.hasArg("eth_gateway") ? clearString(server.arg("eth_gateway")) : "";
    String subStr = server.hasArg("eth_subnet") ? clearString(server.arg("eth_subnet")) : "";
    String dnsStr = server.hasArg("eth_dns") ? clearString(server.arg("eth_dns")) : "";
    
    // Validate and convert IP addresses
    IPAddress newEthIP = IPAddress(0, 0, 0, 0);
    IPAddress newEthGateway = IPAddress(0, 0, 0, 0);
    IPAddress newEthSubnet = IPAddress(0, 0, 0, 0);
    IPAddress newEthDNS = IPAddress(0, 0, 0, 0);
    bool validIPs = true;
    
    // Validate IP address (if provided)
    if (server.hasArg("eth_ip")) {
      if (ipStr != "") {
        IPAddress testIP;
        bool isValid = testIP.fromString(ipStr);
        if (isValid) {
          newEthIP = testIP;
        } else {
          to_debug(2, "Invalid IP address", ipStr);
          validIPs = false;
        }
      } else {
        // IP field was cleared - use DHCP
        newEthIP = IPAddress(0, 0, 0, 0);
      }
    } else {
      // IP field not changed - keep current value
      newEthIP = config.eth_ip;
    }
    
    // Validate Gateway (if provided)
    if (server.hasArg("eth_gateway")) {
      if (gwStr != "") {
        IPAddress testGW;
        bool isValid = testGW.fromString(gwStr);
        if (isValid) {
          newEthGateway = testGW;
        } else {
          to_debug(2, "Invalid Gateway address", gwStr);
          validIPs = false;
        }
      } else {
        newEthGateway = IPAddress(0, 0, 0, 0);
      }
    } else {
      newEthGateway = config.eth_gateway;
    }
    
    // Validate Subnet (if provided)
    if (server.hasArg("eth_subnet")) {
      if (subStr != "") {
        IPAddress testSub;
        bool isValid = testSub.fromString(subStr);
        if (isValid) {
          newEthSubnet = testSub;
        } else {
          to_debug(2, "Invalid Subnet mask", subStr);
          validIPs = false;
        }
      } else {
        newEthSubnet = IPAddress(0, 0, 0, 0);
      }
    } else {
      newEthSubnet = config.eth_subnet;
    }
    
    // Validate DNS (optional, can be empty)
    if (server.hasArg("eth_dns")) {
      if (dnsStr != "") {
        IPAddress testDNS;
        bool isValid = testDNS.fromString(dnsStr);
        if (isValid) {
          newEthDNS = testDNS;
        } else {
          to_debug(2, "Invalid DNS address", dnsStr);
          validIPs = false;
        }
      } else {
        newEthDNS = IPAddress(0, 0, 0, 0);
      }
    } else {
      newEthDNS = config.eth_dns;
    }
    
    // Validate static IP configuration: if IP is set, gateway and subnet must be set too
    // But allow clearing all fields to switch to DHCP
    if (validIPs && newEthIP[0] != 0) {
      // Static IP mode: gateway and subnet are required
      if (newEthGateway[0] == 0 || newEthSubnet[0] == 0) {
        to_debug(2, "Static IP requires Gateway and Subnet to be set");
        validIPs = false;
      }
    } else if (validIPs && newEthIP[0] == 0) {
      // DHCP mode: clear gateway and subnet if they were also cleared
      // This handles the case when user switches from static to DHCP
      if (server.hasArg("eth_ip") && ipStr == "") {
        // User explicitly cleared IP field - allow clearing gateway/subnet too
        if (server.hasArg("eth_gateway") && gwStr == "") {
          newEthGateway = IPAddress(0, 0, 0, 0);
        }
        if (server.hasArg("eth_subnet") && subStr == "") {
          newEthSubnet = IPAddress(0, 0, 0, 0);
        }
      }
    }
    
    // Apply settings only if valid
    if (validIPs) {
      // Update values that were changed
      if (server.hasArg("eth_ip") && newEthIP != oldEthIP) {
        config.eth_ip = newEthIP;
        ipSettingsChanged = true;
      }
      if (server.hasArg("eth_gateway") && newEthGateway != oldEthGateway) {
        config.eth_gateway = newEthGateway;
        ipSettingsChanged = true;
      }
      if (server.hasArg("eth_subnet") && newEthSubnet != oldEthSubnet) {
        config.eth_subnet = newEthSubnet;
        ipSettingsChanged = true;
      }
      if (server.hasArg("eth_dns") && newEthDNS != oldEthDNS) {
        config.eth_dns = newEthDNS;
        ipSettingsChanged = true;
      }
      
      // Update DHCP flag based on IP
      bool newUseDHCP = (config.eth_ip[0] == 0);
      if (config.eth_use_dhcp != newUseDHCP) {
        config.eth_use_dhcp = newUseDHCP;
        ipSettingsChanged = true;
      }
      
      if (ipSettingsChanged) {
        ethernetSettingsChanged = true;
        if (config.eth_use_dhcp) {
          to_debug(2, "Ethernet IP mode changed to DHCP");
        } else {
          to_debug(2, "Ethernet static IP configured", IpAddress2String(config.eth_ip));
        }
      }
    } else {
      to_debug(2, "Ethernet IP configuration invalid - not saved");
    }
  }
  
  // Save all Ethernet settings in one operation
  if (ethernetSettingsChanged) {
    saveConfig();
    // If network priority changed, log it
    if (oldPriority != config.network_priority) {
      to_debug(2, "Network priority saved", networkPriorityToString(config.network_priority));
    }
    // If IP settings changed, note that reboot is required and schedule it
    if (ipSettingsChanged) {
      to_debug(2, "Ethernet IP settings saved - reboot required to apply");
      // Mark that reboot is needed after sending response
      rebootAfterResponse = true;
    }
  }
#endif
#endif

#ifdef ESP_auth_def
  if (server.hasArg("www_login"))
  {
    config.www_login = StringToCharH(server.arg("www_login"));
    config.www_password = StringToCharH(server.arg("www_password"));
    saveConfig();
  }
#endif

  DynamicJsonDocument configJSON(3070);

  // configJSON["ssid"] = config.ssid;
  // configJSON["password"] = config.password;

  JsonArray data_ssid = configJSON.createNestedArray("network");
  JsonArray data_pass = configJSON.createNestedArray("network_pass");

#ifndef ETHERNET_ONLY
  for (int i = 0; i < wifi_cnt; i++)
  {
    data_ssid.add(wifi_cfg[i].ssid);
    data_pass.add(wifi_cfg[i].password);
  }
#endif

  configJSON["name"] = config.name;
  configJSON["hostname"] = config.hostname;
  configJSON["temp_interval"] = config.temp_interval;

#ifdef MQTT_CLIENT
  configJSON["mqtt_user"] = config.mqtt_user;
  configJSON["mqtt_pass"] = config.mqtt_pass;
  configJSON["mqtt_server"] = config.mqtt_server;
  configJSON["mqtt_topic_on_connect"] = config.mqtt_topic_on_connect;
#endif

  configJSON["update_dir"] = config.update_dir;
  configJSON["update_file"] = config.update_file;

#ifdef ESP_auth_def
  configJSON["www_login"] = config.www_login;
  configJSON["www_password"] = config.www_password;
#endif

  configJSON["ip"] = config.my_ip;
  configJSON["mac"] = GetMacAddress();
  configJSON["nm_name"] = GetNmName();
  configJSON["network_priority"] = networkPriorityToString(config.network_priority);

#ifdef ESP32
#ifdef ETH_PHY_TYPE
  // Add Ethernet timeout delays
  configJSON["eth_timeout_no_cable"] = config.eth_timeout_no_cable;
  configJSON["eth_timeout_no_ip"] = config.eth_timeout_no_ip;
  // Save configured IP addresses as strings (configuration values)
  configJSON["eth_ip"] = (config.eth_ip[0] == 0) ? "" : IpAddress2String(config.eth_ip);
  configJSON["eth_gateway"] = (config.eth_gateway[0] == 0) ? "" : IpAddress2String(config.eth_gateway);
  configJSON["eth_subnet"] = (config.eth_subnet[0] == 0) ? "" : IpAddress2String(config.eth_subnet);
  configJSON["eth_dns"] = (config.eth_dns[0] == 0) ? "" : IpAddress2String(config.eth_dns);
  // Add Ethernet status information (current connection state)
  if (ethIsConnected && ETH.linkUp()) {
    configJSON["eth_status"] = "Connected";
    configJSON["eth_ip_current"] = IpAddress2String(ETH.localIP()); // Current IP (may differ from configured)
    configJSON["eth_mac"] = ETH.macAddress();
  } else {
    configJSON["eth_status"] = "Disconnected";
    configJSON["eth_ip_current"] = ""; // Current IP (none)
    configJSON["eth_mac"] = "";
  }
#endif
#endif

  String out;
  serializeJson(configJSON, out);
  server.send(200, "text/html", out);

  // If Ethernet IP settings changed, reboot after a short delay to allow response to be sent
  if (rebootAfterResponse) {
    to_debug(2, "Rebooting in 500ms to apply new Ethernet IP settings...");
    delay(500);
#ifdef ESP32
    ESP.restart();
#else
    ESP.restart();
#endif
  }

  return;
}
#endif
