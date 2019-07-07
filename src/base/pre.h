void removeItemByName(JsonVariant,String);
void listNetworks();
void handle_wifi_scan();

#ifdef wifi_ota
  boolean wifi_ota_run=false;
  void wifi_ota_init();
#endif

#ifdef wifi_update
  void auto_update_init();
  void auto_update_spiffs_init();
#endif

#ifdef MQTT_CLIENT
  void mqtt_add_out(String);
#endif

String GetNmName();
String GetMacAddress();
String GetMacAddressL();
void to_debug(int, String, String);
void to_debug(int,String, unsigned char);