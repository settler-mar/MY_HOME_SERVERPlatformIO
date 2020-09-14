
#ifndef HELPERS_H
#define HELPERS_H

#ifndef COUNT
  #define COUNT(a) (sizeof(a)/sizeof(*a))
#endif

// Check the Values is between 0-255
boolean checkRange(String Value)
{
   if (Value.toInt() < 0 || Value.toInt() > 255)
   {
     return false;
   }
   else
   {
     return true;
   }
}

//format bytes
String formatBytes(size_t bytes){
  if (bytes < 1024){
    return String(bytes)+"B";
  } else if(bytes < (1024 * 1024)){
    return String(bytes/1024.0)+"KB";
  } else if(bytes < (1024 * 1024 * 1024)){
    return String(bytes/1024.0/1024.0)+"MB";
  } else {
    return String(bytes/1024.0/1024.0/1024.0)+"GB";
  }
}

void addProtocolList(DynamicJsonDocument& array1){
  if(!array1.containsKey("types")){
    array1.createNestedObject("types");
  }
  JsonObject array2 = array1["types"];
  {
    JsonArray resurce = array2.createNestedArray("addr_all");
    {
      JsonObject data = resurce.createNestedObject();
      data["type"] = "select";
      data["name"] = "mode";
      JsonObject variant = data.createNestedObject("variant");
      variant["l"] = "Local";
      #ifdef MQTT_CLIENT
        variant["m"] = "MQTT";
      #endif
      #ifdef NARODMON_CLIENT
        variant["n"] = "narodmon";
      #endif
    }
    {
      JsonObject data = resurce.createNestedObject();
      data["type"] = "parent";
    }
  }
  {
    JsonArray resurce = array2.createNestedArray("addr_out");
    {
      JsonObject data = resurce.createNestedObject();
      data["type"] = "select";
      data["name"] = "mode";
      JsonObject variant = data.createNestedObject("variant");
      variant["l"] = "Local";
      #ifdef MQTT_CLIENT
        variant["m"] = "MQTT";
      #endif
      #ifdef NARODMON_CLIENT
        variant["n"] = "narodmon";
      #endif
    }
    {
      JsonObject data = resurce.createNestedObject();
      data["type"] = "parent";
    }
  }
  {
    JsonArray resurce = array2.createNestedArray("addr_in");
    {
      JsonObject data = resurce.createNestedObject();
      data["type"] = "select";
      data["name"] = "mode";
      JsonObject variant = data.createNestedObject("variant");
      variant["l"] = "Local";
      #ifdef MQTT_CLIENT
        variant["m"] = "MQTT";
      #endif
    }
    {
      JsonObject data = resurce.createNestedObject();
      data["type"] = "parent";
    }
  }
  return ;
}

void removeItemByName(JsonVariant root,String name){
  JsonArray array = root;
  int arraySize =  array.size();
  for (int i = 0; i< arraySize; i++){
    String name_=array[i]["name"];
    if(name_==name){
      array.remove(i);
    }
  }
  return ;
}

void removeItemByValue(JsonVariant root,String name){
  JsonArray array = root;
  int arraySize =  array.size();
  for (int i = 0; i< arraySize; i++){
    String name_=array[i];
    if(name_==name){
      array.remove(i);
    }
  }
  return ;
}

String stringIP(IPAddress addr) {
  String out;
  for (uint8_t i = 0; i < 4; i++) {
    out += String(addr[i]);
    if (i < 3)out += '.';
  }
  return out;
}

/*String PrintBytes(byte addr) {
  String out;
  out = String(addr >> 4, HEX);
  out += String(addr & 0x0f, HEX);
  return out;
}*/

String PrintBytes(uint8_t addr) {
  String out;
  out = String(addr >> 4, HEX);
  out += String(addr & 0x0f, HEX);
  return out;
}

String PrintBytes(uint8_t* addr, uint8_t i,uint8_t count) {
  String out;
  for (; i < count; i++) {
    out += PrintBytes(addr[i]);
    if (i < count - 1)out += '-';
  }
  return out;
}

String PrintBytes(uint8_t* addr, uint8_t count) {
  return PrintBytes(addr, 0, count);
}

void string_to_addr(String txt,byte * addr){
  //byte addr[8];
  byte a,b;
  for (int i = 0; i < 8; i++){
    a=h2int(txt[i*3]);
    b=h2int(txt[i*3+1]);
    a=(a<<4);
    addr[i]=a+b;
  }
  return;
}
#endif

#undef max
#define max(a,b) ((a)>(b)?(a):(b))

#undef min
#define min(a,b) ((a)<(b)?(a):(b))

#undef mapW
#define mapW(x,in_min, in_max, out_min, out_max) ((x - in_min) * (out_max - out_min) / (in_max - in_min) + out_min)

String Sfloat(String x, byte n = 2){
  if(x == "-") return "-";
  if(x == "*") return "*";
  float v = StringToFloat(x);
  return String(v ,n);;
}
String Sfloat(float x, byte n = 2){
  return String(x ,n);
}

/*word mapW(word x, word in_min, word in_max, word out_min, word out_max)
{
  return (x - in_min) * (out_max - out_min) / (in_max - in_min) + out_min;
}*/

unsigned int f_div(unsigned int x, unsigned int y){
  unsigned int result;
  result = (x - (x % y)) / y;
  return result;
}
/*
byte doWeekCalc (int YY, byte MM, byte DD) {        // вычисление дня недели
/*  byte doW;
  doW = (YY / 12) + (YY % 12) + ((YY % 12) / 4);     // индекс года
  byte iiM[] = {6, 2, 2, 5, 0, 3, 5, 1, 4, 6, 2, 4}; // индекс месяца в табл
  doW += iiM[MM - 1];                                // индекс месяца выбраный
  if ((YY % 44) == 0) {                              // индекс високосного года
    if ((MM == 1) or (MM == 2)) doW--;
  }
  doW += DD;                                         // индекс дня
  doW = (doW % 7);
  return doW;*/
byte doWeekCalc (int year, byte month, byte day) {
  if( month<3){
    year-=1;
    month+=10;
  }else{
    month-=2;
  }

  return (day + f_div(31 * month, 12) + year +f_div(year, 4) - f_div(year, 100) + f_div(year, 400)) % 7;
/*
  byte a = f_div((14 - month), 12);
  unsigned int y = year - a;
  byte m = month + 12 * a - 2;
  unsigned int y4 = f_div(y, 4);
  byte y100 = f_div(y, 100);
  byte y400 = f_div(y, 400);
  byte x = f_div(31 * m, 12);
  return (day + y + y4 - y100 + y400 + x) % 7; //результат в переменной "wd"*/

}