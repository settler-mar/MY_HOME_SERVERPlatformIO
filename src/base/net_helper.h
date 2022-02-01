#ifndef NET_HELPER
#define NET_HELPER

byte WIFI_conetcion_error = 0;
bool wifiIsConnected = false;

String printEncryptionType(int thisType) {
  // read the encryption type and print out the name:
  switch (thisType) {
#ifdef ESP32
  case WIFI_AUTH_OPEN:
    return ("open");
  case WIFI_AUTH_WEP:
    return ("wep");
  case WIFI_AUTH_WPA_PSK:
    return ("WPA_PSK");
  case WIFI_AUTH_WPA2_PSK:
    return ("WPA2_PSK");
  case WIFI_AUTH_WPA_WPA2_PSK:
    return ("WPA_WPA2_PSK");
  case WIFI_AUTH_WPA2_ENTERPRISE:
    return ("WPA2_ENTERPRISE");
  case WIFI_AUTH_MAX:
    return ("MAX");
#else
  case ENC_TYPE_WEP:
    return ("WEP");
  case ENC_TYPE_TKIP:
    return ("WPA");
  case ENC_TYPE_CCMP:
    return ("WPA2");
  case ENC_TYPE_NONE:
    return ("None");
  case ENC_TYPE_AUTO:
    return ("Auto");
#endif
  }
  return "";
}

String GetNmName() {
  String addr = GetMacAddress();
  addr.replace(":", "-");

  return String(FR_NAME) + "-" + addr.substring(addr.length() - 5);
}

// ---------------- сканирование сети на доступные точки доступа
void handle_wifi_scan() {
  int n = WiFi.scanNetworks();
  DynamicJsonDocument json(2048);
  JsonArray networks = json.createNestedArray("networks");
  for (int i = 0; i < n; i++) {
    JsonObject data = networks.createNestedObject();
    String enc = printEncryptionType(WiFi.encryptionType(i));
    data["ssid"] = WiFi.SSID(i);
    data["pass"] = (WiFi.encryptionType(i) == ENC_TYPE_NONE) ? "" : "*";
    data["dbm"] = WiFi.RSSI(i);
    data["channel"] = WiFi.channel(i);
    data["BSSIDstr"] = WiFi.BSSIDstr(i);
    data["enc"] = enc;
  }String root;
  serializeJson(json, root);
  server.send(200, "application/json", root);
}

void onSTAConnected() {
  to_debug(2, "Connected to ", WiFi.SSID());
  pub_value("lwifi", WiFi.SSID());
  config.ssid = WiFi.SSID();
}

// Start NTP only after IP network is connected
void onSTAGotIP() {
  config.my_ip = IpAddress2String(WiFi.localIP());
  config.mac = GetMacAddress();

  to_debug(3, "IP address:", config.my_ip);
  to_debug(2, "MAC address:", config.mac);

  pub_value("lip", config.my_ip);

  //digitalWrite (ONBOARDLED, LOW); // Turn on LED
  wifiIsConnected = true;

  //timeClient.begin();
  //timer3.start();
  //timeSync();
  //timer3.interval(2000);
}

// Manage network disconnection
void onSTADisconnected() {
  //to_debug(3, "Disconnected from SSID: ", event_info.ssid.c_str ());
  //to_debug(3, "Reason: ", event_info.reason);
  //digitalWrite (ONBOARDLED, HIGH); // Turn off LED

  wifiIsConnected = false;
  pub_value("lwifi", " ");
  pub_value("lip", " ");

  config.my_ip = "";
  config.ssid = "";
  //NTP.stop(); // NTP sync can be disabled to avoid sync errors
  //WiFi.reconnect ();
  //timer3.stop();
}

void WiFi_STA_test() {
  boolean st = (wifiMulti.run() == WL_CONNECTED);
  if (st != wifiIsConnected) {
    ETS_GPIO_INTR_DISABLE();
    if (st) {
      onSTAConnected();
      onSTAGotIP();
    }
    else {
      onSTADisconnected();
    }
    wifiIsConnected = st;
    ETS_GPIO_INTR_ENABLE();
  };
}

void WiFi_STA_begin() {
  to_debug(2, "WiFi", "STA begin");
  WiFi.mode(WIFI_STA);
  to_debug(1);

  //WiFi.onStationModeGotIP (onSTAGotIP);// As soon WiFi is connected, start NTP Client
  //WiFi.onStationModeDisconnected (onSTADisconnected);
  //WiFi.onStationModeConnected (onSTAConnected);

  //WiFi.begin ( StringToChar(ssid), StringToChar(pass));
  WiFi_STA_test();

  //to_debug( 2,"Connected to ",ssid);
  //to_debug( 1,"Password",pass);
}

void WiFi_AP_begin() {
  //wifiMulti.addAP(wifi_ssid, wifi_password);
  WiFi.mode(WIFI_AP);
  // Wait for connection
  to_debug(3, "Start WIFI Access Point");
  //WiFi.begin ( StringToChar(ssid), StringToChar(pass));

  IPAddress local_IP(192, 168, 4, 1);
  IPAddress subnet(255, 255, 255, 0);
  WiFi.softAPConfig(local_IP, local_IP, subnet);

  // Set these to your desired credentials.
  const char* ssid = wifi_ssid;
  const char* password = wifi_password;

  if (!WiFi.softAP(ssid, password)) {
    to_debug(3, "Failed stert WIFI");
  }

  config.my_ip = IpAddress2String(WiFi.softAPIP());
  config.ssid = wifi_ssid;
  to_debug(2, "SSID ", wifi_ssid);
  to_debug(1, "Password", wifi_password);
  to_debug(1, "IP", WiFi.softAPIP());
  pub_value("lwifi", wifi_ssid);
  pub_value("lip", config.my_ip);
}

bool downloadFile(String url, String save_to) {
  //Serial.println("[HTTP] Start download " + url + " >> " + save_to);
  bool out;
  out = false;
  WiFiClient client;
  HTTPClient http;

  // configure traged server and url
  //http.begin("https://192.168.1.12/test.html", "7a 9c f4 db 40 d3 62 5a 6e 21 bc 5c cc 66 c8 3e a1 45 59 38"); //HTTPS
  //http.begin("http://192.168.1.12/test.html"); //HTTP
  http.begin(client, url);

  // start connection and send HTTP header
  int httpCode = http.GET();

  // httpCode will be negative on error
  if (httpCode > 0) {
    // HTTP header has been send and Server response header has been handled
    //Serial.printf("[HTTP] GET... code: %d\n", httpCode);

    // file found at server
    if (httpCode == HTTP_CODE_OK) {
      String payload = http.getString();
      //Serial.println(payload);
      //Serial.println("[HTTP] load - ok");
      to_debug(2, payload, "- load");
      File f = FileFS.open("/" + save_to, "w");
      if (!f) {
        to_debug(2, "[HTTP] Failed to open file for writing");
        //Serial.println("[HTTP] Failed to open file for writing");
      }
      else {
     //Serial.println("[HTTP] Save - ok");
     //f.print(payload);
        http.writeToStream(&f);
        f.close();
        out = true;
      }
    }
  }
  else {
    to_debug(2, "[HTTP] GET... failed", http.errorToString(httpCode).c_str());
    //Serial.printf("[HTTP] GET... failed, error: %s\n", http.errorToString(httpCode).c_str());
  }http.end();
  return out;
}

void listNetworks() {
  String out;
  // scan for nearby networks:

  to_debug(2, "** Scan Networks **");
  int numSsid = WiFi.scanNetworks();
  if (numSsid == -1) {
    to_debug(2, "Couldn't get a wifi connection");
    return;
  }

  // print the list of networks seen:
  to_debug(2, "number of available networks:", numSsid);

  // print the network number and name for each network found:
  for (int thisNet = 0; thisNet < numSsid; thisNet++) {
    String enc = printEncryptionType(WiFi.encryptionType(thisNet));
    out += (String)WiFi.SSID(thisNet) + "\t" + (String)WiFi.RSSI(thisNet) + "\t" + (String)WiFi.channel(thisNet) + "\t" + (String)WiFi.BSSIDstr(thisNet) + "\t" + enc + "\n";
    if (debug_lavel >= 2) {
      Serial.print(thisNet);
      Serial.print(") ");
      Serial.print(WiFi.SSID(thisNet));
      Serial.print("\tSignal: ");
      Serial.print(WiFi.RSSI(thisNet));
      Serial.print(" dBm");
      Serial.print("\tEncryption: ");
      Serial.println(enc);
    }
  }

  server.send(200, "text/html", out);
}

String GetMacAddressL() {
  String addr = GetMacAddress();
  addr.replace(":", "");
  return addr;
}
#endif