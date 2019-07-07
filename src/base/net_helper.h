#ifndef NET_HELPER
#define NET_HELPER

byte WIFI_conetcion_error = 0;

String printEncryptionType(int thisType) {
  // read the encryption type and print out the name:
  switch (thisType) {
    case ENC_TYPE_WEP:
      return("WEP");
    case ENC_TYPE_TKIP:
      return("WPA");
    case ENC_TYPE_CCMP:
      return ("WPA2");
    case ENC_TYPE_NONE:
      return ("None");
    case ENC_TYPE_AUTO:
      return("Auto");
  }
}

String GetMacAddress()
{
  uint8_t mac[6];
    //char macStr[18] = {0};
  WiFi.macAddress(mac);
  String result;
  for (int i = 0; i < 6; ++i) {
    result += String(mac[i], HEX);
    if (i < 5) result += ':';
  }

  return  result;
}
String GetMacAddressL()
{
  uint8_t mac[6];
    //char macStr[18] = {0};
  WiFi.macAddress(mac);
  String result;
  for (int i = 0; i < 6; ++i) {
    result += String(mac[i], HEX);
  }
  return  result;
}

String GetNmName(){
  return String(FR_NAME)+GetMacAddressL();
}

// ---------------- сканирование сети на доступные точки доступа
void handle_wifi_scan() {
  int n = WiFi.scanNetworks();
  DynamicJsonBuffer jsonBuffer;
  JsonObject& json = jsonBuffer.createObject();
  JsonArray& networks = json.createNestedArray("networks");
  for (int i = 0; i < n; i++) {
    JsonObject& data = networks.createNestedObject();
    String enc=printEncryptionType(WiFi.encryptionType(i));
    data["ssid"] = WiFi.SSID(i);
    data["pass"] = (WiFi.encryptionType(i) == ENC_TYPE_NONE) ? "" : "*";
    data["dbm"] = WiFi.RSSI(i);
    data["channel"] = WiFi.channel(i);
    data["BSSIDstr"] = WiFi.BSSIDstr(i);
    data["enc"] = enc;
  }
  String root;
  json.printTo(root);
  server.send(200, "application/json", root);
}

void WiFi_STA_test(){
  if(WiFi.status() == WL_CONNECTED){
    return;
  }

  to_debug(2,"Connected WIFI");
    
  int cnt = WIFI_MAX_TRY;
  if (wifiMulti.run() == WL_CONNECTED) {
    to_debug( 2,"Connection error");
  }else{
    return;
  }
  /*while (cnt!=0 && WiFi.status() != WL_CONNECTED) {
    delay(500);
    cnt--;
    to_debug_process(2);
  }
  if(cnt==0){
    to_debug(2,"ERROR");
    to_debug(3,"Connection error to WIFI");
    return false;
  }*/
  
  to_debug( 2,"Connected to ",WiFi.SSID());
  //to_debug( 1,"Password",pass);
  config.mac=GetMacAddress();
  
  config.my_ip = IpAddress2String(WiFi.localIP());
  to_debug( 3,"IP address:",config.my_ip);
  to_debug( 2,"MAC address:",config.mac);
  return;
}

boolean WiFi_STA_begin(){
  WiFi.mode(WIFI_STA);
  // Wait for connection
  to_debug(1);
  //WiFi.begin ( StringToChar(ssid), StringToChar(pass));
  WiFi_STA_test();

  //to_debug( 2,"Connected to ",ssid);
  //to_debug( 1,"Password",pass);
}

boolean WiFi_AP_begin(){
    //wifiMulti.addAP(wifi_ssid, wifi_password);
  WiFi.mode(WIFI_AP);
  // Wait for connection
  to_debug(3,"Start WIFI Access Point");
  //WiFi.begin ( StringToChar(ssid), StringToChar(pass));

  IPAddress local_IP(192,168,4,1);
  IPAddress subnet(255,255,255,0);
  WiFi.softAPConfig(local_IP,local_IP,subnet);

  /* Set these to your desired credentials. */
  const char *ssid = wifi_ssid;
  const char *password = wifi_password;

  if(!WiFi.softAP(ssid, password)){
    to_debug(3,"Failed stert WIFI");
  }

  config.my_ip = IpAddress2String(WiFi.softAPIP());
  to_debug( 2,"SSID ",wifi_ssid);
  to_debug( 1,"Password",wifi_password);
  to_debug( 1,"IP", WiFi.softAPIP());
}

bool downloadFile(String url,String save_to){
  //Serial.println("[HTTP] Start download " + url + " >> " + save_to);
  bool out;
  out=false;
      HTTPClient http;

      // configure traged server and url
      //http.begin("https://192.168.1.12/test.html", "7a 9c f4 db 40 d3 62 5a 6e 21 bc 5c cc 66 c8 3e a1 45 59 38"); //HTTPS
      //http.begin("http://192.168.1.12/test.html"); //HTTP
      http.begin(url);

      // start connection and send HTTP header
      int httpCode = http.GET();

      // httpCode will be negative on error
      if(httpCode > 0) {
          // HTTP header has been send and Server response header has been handled
          //Serial.printf("[HTTP] GET... code: %d\n", httpCode);

          // file found at server
          if(httpCode == HTTP_CODE_OK) {
              String payload = http.getString();
              //Serial.println(payload);
              //Serial.println("[HTTP] load - ok");
              to_debug(2,payload,"- load");
              File f = SPIFFS.open("/"+save_to, "w");
              if (!f) {
                to_debug(2,"[HTTP] Failed to open file for writing");
                //Serial.println("[HTTP] Failed to open file for writing");
              }else{
                //Serial.println("[HTTP] Save - ok");
                //f.print(payload);
                http.writeToStream(&f);
                f.close();
                out=true;
              }
          }
      } else {
          to_debug(2,"[HTTP] GET... failed",http.errorToString(httpCode).c_str());
          //Serial.printf("[HTTP] GET... failed, error: %s\n", http.errorToString(httpCode).c_str());
      }
      http.end();
      return out;
}

void listNetworks() {
  String out;
  // scan for nearby networks:

  to_debug(2,"** Scan Networks **");
  int numSsid = WiFi.scanNetworks();
  if (numSsid == -1) {
    Serial.println("Couldn't get a wifi connection");
    return;
  }

  // print the list of networks seen:
  to_debug(2,"number of available networks:",numSsid);

  // print the network number and name for each network found:
  for (int thisNet = 0; thisNet < numSsid; thisNet++) {
    String enc=printEncryptionType(WiFi.encryptionType(thisNet));
    out+=(String)WiFi.SSID(thisNet)+"\t"+(String)WiFi.RSSI(thisNet)+"\t"+(String)WiFi.channel(thisNet)+"\t"+(String)WiFi.BSSIDstr(thisNet)+"\t"+enc+"\n";
    if(debug_lavel>=2){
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

  server.send ( 200, "text/html", out);
}
#endif