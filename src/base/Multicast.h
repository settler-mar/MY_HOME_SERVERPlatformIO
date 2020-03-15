#include <ESP8266mDNS.h>

void mDNS_init(){
    if (MDNS.begin(FR_NAME)) {
        MDNS.addService("http","tcp",80);
        MDNS.queryService("http", "tcp");

        to_debug(3,"mDNS init");
    }
}

void mDNS_update(){
    MDNS.update();
}

/*
nodejs bonjour-hap



*/