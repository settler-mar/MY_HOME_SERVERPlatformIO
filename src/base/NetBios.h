#include <ESP8266NetBIOS.h>

void NetBios_init(){
    NBNS.begin(StringToChar(config.name));
    to_debug(3,"NetBIOS init");
}