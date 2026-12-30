//! Default WiFi connection timeout in ms
#ifndef WIFI_SCAN_TIMEOUT
#define WIFI_SCAN_TIMEOUT 5000
#endif

#ifndef WIFI_CONNECT_TIMEOUT
#define WIFI_CONNECT_TIMEOUT WIFI_SCAN_TIMEOUT * 2
#endif

#ifndef WIFI_TIMER_BITS
#define WIFI_TIMER_BITS 9
#endif

#ifdef ESP32
#define WiFiMode WiFiMode_t
#endif

bool wifiIsConnected = false;

struct Config_wifi
{
  String ssid;
  String password;
  String bssid;
  int channel;
  int sort;
};

#ifndef WIFI_CONFIG_MAX
#define WIFI_CONFIG_MAX 10
#endif
Config_wifi wifi_cfg[WIFI_CONFIG_MAX];
byte wifi_cnt;

#if defined(ESP8266) && defined(WIFI_DIRECT_CONNECT)
bool loadWifiPhyPreference(WiFiPhyMode_t& mode);
void saveWifiPhyPreference(const String& ssid, WiFiPhyMode_t mode);
#endif

class WiFiMultiMY
{
private:
  WiFiMode mode;
  byte timer_counter = 0;
  byte lastTick;
  int currentNetworkIndex;
  bool firstConnect = true;
#ifdef WIFI_STATUS_LED
  byte led_state = 0;
#endif
  int skiped_status_check = 0;
#if defined(ESP8266) && defined(WIFI_DIRECT_CONNECT)
  WiFiPhyMode_t directPhyMode = WIFI_PHY_MODE_11G;
  uint32_t directConnectedAt = 0;
  bool directPreferencePending = false;
#endif

public:
  WiFiMultiMY()
  {
    wifi_cnt = 0;
    mode = WIFI_STA;
    currentNetworkIndex = -1;
    wifiIsConnected = false;
#ifdef WIFI_STATUS_LED
    pinMode(WIFI_STATUS_LED, OUTPUT);
    digitalWrite(WIFI_STATUS_LED, HIGH);
    led_state = 0;
#endif
  }

#if defined(ESP8266) && defined(WIFI_DIRECT_CONNECT)
  void startDirectConnect()
  {
    if (WiFi.status() == WL_CONNECTED)
      return;
    firstConnect = false;
    currentNetworkIndex = -1;
    if (wifi_cnt && WiFi.getPhyMode() != directPhyMode)
      WiFi.setPhyMode(directPhyMode);
    for (byte i = 0; i < wifi_cnt; ++i)
      wifi_cfg[i].sort = i;
    connectToNextNetwork();
  }
#endif

  void set_mode(WiFiMode newMode)
  {
    mode = newMode;
#if defined(ESP8266) && defined(WIFI_DIRECT_CONNECT)
    if (mode == WIFI_STA)
    {
      WiFi.persistent(false);
      if (firstConnect && wifi_cnt)
        loadWifiPhyPreference(directPhyMode);
    }
#endif
    WiFi.mode(mode);
    if (mode == WIFI_AP)
    {
      to_debug(3, "Start WIFI Access Point");
      // WiFi.begin ( StringToChar(ssid), StringToChar(pass));

      IPAddress local_IP(192, 168, 4, 1);
      IPAddress subnet(255, 255, 255, 0);
      WiFi.softAPConfig(local_IP, local_IP, subnet);

      // Set these to your desired credentials.
      const char *ssid = wifi_ssid;
      const char *password = wifi_password;

      if (!WiFi.softAP(ssid, password))
      {
        to_debug(3, "Failed stert WIFI");
      }

      config.my_ip = IpAddress2String(WiFi.softAPIP());
      config.ssid = wifi_ssid;
      to_debug(2, "SSID ", wifi_ssid);
      to_debug(1, "Password", wifi_password);
      to_debug(1, "IP", WiFi.softAPIP());
      pub_value("lwifi", wifi_ssid);
      pub_value("lip", config.my_ip);

#ifdef WIFI_STATUS_LED
      digitalWrite(WIFI_STATUS_LED, LOW);
      led_state = 1;
#endif
    }
    else
    {
#if defined(ESP8266) && defined(WIFI_DIRECT_CONNECT)
      WiFi.setAutoReconnect(true);
      WiFi.setSleepMode(WIFI_NONE_SLEEP);
      static WiFiEventHandler disconnected = WiFi.onStationModeDisconnected(
          [](const WiFiEventStationModeDisconnected& event) {
            Serial.printf("WiFi disconnect reason=%u uptime=%lu\n", event.reason, millis());
          });
      static WiFiEventHandler associated = WiFi.onStationModeConnected(
          [](const WiFiEventStationModeConnected& event) {
            Serial.printf("WiFi associated channel=%u uptime=%lu\n", event.channel, millis());
          });
#endif
      to_debug(2, "WiFi", "STA begin");
    }
  }

  void run()
  {
    if (mode != WIFI_STA)
      return;

    byte tick = (millis() >> WIFI_TIMER_BITS);
    if (lastTick == tick)
      return;
    lastTick = tick;
    if (timer_counter)
      timer_counter--;

#if !defined(ESP8266) || !defined(WIFI_DIRECT_CONNECT)
    if (wifiIsConnected)
    {
      skiped_status_check++;
      // to_debug(1, "WiFi status:", "connect");
      if (skiped_status_check < 300)
        return;

      to_debug(1, "WiFi status:", "...");
    }
#endif

    skiped_status_check = 0;
    if (WiFi.status() == WL_CONNECTED)
    {
      // to_debug(1, "WiFi status:", "connect");
      if (!wifiIsConnected)
      {
        onStationModeConnected();
        onStationModeGotIP();
#if !defined(WIFI_POWER) && (!defined(ESP8266) || !defined(WIFI_DIRECT_CONNECT))
        setWiFiPower(WiFi.RSSI());
#endif
        wifiIsConnected = true;
#if defined(ESP8266) && defined(WIFI_DIRECT_CONNECT)
        directConnectedAt = millis();
        directPreferencePending = true;
#endif
#ifdef WIFI_STATUS_LED
        digitalWrite(WIFI_STATUS_LED, LOW);
        led_state = 1;
#endif
      };
#if defined(ESP8266) && defined(WIFI_DIRECT_CONNECT)
      if (directPreferencePending && millis() - directConnectedAt >= 90000)
      {
        directPreferencePending = false;
        saveWifiPhyPreference(WiFi.SSID(), WiFi.getPhyMode());
      }
#endif
      return;
    }
    delay(10);

#if defined(ESP8266) && defined(WIFI_DIRECT_CONNECT)
    if (wifiIsConnected)
    {
      onStationModeDisconnected(currentNetworkIndex);
      // Give SDK auto-reconnect time before trying the next saved network.
      timer_counter = WIFI_CONNECT_TIMEOUT >> (WIFI_TIMER_BITS - 1);
      return;
    }
#endif

    // Если есть подключение к сети, то ждем
    if (currentNetworkIndex >= 0)
    {
#ifdef WIFI_STATUS_LED
      led_state = 1 - led_state;
      digitalWrite(WIFI_STATUS_LED, led_state);
#endif
      if (timer_counter)
      {
        Serial.print(".");
        return;
      }
      if (connectToNextNetwork())
        return;
    }

    if (wifiIsConnected)
    {
      onStationModeDisconnected(currentNetworkIndex);
      wifiIsConnected = false;
      currentNetworkIndex = -1;
#ifdef WIFI_STATUS_LED
      digitalWrite(WIFI_STATUS_LED, HIGH);
      led_state = 0;
#endif
    }

    // Если нет подключения к сети, то пробуем подключиться к известной c максимальным сигналом
    WiFi.mode(WIFI_STA);
    delay(100);
#if !defined(ESP8266) || !defined(WIFI_DIRECT_CONNECT)
// Устанавливаем мощность передатчика
#ifdef WIFI_POWER
    set_wifi_power(WIFI_POWER);
#else
    set_wifi_power(60);
#endif
#endif

    // Формируем список сетей для подключения
    if (!firstConnect && timer_counter)
      return;
    firstConnect = false;

#if defined(ESP8266) && defined(WIFI_DIRECT_CONNECT)
    startDirectConnect();
#else
    to_debug(2, "Start scan networks");
    ETS_GPIO_INTR_DISABLE();
    timer_counter = WIFI_SCAN_TIMEOUT >> (WIFI_TIMER_BITS - 1);
    int networksFound = WiFi.scanNetworks();
    ETS_GPIO_INTR_ENABLE();
    if (networksFound == 0)
    {
      to_debug(2, "No networks found");
      return;
    }
    to_debug(2, "Found networks:", networksFound);
    // Sort WiFi networks by RSSI
    uint8_t known[networksFound];
    for (int i = 0; i < networksFound; i++)
    {
      known[i] = i;
    }
    // Bubble sort
    for (int i = 0; i < networksFound; i++)
    {
      for (int j = i + 1; j < networksFound; j++)
      {
        if (WiFi.RSSI(known[j]) > WiFi.RSSI(known[i]))
        {
          int8_t tmp;

          // Swap indices
          tmp = known[i];
          known[i] = known[j];
          known[j] = tmp;
        }
      }
    }
    // try to connect to the first known network with the strongest RSSI
    currentNetworkIndex = -1;
    reset_order();

    int index = 0;
    for (int i = 0; i < networksFound; i++)
    {
      if (isConfiguredNetwork(known[i], index))
      {
        index++;
      }
    }
    Serial.println(" ");
    Serial.println("Networks list:");
    for (byte i = 0; i < wifi_cnt; ++i)
    {
      Serial.print(i);
      Serial.print(" ");
      Serial.print(wifi_cfg[i].ssid);
      Serial.print(" ");
      Serial.println(wifi_cfg[i].sort);
    }
    connectToNextNetwork();
    // ETS_GPIO_INTR_ENABLE();
#endif
  }

private:
  void reset_order()
  {
    for (byte i = 0; i < wifi_cnt; ++i)
    {
      wifi_cfg[i].sort = -1;
    }
  }

  bool isConfiguredNetwork(int index_in_search, int sort_index)
  {
    String ssid = WiFi.SSID(index_in_search);
    to_debug(2, "Found network:", ssid);
    for (byte i = 0; i < wifi_cnt; ++i)
    {
      if (ssid.equals(wifi_cfg[i].ssid))
      {
        wifi_cfg[i].sort = sort_index;
        int32_t rssi;
        uint8_t encType;
        uint8_t *bssid;
        int32_t channel;
        bool hidden;

// Get network information
#ifdef ESP32
        WiFi.getNetworkInfo(index_in_search, ssid, encType, rssi, bssid, channel);
#else
        WiFi.getNetworkInfo(index_in_search, ssid, encType, rssi, bssid, channel, hidden);
#endif
        wifi_cfg[i].channel = channel;
        wifi_cfg[i].bssid = WiFi.BSSIDstr(index_in_search);
        // to_debug(2, "RSSI:", rssi);
        // to_debug(2, "Channel:", channel);
        // to_debug(2, "BSSID:", wifi_cfg[i].bssid);
        return true;
      }
    }
    return false;
  }

  bool connectToNextNetwork()
  {
    currentNetworkIndex++;
    timer_counter = WIFI_CONNECT_TIMEOUT >> (WIFI_TIMER_BITS - 1);

    if (WiFi.status() == WL_CONNECTED)
    {
      to_debug(2, "WiFi connected. not need connect to next network");
      return true;
    }

    Serial.print("WIFI status: ");
    switch (WiFi.status())
    {
    case WL_IDLE_STATUS:
      Serial.println("IDLE");
      break;
    case WL_NO_SSID_AVAIL:
      Serial.println("No SSID available");
      break;
    case WL_SCAN_COMPLETED:
      Serial.println("Scan completed, network not found");
      break;
    case WL_CONNECT_FAILED:
      Serial.println("Connection failed");
      break;
    case WL_CONNECTION_LOST:
      Serial.println("Connection lost");
      break;
    case WL_DISCONNECTED:
      Serial.println("Disconnected");
      break;
    default:
      Serial.println("Unknown error");
      break;
    }

    for (byte i = 0; i < wifi_cnt; ++i)
    {
      if (wifi_cfg[i].sort == currentNetworkIndex)
      {
        // connectToNetwork(wifi_cfg[i].ssid, wifi_cfg[i].password);
#if defined(ESP8266) && defined(WIFI_DIRECT_CONNECT)
        WiFi.begin(wifi_cfg[i].ssid, wifi_cfg[i].password);
#else
        WiFi.disconnect();
#ifdef ESP32
        char *ssid;
        char *passphrase;
        WiFi.begin(wifi_cfg[i].ssid.c_str(), wifi_cfg[i].password.c_str(), wifi_cfg[i].channel);
#else
        WiFi.begin(wifi_cfg[i].ssid, wifi_cfg[i].password, wifi_cfg[i].channel);
#endif
#endif
        to_debug(2, "Start connecting to ", wifi_cfg[i].ssid);
        WiFi.status();
        delay(100);
        delay(100);
        WiFi.status();
        // if (lastTime < millis())
        //   delay(1000);
        return true;
      }
    }
    to_debug(2, "No more networks to connect to.");
#if defined(ESP8266) && defined(WIFI_DIRECT_CONNECT)
    if (wifi_cnt)
      directPhyMode = directPhyMode == WIFI_PHY_MODE_11G ? WIFI_PHY_MODE_11N : WIFI_PHY_MODE_11G;
#endif
    WiFi.softAPdisconnect();
    WiFi.disconnect();
    WiFi.mode(WIFI_OFF);
    Serial.println("..");
    currentNetworkIndex = -1;
    return false;
  }

  void setWiFiPower(int signalStrength)
  {
    int32_t powerLevel = map(signalStrength, -35, -100, 82, 15);
    powerLevel = max(powerLevel, (int32_t)15);
    powerLevel = min(powerLevel, (int32_t)82);
    set_wifi_power(powerLevel);
    to_debug(2, "WiFi power level set to:", powerLevel);
  }

  void onStationModeConnected()
  {
    to_debug(2, "Connected to ", WiFi.SSID());
    to_debug(2, "RSSI: ", WiFi.RSSI());
    pub_value("lwifi", WiFi.SSID());
    config.ssid = WiFi.SSID();
  }

  // Start NTP only after IP network is connected
  void onStationModeGotIP()
  {
    config.my_ip = IpAddress2String(WiFi.localIP());
    config.mac = GetMacAddress();

    to_debug(3, "IP address:", config.my_ip);
    to_debug(2, "MAC address:", config.mac);
    to_debug(2, "Gateway:", IpAddress2String(WiFi.gatewayIP()));
    to_debug(2, "DNS:", IpAddress2String(WiFi.dnsIP()));
    to_debug(2, "Netmask:", IpAddress2String(WiFi.subnetMask()));
    to_debug(2, "Hostname:", WiFi.getHostname());
    // ESP32 Core 3 removed WiFi.getAutoConnect(); ESP8266 still has it.
#ifdef ARDUINO_ARCH_ESP8266
    to_debug(2, "AutoConnect:", WiFi.getAutoConnect() ? "true" : "false");
#endif
    to_debug(2, "AutoReconnect:", WiFi.getAutoReconnect() ? "true" : "false");
    to_debug(2, "Channel:", WiFi.channel());

    pub_value("lip", config.my_ip);

    // digitalWrite (ONBOARDLED, LOW); // Turn on LED
    wifiIsConnected = true;

    // timeClient.begin();
    // timer3.start();
    // timeSync();
    // timer3.interval(2000);
  }

  // Manage network disconnection
  void onStationModeDisconnected(int net_id)
  {
    // to_debug(3, "Disconnected from SSID: ", event.ssid.c_str ());
    // to_debug(3, "Reason: ", event.reason);
    // digitalWrite (ONBOARDLED, HIGH); // Turn off LED
    to_debug(3, "Disconnected from SSID", WiFi.SSID());

    wifiIsConnected = false;
    pub_value("lwifi", " ");
    pub_value("lip", " ");

    config.my_ip = "";
    config.ssid = "";
    // NTP.stop(); // NTP sync can be disabled to avoid sync errors
    // WiFi.reconnect ();
    // timer3.stop();
  }
};
