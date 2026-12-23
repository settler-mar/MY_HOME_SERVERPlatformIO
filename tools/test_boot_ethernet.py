"""Test the Ethernet startup and retry logic without real network access."""
from pathlib import Path
from subprocess import run
from tempfile import TemporaryDirectory

source = r'''
#include <cassert>
#include <cstdint>
#define ETH_PHY_ADDR 1
#define ETH_PHY_MDC 23
#define ETH_PHY_MDIO 18
#define ETH_CLK_MODE 0
#define ETH_PHY_TYPE 1
#define ESP32
using byte = uint8_t;
using eth_phy_type_t = int;
struct String {
  String() {}
  String(int) {}
  String(const char*) {}
  String operator+(String) const { return {}; }
};
struct IPAddress {
  int first;
  IPAddress(int value = 0, int = 0, int = 0, int = 0) : first(value) {}
  int operator[](int) const { return first; }
  bool operator!=(IPAddress addr) const { return first != addr.first; }
};
struct Config_srtuct {
  bool eth_use_dhcp = true;
  IPAddress eth_dns, eth_gateway, eth_ip, eth_subnet;
  String mac, my_ip;
} config;
bool ethIsConnected;
enum {HIGH, OUTPUT};
void pinMode(int, int) {}
void digitalWrite(int, int) {}
void delay(int) { assert(false); }
void to_debug(int, String, String) {}
void to_debug(int, String) {}
void to_debug(int, const char*) {}
void to_debug(int, String, IPAddress) {}
String IpAddress2String(const IPAddress&) { return {}; }
void pub_value(String, String) {}
uint32_t now;
uint32_t millis() { return now; }
struct {
  int calls = 0, ends = 0, failures = 0, configs = 0;
  bool partial = false, link = false;
  IPAddress ip;
  bool begin(int,int,int,int,int,int) { return ++calls > failures; }
  void end() { ++ends; }
  bool handle() { return partial; }
  bool linkUp() { assert(calls > failures); return link; }
  IPAddress localIP() { assert(calls > failures); return ip; }
  bool config(IPAddress,IPAddress,IPAddress,IPAddress) { ++configs; return true; }
  String macAddress() { assert(calls > failures); return {}; }
  int linkSpeed() { return 100; }
  bool fullDuplex() { return true; }
} ETH;
#include "EthernetMY.h"
int main() {
  now = UINT32_MAX - 1000;
  ETH.failures = 1;
  ethernetMulti.init();
  assert(ETH.calls == 1 && ETH.ends == 1 && ethernetMulti.getProblemLevel() == 3);
  now += 4999;
  ethernetMulti.run();
  assert(ETH.calls == 1);
  now++;
  ethernetMulti.run();
  assert(ETH.calls == 2 && ethernetMulti.getProblemLevel() == 1 && !ethIsConnected);
  ETH.link = true;
  ethernetMulti.run();
  assert(ethernetMulti.getProblemLevel() == 2 && !ethIsConnected);
  ETH.ip.first = 10;
  ethernetMulti.run();
  assert(ethIsConnected && !ETH.configs && !ethernetMulti.getProblemLevel());
  ETH.link = false;
  now += 10000;
  ethernetMulti.run();
  assert(!ethIsConnected && ETH.calls == 2);
  EthernetMY offline;
  ETH.calls = ETH.ends = 0;
  ETH.failures = 10;
  config.eth_use_dhcp = false;
  config.eth_gateway.first = config.eth_ip.first = config.eth_subnet.first = 10;
  offline.init();
  for (int i = 0; i < 10; ++i) { now += 5001; offline.run(); }
  assert(ETH.calls == 3 && ETH.ends == 3 && !ETH.configs && offline.getProblemLevel() == 3);
  EthernetMY partial;
  ETH.partial = true;
  partial.init();
  now += 5001;
  partial.run();
  assert(ETH.calls == 4 && ETH.ends == 3 && partial.getProblemLevel() == 3);
  EthernetMY fixed;
  ETH.partial = false;
  ETH.failures = 5;
  fixed.init();
  now += 5000;
  fixed.run();
  assert(ETH.calls == 6 && ETH.configs == 1);
}
'''
base = Path(__file__).resolve().parents[1] / 'src/base'
with TemporaryDirectory() as folder:
    folder = Path(folder)
    (folder / 'ETH.h').touch()
    run(['g++', '-std=c++11', '-O2', '-I', folder, '-iquote', base, '-x', 'c++', '-', '-o', folder / 'test'],
        input=source, text=True, check=True)
    run([folder / 'test'], cwd=folder, check=True)
print('Ethernet retries, rollover, partial init, static IP, link and DHCP checks passed')
