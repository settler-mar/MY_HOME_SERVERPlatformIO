"""Host test of actual TAC/KWS frame checks and TAC fragmented FC06 echo."""
from pathlib import Path
from subprocess import run
from tempfile import TemporaryDirectory
import sys

root = Path(__file__).resolve().parents[1]
modules = Path(sys.argv[1]) if len(sys.argv) > 1 else root / 'src/module'
head = r'''
#include <cstdint>
#include <iostream>
#include <string>
#include <vector>
using byte=uint8_t;
using String=std::string;
static uint32_t now;
uint32_t millis(){return now;}
void delay(int ms){now+=ms;}
static int publications;
void ModelSetLocalStart(String, const char*){++publications;}
void pub_value(String, const char*){++publications;}
struct Address {String text(){return "mtest";} bool empty() const {return false;}};
struct SerialMock {
  std::vector<byte> frame;
  uint32_t start=0, first=0, gap=0;
  unsigned pos=0;
  bool armed=false;
  bool available(){return armed && pos<frame.size() && uint32_t(now-start)>=first+gap*pos;}
  byte read(){return frame[pos++];}
  size_t readBytes(byte *p, size_t n){size_t i=0;while(i<n && available())p[i++]=read();return i;}
} serial;
#define RS485_SHARED_BUS
#define KWS306L_SERIAL serial
#define TAC11xx_SERIAL serial
#include "meter_retry.h"
struct RS485SharedGuard {operator bool(){return true;}};
enum {KWS306L_GET_INT=3,TAC11xx_GET_INT=3,KWS306L_PARAM_CNT=1,KWS306L_TYPE_W=2,TAC11xx_WRITE_SINGLE=6,TAC11XX_DEVICE_KWS303L=1,TAC11xx_RELAY_PARAM=0};
struct TAC11xx_data_params_struct {byte addr[4]={0,0,0,1};byte param_type=0;} KWS306L_data_params[1];
auto TAC11xx_get_param(byte,byte i){return i?nullptr:KWS306L_data_params;}
struct Device {
  byte addr_list[1]={7},addr_cnt=1,device_type[1]={TAC11XX_DEVICE_KWS303L};
  byte publishing_relay=255;
  int data[1][1]={{-99}}, data_send_local_data[1][1]={},data_send_data[1][1]={};
  Address out_addr;
  String url="tac";
  unsigned requests=0;
  void send_request(byte,byte,byte*,byte){serial.pos=0;serial.start=now;serial.armed=true;++requests;}
};
// Arduino String(byte) formats a decimal number.
struct AString : std::string {using std::string::string; AString(byte b):std::string(std::to_string(b)){} AString(int n):std::string(std::to_string(n)){} };
#define String AString
'''
body = head
for module, model in [('kws_306l','KWS306LModel'),('tac11xx','TACModel')]:
    text = (modules / (module + '.h')).read_text()
    body += 'struct '+model+' : Device {\n'
    for fn in ['uint16_t calculateCRC','bool check_crc','bool read_int'] + (['bool write_relay'] if model == 'TACModel' else []):
        start = text.index(fn.replace(' ', ' '+model+'::'))
        body += text[start:text.index('\n}',start)+2].replace(model+'::','')+'\n'
    body += '};\n'
body += r'''
#undef String
int failures=0;
void check(const char *label,bool ok){std::cout<<(ok?"PASS ":"FAIL ")<<label<<'\n';failures+=!ok;}
template<class T> void prepare(T &m,std::vector<byte> f,uint32_t first=0,uint32_t gap=0,bool bad=false){
  auto crc=m.calculateCRC(f.data(),f.size());f.push_back(byte(crc)^bad);f.push_back(byte(crc>>8));
  serial.frame=f;serial.armed=false;serial.first=first;serial.gap=gap;publications=0;
}
template<class T> void frames(const char* name){
  std::cout<<name<<'\n'; T m;
  auto test=[&](std::vector<byte> f,bool valid,const char *label,bool bad=false){
    prepare(m,f,0,0,bad); m.data[0][0]=-99;
    bool ok=m.read_int(0,0);
    check(label,ok==valid && m.data[0][0]==(valid?42:-99));
  };
  test({7,3,2,0,42},true,"valid 16-bit");
  test({8,3,2,0,42},false,"wrong address with valid CRC");
  test({7,4,2,0,42},false,"wrong function with valid CRC");
  test({7,3,4,0,0,0,42},false,"wrong count with valid CRC");
  test({7,3,2,0,42,77},false,"extra byte with valid CRC");
  test({7,3,2,0},false,"truncated frame with valid CRC");
  test({7,3,2,0,42},false,"wrong CRC",true);
  serial.frame.clear();serial.armed=false; now=UINT32_MAX-17;uint32_t start=now;
  check("timeout wrap 200 ms",!m.read_int(0,0)&&uint32_t(now-start)==200);
  test({7,3,2,0,42},true,"recovery after timeout");
  KWS306L_data_params[0].addr[3]=2;
  prepare(m,{7,3,4,0x80,0,0,1});
  check("valid signed 32-bit",m.read_int(0,0)&&m.data[0][0]==int32_t(0x80000001u));
  KWS306L_data_params[0].addr[3]=1;
}
int main(){
  frames<KWS306LModel>("KWS");frames<TACModel>("TAC");
  TACModel m;
  auto echo=[&](std::vector<byte> f,uint32_t first,uint32_t gap,bool good,const char *label,bool bad=false){
    prepare(m,f,first,gap,bad);m.data[0][0]=0;m.requests=0;uint32_t start=now;
    bool ok=m.write_relay(0,true);
    check(label,ok==good && m.data[0][0]==(good?1:0) && publications==(good?3:0) && uint32_t(now-start)<=800 && m.requests==1);
  };
  echo({7,6,0,63,0,1},20,35,true,"fragmented FC06 echo");
  echo({7,6,0,63,0,0},0,0,false,"wrong value FC06");
  echo({7,6,0,64,0,1},0,0,false,"wrong register FC06");
  echo({7,6,0,63,0,1},0,0,false,"wrong CRC FC06",true);
  echo({7,6,0,63,0,1},799,0,true,"FC06 at 799 ms");
  echo({7,6,0,63,0,1},801,0,false,"FC06 after timeout");
  serial.frame.clear();serial.armed=false;publications=0;uint32_t start=now;
  check("FC06 silent timeout",!m.write_relay(0,true)&&uint32_t(now-start)==800&&publications==0);
  echo({7,6,0,63,0,1},0,0,true,"FC06 recovery");
  return failures!=0;
}
'''
rc = 0
with TemporaryDirectory() as tmp:
    for adaptive in (False, True):
        print('adaptive:', adaptive, flush=True)
        binary = tmp + '/test'
        flags = ['-DENABLE_ADAPTIVE_METER_POLL'] if adaptive else []
        run(['g++','-std=c++17','-O2','-iquote',str(root/'src/module'),*flags,'-x','c++','-','-o',binary],input=body,text=True,check=True)
        rc |= run([binary],cwd=tmp).returncode
sys.exit(rc)
