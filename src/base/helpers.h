
#ifndef HELPERS_H
#define HELPERS_H

// Check the Values is between 0-255
boolean checkRange(String Value) {
  if (Value.toInt() < 0 || Value.toInt() > 255) {
    return false;
  }
  else {
    return true;
  }
}

//format bytes
String formatBytes(size_t bytes) {
  if (bytes < 1024) {
    return String(bytes) + "B";
  } elif(bytes < (1024 * 1024)) {
    return String(bytes / 1024.0) + "KB";
  } elif(bytes < (1024 * 1024 * 1024)) {
    return String(bytes / 1024.0 / 1024.0) + "MB";
  }
  else {
    return String(bytes / 1024.0 / 1024.0 / 1024.0) + "GB";
  }
}

void setMaxListLen(DynamicJsonDocument& root, int l) {
  JsonArray array = root["data"];
  int arraySize = array.size();
  for (int i = 0; i < arraySize; i++) {
    if (array[i].containsKey("maxLine")) {
      array[i]["maxLine"] = l;
    }  
  }
}

void setParamToInput(DynamicJsonDocument& root, String name, String param, String value) {
  JsonArray array = root["data"];
  int arraySize = array.size();
  for (int i = 0; i < arraySize; i++) {
    if (array[i]["name"] == name) {
      array[i][param] = value;
    }  
}
}

void setParamToInput(DynamicJsonDocument& root, String name, String param, int value) {
  JsonArray array = root["data"];
  int arraySize = array.size();
  for (int i = 0; i < arraySize; i++) {
    if (array[i]["name"] == name) {
      array[i][param] = value;
    }  
}
}

void setParamToInput(DynamicJsonDocument& root, String name, String param, float value) {
  JsonArray array = root["data"];
  int arraySize = array.size();
  for (int i = 0; i < arraySize; i++) {
    if (array[i]["name"] == name) {
      array[i][param] = value;
    }  
}
}

void removeItemByName(JsonVariant root, String name) {
  JsonArray array = root;
  int arraySize = array.size();
  for (int i = 0; i < arraySize; i++) {
    String name_ = array[i]["name"];
    if (name_ == name) {
      array.remove(i);
    }
  }
}

void removeItemByValue(JsonVariant root, String name) {
  JsonArray array = root;
  int arraySize = array.size();
  for (int i = 0; i < arraySize; i++) {
    String name_ = array[i];
    if (name_ == name) {
      array.remove(i);
    }  
}return;
}

String stringIP(IPAddress addr) {
  String out;
  for (uint8_t i = 0; i < 4; i++) {
    out += String(addr[i]);
    if (i < 3)
      out += '.';
  }return out;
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

String PrintBytes(uint8_t* addr, uint8_t i, uint8_t count) {
  String out;
  for (; i < count; i++) {
    out += PrintBytes(addr[i]);
    if (i < count - 1)
      out += '-';
  }return out;
}

String PrintBytes(uint8_t* addr, uint8_t count) {
  return PrintBytes(addr, 0, count);
}

void string_to_addr(String txt, byte* addr) {
  //byte addr[8];
  byte a, b;
  for (int i = 0; i < 8; i++) {
    a = h2int(txt[i * 3]);
    b = h2int(txt[i * 3 + 1]);
    a = (a << 4);
    addr[i] = a + b;
  }return;
}
#endif

String Sfloat(String x, byte n = 2) {
  if (x == "-")
    return "-";
  if (x == "*")
    return "*";
  float v = StringToFloat(x);
  #ifdef ESP32
    return String(v);
  #else
    return String(v, n);
  #endif
}
#ifdef ESP32
String Sfloat(float x, byte n = 2) {
  return String(x);
}
#else
String Sfloat(float x, byte n = 2) {
  return String(x, n);
}
#endif

/*word mapW(word x, word in_min, word in_max, word out_min, word out_max){
  return (x - in_min) * (out_max - out_min) / (in_max - in_min) + out_min;
}*/

unsigned int f_div(unsigned int x, unsigned int y) {
  unsigned int result;
  result = (x - (x % y)) / y;
  return result;
}

byte doWeekCalc(int year, byte month, byte day) {
  if (month < 3) {
    year -= 1;
    month += 10;
  }
  else {
    month -= 2;
  }

  return (day + f_div(31 * month, 12) + year + f_div(year, 4) - f_div(year, 100) + f_div(year, 400)) % 7;
}

boolean comparison(float v1, const String &symbol, float v2) {
  if (symbol == "=") {
    return abs(v1 - v2) < 0.1;
  }if (symbol == "!=" or symbol == "<>") {
    return abs(v1 - v2) > 0.1;
  }if (symbol == ">") {
    return v1 > v2;
  }if (symbol == "<") {
    return v1 < v2;
  }if (symbol == ">=") {
    return v1 - v2 > -0.1;
  }if (symbol == "<=") {
    return v1 - v2 < 0.1;
  }return false;
}

boolean isFloat(String tString) {
  String tBuf;
  boolean decPt = false;

  if (tString.charAt(0) == '+' || tString.charAt(0) == '-')
    tBuf = &tString[1];
  else
    tBuf = tString;

  for (int x = 0; x < tBuf.length(); x++) {
    if (tBuf.charAt(x) == '.') {
      if (decPt)
        return false;
      else
        decPt = true;
    } elif(tBuf.charAt(x) < '0' || tBuf.charAt(x) > '9')
      return false;
  }return true;
}
