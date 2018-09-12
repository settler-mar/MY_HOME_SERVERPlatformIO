  #include <ESP8266httpUpdate.h>

  void auto_update_init(){
    //ESPhttpUpdate
    Serial.println(config.update_dir+"/"+config.update_file+".bin");
    t_httpUpdate_return ret = ESPhttpUpdate.update(config.update_dir+"/"+config.update_file+".bin");
    //t_httpUpdate_return  ret = ESPhttpUpdate.update("https://server/file.bin");

    switch (ret) {
      case HTTP_UPDATE_FAILED:
        Serial.printf("HTTP_UPDATE_FAILD Error (%d): %s", ESPhttpUpdate.getLastError(), ESPhttpUpdate.getLastErrorString().c_str());
        server.send ( 200, "text/html", "auto_update FAILED" );
        Serial.println();
        break;

      case HTTP_UPDATE_NO_UPDATES:
        Serial.println("HTTP_UPDATE_NO_UPDATES");
        server.send ( 200, "text/html", "auto_update NO_UPDATES" );
        break;

      case HTTP_UPDATE_OK:
        Serial.println("HTTP_UPDATE_OK");
        server.send ( 200, "text/html", "auto_update OK" );
        break;
    }
  }
  
  void auto_update_spiffs_init(){
    //ESPhttpUpdate
    if(!downloadFile(config.update_dir+"/spiffs/file_list.data","file_list.data")){
      server.send ( 200, "text/html", "update file list FAILED" );
      to_debug(3,"update file list FAILED");
      return;
    }

    File configFile = SPIFFS.open("/file_list.data", "r");
    if (!configFile) {
      server.send ( 200, "text/html", "Failed to open file list for reading" );
      to_debug(3,"Failed to open file list for reading");
      return;
    }
    while(configFile.available()) {
      String line = configFile.readStringUntil('\n');
      downloadFile(config.update_dir+"/spiffs/"+line,line);
    }
    server.send ( 200, "text/html", "update - finish" );
  }
  