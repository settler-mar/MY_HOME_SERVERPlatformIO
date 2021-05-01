WebSocketsServer webSocket(81);

void ModelSetLocalStart(String,String);

struct local_h  {
  String addr;
  String val;
} local_history[6];

int local_history_cnt;

void webSocketEvent(uint8_t num, WStype_t type, uint8_t * payload, size_t length) {
    //Serial.println("webSocketEvent");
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
                to_debug( 1, "webSocket", "new connect "+ip);
				// send message to client
				webSocket.sendTXT(num, "Connected");
            }
            break;
        case WStype_TEXT:
            String str_p = uint_8_toString(payload);
            to_debug( 1, "webSocket", String(num)+") get Text: "+ str_p);

            byte j = str_p.lastIndexOf("#");

            String v = str_p.substring(j+1);
            str_p = str_p.substring(0, j);
            Serial.println("webSocketEvent local start");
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

void local_pub_reset(){
  local_history_cnt=-1;
}


void ModelSendSocket(String adress,String val){
  webSocket.broadcastTXT(adress+"#"+val);
}

void ModelSetLocalStart(String adress,String val,String str_p08, byte j){
  ModelSendSocket(adress,val);
  DataSetStart("l"+adress,val,"l"+str_p08, j);
}

void ModelSetLocalStart(String adress,String val){
    byte  j;
    
    // проверяем есть ли такой адрес
    for(j=0;j<=local_history_cnt;j++){
        if(local_history[j].addr==adress){
            if(local_history[j].val==val){ // если в адресе совпало значение то выходим
                return;
            }else{
                // если совпал только адрес, то сдвигаем все последующие
                for (byte i=j;i<local_history_cnt-1;i++){
                  local_history[i].addr=local_history[j+1].addr;
                  local_history[i].val=local_history[j+1].val;
                }
                local_history_cnt--;
                break;
            }
        }
    }
    //to_debug(2,"local_history_cnt",local_history_cnt);
    //to_debug(2,adress,val);
  
    if(local_history_cnt==5){
      for(j=0;j<local_history_cnt;j++){
        local_history[j].addr=local_history[j+1].addr;
        local_history[j].val=local_history[j+1].val;
      }
      //to_debug(3,"local_history","full");
    }else{
      local_history_cnt++;  
    }
    local_history[local_history_cnt].addr=adress;
    local_history[local_history_cnt].val=val;

    j = adress.lastIndexOf(".");
    String str_p08="";

    if(j>0 && adress.length()-4<j){ //что б ограничить 2-мя знаками 
        str_p08 = adress.substring(0, j);
        j= StringToInt( adress.substring(j+1));
    }else{
        j=-1;
    }
    // Serial.print("Start loacal ");
    // Serial.print(adress);
    // Serial.print("  ");
    // Serial.println(val);
    ModelSetLocalStart(adress,val,str_p08, j);
}

void ModelSetLocalStart(String adress,int val){
    //Serial.println("webSocketEvent local pub float");
  ModelSetLocalStart(adress,String(val));
}

void ModelSetLocalStart(String adress,uint32_t val){
    //Serial.println("webSocketEvent local pub float");
  ModelSetLocalStart(adress,String(val));
}

void ModelSetLocalStart(String adress,float val){
    //Serial.println("webSocketEvent local pub float");
  ModelSetLocalStart(adress,String(val));
}

