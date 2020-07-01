#ifndef WEB_SERVER
#define WEB_SERVER

#include <ESP8266WebServer.h>
ESP8266WebServer server(80);

File fsUploadFile;

String getContentType(String filename) {
  if (server.hasArg("download")) return "application/octet-stream";
  else if (filename.endsWith(".htm")) return "text/html";
  else if (filename.endsWith(".html")) return "text/html";
  else if (filename.endsWith(".css")) return "text/css";
  else if (filename.endsWith(".js")) return "application/javascript";
  else if (filename.endsWith(".png")) return "image/png";
  else if (filename.endsWith(".gif")) return "image/gif";
  else if (filename.endsWith(".jpg")) return "image/jpeg";
  else if (filename.endsWith(".ico")) return "image/x-icon";
  else if (filename.endsWith(".xml")) return "text/xml";
  else if (filename.endsWith(".pdf")) return "application/x-pdf";
  else if (filename.endsWith(".zip")) return "application/x-zip";
  else if (filename.endsWith(".gz")) return "application/x-gzip";
  return "text/plain";
}

bool handleFileRead(String path) {
  Serial.println("handleFileRead: " + path);
  if (path.endsWith("/")) path += "index.htm";
  String contentType = getContentType(path);
  String pathWithGz = path + ".gz";
  if (SPIFFS.exists(pathWithGz) || SPIFFS.exists(path)) {
    if (SPIFFS.exists(pathWithGz))
      path = pathWithGz;
    File file = SPIFFS.open(path, "r");
    size_t sent = server.streamFile(file, contentType);
    return true;
  }
  return false;
}


boolean isStatic(String filename) {
  if (filename.endsWith(".css")) return  true;
  else if (filename.endsWith(".js")) return  true;
  else if (filename.endsWith(".png")) return true;
  else if (filename.endsWith(".gif")) return true;
  else if (filename.endsWith(".jpg")) return true;
  else if (filename.endsWith(".jpeg")) return true;
  else if (filename.endsWith(".ico")) return true;
  else if (filename.endsWith(".html")) return  true;
  else if (filename.endsWith(".json") && handleFileRead(filename)) return  true;
  return false;
}

void handleNotFound() {
  if(handleFileRead(server.uri())) return;
  
  String message = "File Not Found\n\n";
  message += "URI: ";
  message += server.uri();
  message += "\nMethod: ";
  message += ( server.method() == HTTP_GET ) ? "GET" : "POST";
  message += "\nArguments: ";
  message += server.args();
  message += "\n";

  for ( uint8_t i = 0; i < server.args(); i++ ) {
    message += " " + server.argName ( i ) + ": " + server.arg ( i ) + "\n";
  }
  message +="=================";

  server.send ( 404, "text/plain", message );
}

void handleFileUpload(){
  #ifdef ESP_auth_def
    if(!is_authentified()) return;
  #endif
  
  if(server.uri() != "/edit") return;
  HTTPUpload& upload = server.upload();
  if(upload.status == UPLOAD_FILE_START){
    String filename = upload.filename;
    if(!filename.startsWith("/")) filename = "/"+filename;
    Serial.print("handleFileUpload Name: ");
    Serial.println(filename);
    fsUploadFile = SPIFFS.open(filename, "w");
    filename = String();
  } else if(upload.status == UPLOAD_FILE_WRITE){
    //DBG_OUTPUT_PORT.print("handleFileUpload Data: "); DBG_OUTPUT_PORT.println(upload.currentSize);
    if(fsUploadFile)
      fsUploadFile.write(upload.buf, upload.currentSize);
  } else if(upload.status == UPLOAD_FILE_END){
    if(fsUploadFile)
      fsUploadFile.close();
    Serial.print("handleFileUpload Size: ");
    Serial.println(upload.totalSize);
    Serial.print("handleFileUpload to: ");
    Serial.println(upload.filename);
  }
}

void handleFileDelete(){
  if(server.args() == 0) return server.send(500, "text/plain", "BAD ARGS");
  String path = server.arg(0);
  Serial.println("handleFileDelete: " + path);
  if(path == "/")
    return server.send(500, "text/plain", "BAD PATH");
  if(!SPIFFS.exists(path))
    return server.send(404, "text/plain", "FileNotFound");
  SPIFFS.remove(path);
  server.send(200, "text/plain", "");
  path = String();
}

void handleFileCreate(){
  if(server.args() == 0)
    return server.send(500, "text/plain", "BAD ARGS");
  String path = server.arg(0);
  Serial.println("handleFileCreate: " + path);
  if(path == "/")
    return server.send(500, "text/plain", "BAD PATH");
  if(SPIFFS.exists(path))
    return server.send(500, "text/plain", "FILE EXISTS");
  File file = SPIFFS.open(path, "w");
  if(file)
    file.close();
  else
    return server.send(500, "text/plain", "CREATE FAILED");
  server.send(200, "text/plain", "");
  path = String();
}

void handleFileList() {
  if(!server.hasArg("dir")) {server.send(500, "text/plain", "BAD ARGS"); return;}
  
  String path = server.arg("dir");
  Serial.println("handleFileList: " + path);
  Dir dir = SPIFFS.openDir(path);
  path = String();

  String output = "[";
  while(dir.next()){
    File entry = dir.openFile("r");
    if (output != "[") output += ',';
    bool isDir = false;
    isDir=(entry.size()==0);
    
    output += "{\"type\":\"";
    output += (isDir)?"dir":"file";
    output += "\",\"size\":\"";
    output += formatBytes(entry.size());
    output += "\",\"name\":\"";
    output += String(entry.name()).substring(1);
    output += "\"}";
    entry.close();
  }
  
  output += "]";
  server.send(200, "text/json", output);
}

void main_values(){
  Serial.println("Generate values json");

  DynamicJsonBuffer jsonBuffer;
  JsonArray& root = jsonBuffer.createArray();

  {
    JsonArray& array = root;
    JsonObject& data = array.createNestedObject();
    data["title"]="ip";
    data["href"]="";
    data["code"]="ip";
    data["type"]="in.text";
    data["val"]=config.my_ip;
  }
  {
    JsonArray& array = root;
    JsonObject& data = array.createNestedObject();
    data["title"]="ssid";
    data["href"]="";
    data["code"]="wifi";
    data["type"]="in.text";
    data["val"]=config.ssid;
  }
  {
    JsonArray& array = root;
    JsonObject& data = array.createNestedObject();
    data["title"]="rssi";
    data["href"]="";
    data["code"]="rssi";
    data["type"]="in.text";
    data["val"]=config.rssi;
  }

  valModel(_firstModel,root);

  String out;
  root.printTo(out);
  server.send ( 200, "text/html", out );
}

#ifdef WEB_REBOOT
  void softRestart(){
    server.send ( 200, "text/html", "reset...." );
    delay(100);
    //ESP.restart();
    //ESP.reset();
    //delay(100);
    WiFi.forceSleepBegin();
    wdt_reset(); 
    ESP.restart(); 
    while(1)wdt_reset();
  }
#endif

void main_info(){
  String out=(String)FR_NAME+"\n";
  out+=(String)VERSION+"\n";
  out+=config.name+"\n";
  out+=(String)ESP.getChipId()+"\n";
  out+=(String)ESP.getFlashChipRealSize()+"\n";
  out+=(String)ESP.getFlashChipSpeed()+"\n";
  out+=(String)ESP.getVcc()+"\n";
  out+=(String)WiFi.SSID()+"\n";
  out+=(String)WiFi.RSSI()+"\n";
  
  server.send ( 200, "text/html", out);
}

void firmware_config(){
    String out=config.name+"\n";
    Dir dir = SPIFFS.openDir("/config");
    while (dir.next()) {
        out+="\n";
        out+=dir.fileName()+"   ";

        File f = dir.openFile("r");
        if (!f){
            out="Read error\n\n";
            continue;
        }

        out+=String(f.size());
        out+="\n---\n";

        while(f.available()) {
           out += f.readStringUntil('\n');
           out+="\n";
        }
    }
    server.send ( 200, "text/html", out);
}

void main_i2c(){
  DynamicJsonBuffer jsonBuffer;
  JsonArray& root = jsonBuffer.createArray();

  byte error, address;
  int nDevices;
  nDevices = 0;

  for(address = 1; address < 127; address++ )
  {
    // The i2c_scanner uses the return value of
    // the Write.endTransmisstion to see if
    // a device did acknowledge to the address.
    Wire.beginTransmission(address);
    error = Wire.endTransmission();
 
    if (error == 0)
    {
      JsonObject& data = root.createNestedObject();
      data["addr"]="0x"+PrintBytes(address);
      data["status"]="ok";
 
      nDevices++;
    }
    else if (error==4)
    {
      JsonObject& data = root.createNestedObject();
      data["addr"]="0x"+PrintBytes(address);
      data["status"]="err";
    }    
  }

  String out;
  root.printTo(out);
  server.send ( 200, "text/html", out );
}

void HTTP_route(){
  String uri = server.uri();
  int method = server.method();

  if(isStatic(uri)){
    handleNotFound ();
    return;
  }

  #ifdef ESP_auth_def
    if (!is_authentified()){
      loginRoute();
      return;
    }
  #endif
  
  if(uri == "/i2c") return main_i2c();  
  if(uri == "/config") return main_config();
  if(uri == "/values")return main_values ();
  if(uri == "/wifi.json")return handle_wifi_scan();
  if(uri == "/info")return main_info ();
  if(uri == "/config.json") return firmware_config();
  ///if(uri == "/firmware_config")return firmware_config ();//данные для congih.h
  if(uri == "/networks")return listNetworks ();

  #ifdef wifi_ota
    if(uri == "/wifi_ota")return wifi_ota_init();
  #endif

  #ifdef wifi_update
    if(uri == "/auto_update")return auto_update_init();
    if(uri == "/auto_update_spiffs")return auto_update_spiffs_init();
  #endif

  #ifdef WEB_REBOOT
    if(uri == "/restart")return softRestart();
  #endif

  #ifdef FILE_EDIT
    //list directory
    if(uri == "/list" && method==HTTP_GET)return handleFileList();
    //load editor
    if(uri == "/edit" && method==HTTP_GET){
      if(!handleFileRead("/edit.htm")) server.send(404, "text/plain", "FileNotFound");
      return;
    };
    //create file
    if(uri == "/edit" && method==HTTP_PUT)return handleFileCreate();
    //delete file
    if(uri == "/edit" && method==HTTP_DELETE) return handleFileDelete();
    //first callback is called after the request has ended with all parsed arguments
    //second callback handles file uploads at that location
    /*if(uri == "/edit" && method==HTTP_POST){ 
      handleFileUpload();
      server.send(200, "text/plain", ""); 
      return;
    }*/
  #endif

  //Serial.print("httpModel  ");
  //Serial.println(uri);
  if(httpModel(_firstModel,uri))return;

  handleNotFound ();
}

void indexPage(){
  to_debug(2,"HTTP","index");
  handleFileRead("/index.html");
}

void nav_menu_config(){
  DynamicJsonBuffer jsonBuffer;
  JsonArray& root = jsonBuffer.createArray();

  {
    JsonObject& data = root.createNestedObject();
    data["title"]="Base";
    data["url"]="/#config";
  }
  {
    JsonObject& data = root.createNestedObject();
    data["title"]="WI-FI";
    data["url"]="/#config-wifi";
  }
  #ifdef MQTT_CLIENT
    {
      JsonObject& data = root.createNestedObject();
      data["title"]="Mqtt";
      data["url"]="/#config-mqtt";
    }
  #endif

  #ifdef ESP_auth_def
    {
      JsonObject& data = root.createNestedObject();
      data["title"]="User";
      data["url"]="/#config-user";
    }
  #endif

  File configFile = SPIFFS.open("/nav_config.json", "w");
  if (!configFile) {
    to_debug(3,"Failed to open config file for writing");
    return;
  }

  root.printTo(configFile);
  to_debug(3,"Create new menu (nav_config.json)");
}

void nav_menu(){
  DynamicJsonBuffer jsonBuffer;
  JsonArray& root = jsonBuffer.createArray();
  {
    JsonObject& data = root.createNestedObject();
    data["title"]="Status";
    data["url"]="/";
  }

  {
    JsonObject& data = root.createNestedObject();
    data["title"]="Configuration";
    data["url"]="/#config";
  }

  navModel(_firstModel,root);

  #ifdef FILE_EDIT
  {
    JsonObject& data = root.createNestedObject();
    data["title"]="File manager";
    data["url"]="/edit";
  }
  #endif

  #ifdef wifi_ota
    {
      JsonObject& data = root.createNestedObject();
      data["title"]="ON OTA";
      data["url"]="/wifi_ota";
    }
   #endif
   #ifdef wifi_update
    {
      JsonObject& data = root.createNestedObject();
      data["title"]="UPDATE FROM NET";
      data["url"]="/auto_update";
    }
    {
      JsonObject& data = root.createNestedObject();
      data["title"]="UPDATE spiffs";
      data["url"]="/auto_update_spiffs";
    }
  #endif

  #ifdef WEB_REBOOT
  {
    JsonObject& data = root.createNestedObject();
    data["title"]="restart";
    data["url"]="/restart";
  }
  #endif

  File configFile = SPIFFS.open("/nav.json", "w");
  if (!configFile) {
    to_debug(3,"Failed to open config file for writing");
    return;
  }

  int bytesWritten = root.printTo(configFile);

  if (bytesWritten > 0) {
    to_debug(3,"File was written", bytesWritten); 
  } else {
    to_debug(3,"File write failed");
  }

  to_debug(3,"Create new menu (nav.json)");
}

void server_init(){
  nav_menu();
  nav_menu_config();
  
  to_debug(3,"WEB SERVER on port 80");
  server.on ( "/", indexPage );

  #ifdef FILE_EDIT
    //first callback is called after the request has ended with all parsed arguments
    //second callback handles file uploads at that location
    server.on("/edit", HTTP_POST, [](){ server.send(200, "text/plain", ""); }, handleFileUpload);
  #endif
  
  server.onNotFound ( HTTP_route );
  server.begin();
}


#endif
