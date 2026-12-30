#ifndef CONVERT_TYPE
#define CONVERT_TYPE

bool parseByteField(const String &text, size_t start, size_t end, byte limit, byte &value) {
  if (start >= end || end > text.length())
    return false;
  unsigned result = 0;
  for (size_t i = start; i < end; i++) {
    if (text[i] < '0' || text[i] > '9')
      return false;
    result = result * 10 + text[i] - '0';
    if (result > limit)
      return false;
  }
  value = result;
  return true;
}

// Старый интерфейс dataIn резервирует 255 для адреса без канала.
byte splitChannel(const String &address, char separator, String &base) {
  int pos = address.lastIndexOf(separator);
  byte channel;
  if (pos <= 0 || address.length() - pos > 4 ||
      !parseByteField(address, pos + 1, address.length(), 254, channel))
    return 255;
  base = address.substring(0, pos);
  return base.length() == (size_t)pos ? channel : 255;
}

// convert a single hex digit character to its integer value (from https://code.google.com/p/avr-netino/)
byte h2int(char c) {
  if (c == '0')
    return 0;
  if (c == '1')
    return 1;
  if (c == '2')
    return 2;
  if (c == '3')
    return 3;
  if (c == '4')
    return 4;
  if (c == '5')
    return 5;
  if (c == '6')
    return 6;
  if (c == '7')
    return 7;
  if (c == '8')
    return 8;
  if (c == '9')
    return 9;
  if (c == 'a')
    return 10;
  if (c == 'b')
    return 11;
  if (c == 'c')
    return 12;
  if (c == 'd')
    return 13;
  if (c == 'e')
    return 14;
  if (c == 'f')
    return 15;
  return (0);
}

char c2h(char c) { return "0123456789ABCDEF"[0x0F & (unsigned char)c]; }

String longToColorString(long c) {
  String s;
  if (c == -1) {
    return "";
  }s = String(c, HEX);
  s.toUpperCase();
  while (s.length() < 6) {
    s = "0" + s;
  }return s;
}

long StringToInt(String txt) {
  long buf;
  buf = txt.toInt();
  return buf;
}

byte isTrue(String str) {
  int v = StringToInt(str);
  return v > 0 ? 1 : 0;
}

word StringToWord(const String &txt) {
  word buf = 0;
  for (size_t v = 0; v < txt.length(); v++) {
    char digit = txt.charAt(v);
    if (digit < '0' || digit > '9')
      break;
    buf = buf * 10 + digit - '0';
  }
  return buf;
}

//const char* StringToChar(String txt){
/*char out[txt.length()+1];
 txt.toCharArray(out, txt.length()+1);
 //Serial.println(out);
 //Serial.println(txt.length());
 //return (char *)out; /**/
/*const char *p = const_cast<char*>(txt.c_str());
  Serial.println(txt);
  Serial.println(out);
  Serial.println((char *)out);
  Serial.println(p);*/
//return const_cast<char*>(txt.c_str());

//}

String uint_8_toString(uint8_t* str) {
  return String((char*)str);
}

uint8_t red(uint32_t c) {
  return 0xff & (c >> 8);
}
uint8_t green(uint32_t c) {
  return 0xff & (c >> 16);
}
uint8_t blue(uint32_t c) {
  return 0xff & (c);
}

#ifndef StringToChar
#define StringToChar(txt) (const_cast<char *>(txt.c_str()))
#endif
#ifndef StringToCharH
#define StringToCharH(txt) (const_cast<char *>(txt.c_str()))
#endif

uint16_t byte2word(uint8_t h, uint8_t l) {
  return (h << 8) | l;
}
inline byte word2highByte(uint16_t data) { return (byte)(data >> 8); };
inline byte word2lowByte(uint16_t data) { return (byte)(data & 0x00FF); };

//char* StringToCharH(String txt){
/*char out[txt.length()+1];
 txt.toCharArray(out, txt.length()+1);
 Serial.println();
 Serial.println(out);
 Serial.println(txt);
 Serial.println((char *)out);
 Serial.println(txt.length());


 return (char *)out; */
//char *p = const_cast<char*>(txt.c_str());
//  return const_cast<char*>(txt.c_str());
//}

void parseBytes(const char* str, char sep, byte* bytes, int maxBytes, int base) {
  for (int i = 0; i < maxBytes; i++) {
    bytes[i] = strtoul(str, NULL, base); // Convert byte
    str = strchr(str, sep);              // Find next separator
    if (str == NULL || *str == '\0') {
      break; // No more separators, exit
    }  str++; // Point to next character after separator
  }
}

String clearString(String inp) {
  String out = inp;
  //for (int i = 0; i < maxBytes; i++) {
  //Serial.println(inp);
  //Serial.println(inp.length());
  return out;
}

IPAddress StringToIp(String ip_addr) {
  IPAddress local_IP;
  bool x = local_IP.fromString(ip_addr);
  return local_IP;
}

float StringToFloat(const String &chislo) {
  return chislo.length() ? atof(chislo.c_str()) : 0;
}
/*
float StringToFloat(String chislo) {
  char simw;
  String tmp = "";
  float tmp_f;
  float out;
  byte i;
  byte str_l;

  //Serial.println(chislo);
  str_l = chislo.length();
  //разбиваем число на целое и дробные части
  i = 0;
  simw = chislo[i];
  while ((simw != '.') && (simw != ',') && (i < str_l)) {
    i++;
    simw = chislo[i];
  }if (str_l == i) {
    out = chislo.toInt();
    return out;
  }

  //просчет целой части
  chislo = chislo + "00";
  tmp = chislo.substring(0, i);
  out = tmp.toInt();

  //ghjcxtn lhj,yjq xfcnb
  tmp = chislo.substring(i + 1, i + 3);
  tmp_f = tmp.toInt();
  tmp_f = tmp_f / 100;

  //объединяем результат
  out = out + tmp_f;

  return out;
}*/

long StringHEXToInt(String txt) {
  char* s = StringToChar(txt);
  long x = 0;
  for (byte i = 0; i < txt.length(); i++) {
    char c = *s;
    if (c >= '0' && c <= '9') {
      x *= 16;
      x += c - '0';
    } elif(c >= 'A' && c <= 'F') {
      x *= 16;
      x += (c - 'A') + 10;
    } elif(c >= 'a' && c <= 'f') {
      x *= 16;
      x += (c - 'a') + 10;
    }  //else break;
    s++;
  }return x;
}

String IpAddress2String(const IPAddress& ipAddress) {
  return String(ipAddress[0]) + String(".") +
    String(ipAddress[1]) + String(".") +
    String(ipAddress[2]) + String(".") +
    String(ipAddress[3]);
}

uint32_t color_wheel_br(int pos, byte br) {
  byte r = 0;
  byte g = 0;
  byte b = 0;
  if (pos == 256) {
    r = 255;
    g = 255;
    b = 255;
  }
  else {
    pos = pos % 255;
    pos = pos * 6;
    if (pos <= 255) {
      b = pos;
      r = 255;
    } elif(pos < 510) {
      pos = 510 - pos;
      r = pos;
      b = 255;
    } elif(pos < 765) {
      pos = pos - 510;
      g = pos;
      b = 255;
    } elif(pos < 1020) {
      pos = 1020 - pos;
      b = pos;
      g = 255;
    } elif(pos < 1275) {
      pos = pos - 1020;
      r = pos;
      g = 255;
    }
    else {
      pos = 1530 - pos;
      g = pos;
      r = 255;
    }
  }if (br < 255) {
    r = br * r / 255;
    g = br * g / 255;
    b = br * b / 255;
  }
  return ((uint32_t)r << 16) | ((uint32_t)g << 8) | b;
}

uint32_t color_wheel(int pos) {
  return color_wheel_br(pos, 255);
}
#endif