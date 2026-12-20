// Core 3 (IDF 5) added an implicit `IPAddress(const char*)` ctor, which makes
// string-literal calls ambiguous between the String and IPAddress overloads.
// Declare the stricter `const char*` overloads up front so they win against
// the implicit conversion from the first call site.
void to_debug(int lavel, const char* txt, const char* param);
void to_debug(int lavel, String txt, const char* param);

#ifdef WEB_DEBUG
bool webDebugAllowed(int lavel) {
  // Keep diagnostic traffic from starving the main loop and the WS server.
  // Level 1 messages are important events and are always delivered.
  if (lavel <= 1)
    return true;

  static uint32_t window_started = 0;
  static uint8_t window_count = 0;
  uint32_t now = millis();
  if (window_started == 0 || (uint32_t)(now - window_started) >= 1000) {
    window_started = now;
    window_count = 0;
  }
  if (window_count >= 10)
    return false;
  window_count++;
  return true;
}
#endif

void to_debug(int lavel, String txt, String param) {
#ifdef WEB_DEBUG
  if (webDebugAllowed(lavel)) {
    String d = "console#" + txt + "    " + param;
    queueSocketBroadcast(d);
  }
#endif

  if (lavel <= debug_lavel)
    return;

  Serial.print(txt);
  Serial.print("    ");
  Serial.println(param);
}

void to_debug(int lavel, String txt, IPAddress param) {
#ifdef WEB_DEBUG
  if (webDebugAllowed(lavel)) {
    String d = "console#" + txt + "    " + param.toString();
    queueSocketBroadcast(d);
  }
#endif

  if (lavel <= debug_lavel)
    return;

  Serial.print(txt);
  Serial.print("    ");
  Serial.println(param);
}

void to_debug(int lavel, String txt, unsigned char param) {
#ifdef WEB_DEBUG
  if (webDebugAllowed(lavel)) {
    String d = "console#" + txt + "    " + param;
    queueSocketBroadcast(d);
  }
#endif

  if (lavel <= debug_lavel)
    return;

  Serial.print(txt);
  Serial.print(" ");
  Serial.println(param);
}

void to_debug_process(int lavel) {
  if (lavel <= debug_lavel)
    return;
  Serial.print(".");
}

void to_debug(int lavel, String txt) {
  to_debug(lavel, txt, "");
}

void to_debug(int lavel, const char* txt) {
  to_debug(lavel, String(txt), "");
}

void to_debug() {
  to_debug(3, "", "");
}

void to_debug(int lavel) {
  to_debug(lavel, "", "");
}

// Arduino-ESP32 Core 3 made IPAddress constructible from `const char*` without
// `explicit`, which makes to_debug(int, "foo", "bar") ambiguous between the
// String and IPAddress overloads. These forwarders are a stricter match for
// string-literal arguments and keep the overload set unambiguous.
void to_debug(int lavel, const char* txt, const char* param) {
  to_debug(lavel, String(txt), String(param));
}

void to_debug(int lavel, String txt, const char* param) {
  to_debug(lavel, txt, String(param));
}
