String auth_ip ="";
//Check if header is present and correct
bool is_authentified(){

  #ifdef DEBUG_ENABLE
    if(debug_mode) return true;
  #endif
  
  String addr = server.client().remoteIP().toString();
  #ifdef MQTT_CLIENT
    if(addr==config.mqtt_server)return true;
  #endif

  if(auth_ip==addr)return true;

  return false;  
}


void handleLogin(String uri){
  //if(uri=="/main"){
  if(!uri.endsWith(".html")&&!uri.endsWith(".htm")){
    int method = server.method();
    if(method == HTTP_POST && server.hasArg("user") && server.hasArg("password")){

      DynamicJsonBuffer jsonBuffer;
      JsonObject& root = jsonBuffer.createObject();
  
      if(
        (server.arg ("user")==config.www_login || config.www_login=="") && 
        (server.arg ( "password" ) == config.www_password || config.www_password=="")
      ){
          root["msg"]="Login ok. Please reload page.";
          root["reload"]=true;
          auth_ip=server.client().remoteIP().toString();
      }else{
          root["msg"]="Login error.";
      }

      String out;
      root.printTo(out);
      server.send ( 200, "text/html", out );
    }
  }
  
  if(!handleFileRead("/index.html")){
    server.send(404, "text/plain", "FileNotFound");
  }
}

void loginRoute(){
  String uri = server.uri();
  if(isStatic(uri)){
    if(!handleFileRead(uri)){
      server.send(404, "text/plain", "FileNotFound");
    }
    return;
  }
 
  if(uri.endsWith(".json")){
    if(!handleFileRead("/pages/login.json")){
      server.send(404, "text/plain", "FileNotFound");
    }
    return;
  }

  handleLogin(uri);
  return;
}