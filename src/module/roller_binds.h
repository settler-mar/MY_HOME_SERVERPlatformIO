// https://www.mikrocontroller.net/attachment/378394/Problems_with_external_Interrupts.pdf
struct ROLLER_BLINDS_STRUCT {
  uint8_t   moto_dir;
  uint8_t   moto_on;
  uint8_t   counter_pin;
  byte      counter_type;
  uint8_t   end_pin;
  byte      end_type;
  String    name;
};


#define ROLLER_BLINDS_INTERRUPT_CB(f1,f2,i)\
  void ISR_PREFIX ROLLER_BLINDS_MODULE::f1(){roller_blinds_models[i]->interrupt_counter();};\
  void ISR_PREFIX ROLLER_BLINDS_MODULE::f2(){roller_blinds_models[i]->interrupt_end();};

#define ROLLER_BLINDS_INTERRUPT_SETUP(f1,f2,i)\
    case i:\
      if(data.counter_type){attachInterrupt ( digitalPinToInterrupt (data.counter_pin), f1, data.counter_type);}\
      if(data.end_type){attachInterrupt ( digitalPinToInterrupt (data.end_pin), f2, data.end_type);}\
      break;

class ROLLER_BLINDS_MODULE : public BaseModule { 
  public:  
    ROLLER_BLINDS_MODULE(ROLLER_BLINDS_STRUCT, byte);  
    void loop();
    void loopFast();
    void menuItem(JsonDocument& root);
    bool config_http(String url);
    void val(JsonDocument& root);
    void dataIn(String,String,String,byte);
    
    static void _interrupt_counter0();
    void static _interrupt_end0();
    #if ROLLER_BLINDS_COUNT>1 
      static void _interrupt_counter1();void static _interrupt_end1();
    #endif
    #if ROLLER_BLINDS_COUNT>2 
      static void _interrupt_counter2();void static _interrupt_end2();
    #endif

    void interrupt_counter();
    void interrupt_end();  
    String get_name(){return url;};
  private:
    boolean configJson();
    boolean load();
    void init();
    boolean save();
    void stop();
    void move(boolean);
  
    String baseJson="roller_binds.json";
    String url="roller_binds";
    String name;

    uint8_t   counter_pin;
    byte      counter_type;
    byte      counter_cnt = 0;
    uint8_t   end_pin;
    byte      end_type;
    byte      end_cnt = 0;
    uint8_t   moto_dir;
    uint8_t   moto_on;

    byte moto_dir_invert = 0;
    byte moto_on_invert = 0;

    volatile long count= 0; // текущая позиция
    volatile long end_pos= 0; // ожидаемая позиция
    volatile long max_pos=0;// максимальная позиция
    volatile byte dir = true; // аправление

    volatile boolean has_move=false; // было перемещение
    volatile boolean on_test = false; //режим калибровки
    volatile boolean is_move = false; //идет движение
/*    byte color = 0;
    String value = "0000";
    byte dot = 0;

    String addr_val = "m/ROLLER_BLINDS_MODULE/val";
    String addr_color = "m/ROLLER_BLINDS_MODULE/color";
    */
};

ROLLER_BLINDS_MODULE::ROLLER_BLINDS_MODULE(ROLLER_BLINDS_STRUCT data,byte index){
  name = data.name;
  url = "roller_binds-"+PrintBytes(index);


  counter_pin = data.counter_pin;
  counter_type = data.counter_type;
  end_pin = data.end_pin;
  end_type = data.end_type;

  moto_dir = data.moto_dir;
  moto_on = data.moto_on;

  //pinMode (data.moto_dir, OUTPUT);
  //pinMode (data.moto_on, OUTPUT);
  pinMode (data.counter_pin, INPUT);
  //pinMode (data.end_pin, INPUT);
  /*
  switch (index){
    ROLLER_BLINDS_INTERRUPT_SETUP(_interrupt_counter0,_interrupt_end0,0)
    #if ROLLER_BLINDS_COUNT>1 
      ROLLER_BLINDS_INTERRUPT_SETUP(_interrupt_counter1,_interrupt_end1,1)
    #endif
    #if ROLLER_BLINDS_COUNT>2 
      ROLLER_BLINDS_INTERRUPT_SETUP(_interrupt_counter2,_interrupt_end2,2)
    #endif
  }*/

  configJson();
  load();
  init();
}

void ROLLER_BLINDS_MODULE::stop(){
  digitalWrite(moto_on, moto_on_invert);
  is_move = false;
}

void ROLLER_BLINDS_MODULE::interrupt_counter(){
  has_move = true;
  if(dir){
    count++;
    if(count>=end_pos){
      stop();
    }
  }else{
    count--;
    if(count<=end_pos){
      stop();
    }
    if(on_test and count<0){
        max_pos-=count;
        count=0;
    }
  }
}

void ROLLER_BLINDS_MODULE::interrupt_end(){
  Serial.println("interrupt_end");
  count = 0;
  //stop();
}

void ROLLER_BLINDS_MODULE::move(boolean dir){
  is_move = true;
  digitalWrite(moto_dir, dir^moto_on_invert);
  digitalWrite(moto_on, !moto_on_invert);
}

boolean ROLLER_BLINDS_MODULE::configJson(){
  tryLoad("ROLLER BLINDS page",baseJson, JSON, 2024);

  JSON["title"]=name;
  JSON["url"]="/"+url;
  addProtocolList(JSON);

  configFile = FileFS.open("/pages/"+url+".json", "w");
  if (!configFile) {
    to_debug(3,"Failed to open JSON file for writing");
    return false;
  }
  serializeJson(JSON, configFile);
  return true;
}

boolean ROLLER_BLINDS_MODULE::load(){
  tryLoad("ROLLER_BLINDS load config","/config/"+url+".json", root, 1024);

  //loadStr(mqtt,"max_pos",root);
  loadInt(max_pos,"max_pos",root);
}

bool ROLLER_BLINDS_MODULE::save(){
  DynamicJsonDocument root(1024);

  varToDict(max_pos,"max_pos",root);
  //varToDict(mqtt,"mqtt",root);
  //varToDict(interval,"interval",root);

  trySave("ROLLER_BLINDS save config","/config/"+url+".json", root);
  return true;
}

void ROLLER_BLINDS_MODULE::init(){
}

void ROLLER_BLINDS_MODULE::loopFast(){
  if(!counter_type){
    byte d = digitalRead(counter_pin);
    if(!d){
      counter_cnt = 0;
    }else{
      #ifdef UN_drebizg 
        if(counter_cnt<UN_drebizg){
          counter_cnt++;
          if(counter_cnt==UN_drebizg){
            interrupt_counter();  
          }
        }
      #else
        if(counter_cnt == 0){
          counter_cnt = 1;
          interrupt_counter();
        }
      #endif
    }
  }
  if(!end_type){
    byte d = digitalRead(end_pin);
    if(!d){
      end_cnt = 0;
    }else{
      #ifdef UN_drebizg 
        if(end_cnt<UN_drebizg){
          end_cnt++;
          if(end_cnt==UN_drebizg){
            interrupt_end();  
          }
        }
      #else
        if(end_cnt == 0){
          end_cnt = 1;
          interrupt_end();
        }
      #endif
    }
  }
}

void ROLLER_BLINDS_MODULE::loop(){
  if(has_move){
    Serial.println(count);

    if(!is_move && on_test){
      save();
      on_test=false;
    }
    has_move = false;
  }

}

menuItemAdd(ROLLER_BLINDS_MODULE)

bool ROLLER_BLINDS_MODULE::config_http(String url_){
  if(url_!="/"+url) return false;

  DynamicJsonDocument root(1024);

  if (server.hasArg("interval")){
    //mqtt = server.arg("mqtt");
    max_pos = StringToInt(server.arg("max_pos"));
  }

  if (server.hasArg("calibration") && server.arg("interval")=="1"){
    on_test = true;
    move(false);
    end_pos = max_pos;
  }

  root["pos"] = count;
  root["max_pos"] = max_pos;
  root["calibration"] = 0;
  //root["interval"]=interval;

  /*if (server.hasArg("interval")){    
    if (!save()) {
      to_debug(3,"Failed to open config file for writing");
      root["err"]="Data updated error.";   
    }else{
      root["msg"]="Data updated.";      
    }
  }*/
  
  String out;
  serializeJson(root, out);
  server.send ( 200, "text/html", out );
  return true;
}

void ROLLER_BLINDS_MODULE::val(JsonDocument& root){
  /*JsonObject data = root.createNestedObject();
  data["title"]=name;
  data["href"]="/#"+url;
  data["code"]=url+".color";
  data["type"]="out.color";
  data["val"]=15;*/
  //data["mqtt"]=addr;
}

void ROLLER_BLINDS_MODULE::dataIn(String addr,String val,String addr08,byte j){
  
}

ROLLER_BLINDS_MODULE* roller_blinds_models[ROLLER_BLINDS_COUNT];

ROLLER_BLINDS_INTERRUPT_CB(_interrupt_counter0,_interrupt_end0,0)
#if ROLLER_BLINDS_COUNT>1 
  ROLLER_BLINDS_INTERRUPT_CB(_interrupt_counter1,_interrupt_end1,1)
#endif
#if ROLLER_BLINDS_COUNT>2 
  ROLLER_BLINDS_INTERRUPT_CB(_interrupt_counter2,_interrupt_end2,2)
#endif


void ROLLER_BLINDS_init() {
  //{1,2,3,RISING,4,RISING,"roller blinds"}
  ROLLER_BLINDS_STRUCT data[] = ROLLER_BLINDS;

  int cnt=COUNT(data);
  for(int i=0;i<cnt;i++){   
    roller_blinds_models[i] = new ROLLER_BLINDS_MODULE(data[i], i);

    addModel(roller_blinds_models[i]);
  }
}
