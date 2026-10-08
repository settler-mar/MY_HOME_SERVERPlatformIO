#ifndef NET_HELPER
#define NET_HELPER


#ifndef ETHERNET_ONLY
#include "base/WiFiMultiMY.h"
WiFiMultiMY wifiMulti;
#else
bool wifiIsConnected = false;
#endif

#ifdef ESP32
#ifdef ETH_PHY_TYPE
#include "base/EthernetMY.h"
// Define ethIsConnected here after EthernetMY.h is included
bool ethIsConnected = false;
#endif
#endif

#ifndef ETHERNET_ONLY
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
#endif

String GetNmName() {
  String addr = GetMacAddress();
  addr.replace(":", "-");

  return String(FR_NAME) + "-" + addr.substring(addr.length() - 5);
}

// ---------------- сканирование сети на доступные точки доступа
void handle_wifi_scan() {
#ifdef ETHERNET_ONLY
  server.send(200, "application/json", "{\"networks\":[]}");
#else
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
#endif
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
#ifdef ETHERNET_ONLY
  server.send(200, "text/plain", "");
#else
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
#endif
}

String GetMacAddressL() {
  String addr = GetMacAddress();
  addr.replace(":", "");
  return addr;
}
#endif
