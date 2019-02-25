WebSocketsServer webSocket(81);

void ModelSetLocalStart(String,String);

void webSocketEvent(uint8_t num, WStype_t type, uint8_t * payload, size_t length) {
    Serial.println("webSocketEvent");
    switch(type) {
        case WStype_DISCONNECTED:
            to_debug(1,"webSocket",String(num)+" Disconnected!");
            break;
        case WStype_CONNECTED:
            {
                String ip = stringIP(webSocket.remoteIP(num));
                to_debug(3,"webSocket conected",ip);
                #ifdef ESP_auth_def
                byte disconnect = 255;
                  #ifdef MQTT_CLIENT
                    if(ip==config.mqtt_server){
                        disconnect=0;
                    }
                  #endif
                  if(ip==auth_ip){
                    disconnect=0;
                  }
                  if(disconnect==255){
                    webSocket.disconnect(num);
                    return;
                  }
                #endif
                to_debug( 1, "webSocket", "new connect"+ip);
				// send message to client
				webSocket.sendTXT(num, "Connected");
            }
            break;
        case WStype_TEXT:
            String str_p = uint_8_toString(payload);
            to_debug( 1, "webSocket", String(num)+") get Text:"+ str_p);

            byte j = str_p.lastIndexOf("#");

            String v = str_p.substring(j+1);
            str_p = str_p.substring(0, j);
            //Serial.println("webSocketEvent local start");
            ModelSetLocalStart(str_p,v);
            //j = str_p.lastIndexOf(".");
            //String str_p08="";

            //if(j>0 && str_p.length()-4<j){ //что б ограничить 2-мя знаками 
            //    str_p08 = str_p.substring(0, j);
            //    j= StringToInt( str_p.substring(j+1));
            //}else{
            //    j=-1;
            //}
            //    
            //ModelSetLocal(_firstModel,str_p,v,str_p08,j);
            // send message to client
            // webSocket.sendTXT(num, "message here");

            // send data to all connected clients
            // webSocket.broadcastTXT("message here");
            break;
/*        case WStype_BIN:
            to_debug( 1, "webSocket", String(num)+"get binary");
            hexdump(payload, length);

            // send message to client
            // webSocket.sendBIN(num, payload, length);
            break;*/
    }

}

void ModelSetLocalStart(String adress,String val){
    byte  j = adress.lastIndexOf(".");
    String str_p08="";

    if(j>0 && adress.length()-4<j){ //что б ограничить 2-мя знаками 
        str_p08 = adress.substring(0, j);
        j= StringToInt( adress.substring(j+1));
    }else{
        j=-1;
    }
    //Serial.print("Start loacal ");
    //Serial.print(adress);
    //Serial.print("  ");
    //Serial.println(val);

    ModelSetLocal(_firstModel,adress,val,str_p08,j);
}

void local_pub(String adress,float val){
  webSocket.broadcastTXT(adress+"#"+String(val));
  //Serial.println("webSocketEvent local pub float");
  ModelSetLocalStart(adress,String(val));
}

void local_pub(String adress,String val){
  webSocket.broadcastTXT(adress+"#"+val);
  //Serial.println("webSocketEvent local pub string");
  ModelSetLocalStart(adress,val);
}