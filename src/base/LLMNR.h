#include <ESP8266LLMNR.h>

void LLMNR_init(){
    LLMNR.begin(FR_NAME);
    to_debug(3,"LLMNR init");
}