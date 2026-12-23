"""Simulate the shared meter bus, retry schedule and production read methods."""
from pathlib import Path
from subprocess import run
from tempfile import TemporaryDirectory

root = Path(__file__).resolve().parents[1]
modules = root / 'src/module'
body = r'''
#include <cassert>
#include <cstdint>
#include <cstdio>
#include <vector>
using byte=uint8_t;
static uint32_t now;
uint32_t millis(){return now;}
void delay(int n){now+=n;}
struct SerialMock {
  std::vector<byte> frame;
  unsigned pos=0;
  bool available(){return pos<frame.size();}
  byte read(){return frame[pos++];}
} serial;
#define RS485_SHARED_BUS
#define KWS306L_SERIAL serial
#define TAC11xx_SERIAL serial
#define ENABLE_ADAPTIVE_METER_POLL
#include "meter_retry.h"
struct RS485SharedGuard {operator bool(){return true;}};
enum {KWS306L_GET_INT=3,TAC11xx_GET_INT=3,KWS306L_PARAM_CNT=1,KWS306L_TYPE_W=2};
struct TAC11xx_data_params_struct {byte addr[4]={0,0,0,1};byte param_type=0;} KWS306L_data_params[1];
auto TAC11xx_get_param(byte,byte i){return i?nullptr:KWS306L_data_params;}
struct Device {
  byte addr_list[1]={7},addr_cnt=1,device_type[1]={};
  int data[1][1]={};
  void send_request(byte,byte,byte*,byte){serial.pos=0;}
};
'''
for filename, model in [('tac11xx','TACModel'),('kws_306l','KWS306LModel')]:
    source = (modules/(filename+'.h')).read_text()
    body += 'struct '+model+' : Device {\n'
    for fn in ['uint16_t calculateCRC','bool check_crc','bool read_int']:
        start = source.index(fn.replace(' ', ' '+model+'::'))
        body += source[start:source.index('\n}',start)+2].replace(model+'::','')+'\n'
    body += '};\n'
    assert 'rs485SharedBus.isBusy()' in source.split('::loopFast()',1)[1]
    assert 'is_online_send[i] = 0;' in source
body += r'''
template<class T> void frames(){
  T m;
  auto read=[&](byte address,byte fn,byte len,bool bad=false){
    std::vector<byte> f={address,fn,len,0,42};
    auto crc=m.calculateCRC(f.data(),f.size());
    f.push_back(byte(crc)^bad);f.push_back(byte(crc>>8));
    serial.frame=f;serial.pos=f.size();
    return m.read_int(0,0);
  };
  assert(!read(8,3,2)); assert(!read(7,4,2)); assert(!read(7,3,4)); assert(!read(7,3,2,true));
  assert(read(7,3,2) && m.data[0][0]==42);
  serial.frame.clear();now=UINT32_MAX-17;uint32_t start=now;
  assert(!m.read_int(0,0) && now-start==200);
  assert(!m.read_int(0,255));
}
int main(){
  frames<TACModel>();frames<KWS306LModel>();
  MeterRetry r;
  for(uint32_t wait:{3000,15000,60000,60000}){
    uint32_t base=UINT32_MAX-2000;
    r.failed(base);
    assert(!r.due(base+wait-1,500) && r.due(base+wait,500) && r.due(base+wait+1,500));
  }
  r.reset();assert(r.due(0,500));r.failed(0);
  assert(!r.due(74999,75000) && r.due(75000,75000));
  bool online[15]={true,false,true,false};
  MeterRetryList<15> tac;
  MeterRetryList<1> kws;
  auto valid=[](byte i){return i!=3;};
  assert(tac.nextDue(0,0,4,online,valid)==4);
  assert(tac.nextDue(0,500,16,online,valid)==16);
  assert(tac.nextDue(0,500,4,online,valid)==1);
  assert(kws.nextDue(0,500,1,online+1,valid)==1);
  tac.retry[1].failed(0);
  meterProbeSent=false;
  assert(tac.nextDue(100,500,4,online,valid)==4);
  assert(kws.nextDue(100,500,1,online+1,valid)==0);
  meterProbeSent=false;
  assert(tac.nextDue(2999,500,4,online,valid)==4);
  assert(tac.nextDue(3000,500,4,online,valid)==1);
  tac.retry[1].reset();online[1]=true;
  meterProbeSent=false;
  assert(tac.nextDue(6000,500,4,online,valid)==4);
  assert(tac.nextDue(6100,500,4,online,valid)==4);
  online[1]=false;
  tac.reset();kws.reset();
  unsigned t=0,k=0,old=0;
  for(uint32_t ms=0;ms<3600000;ms+=10){
    meterProbeSent=false;
    if(ms%2000==0)++old;
    byte a=tac.nextDue(ms,500,4,online,valid,2000);
    byte b=kws.nextDue(ms,500,1,online+1,valid);
    assert(a==4 || b==1);
    if(a!=4){assert(a==1);tac.retry[a].failed(ms);++t;}
    if(b!=1){kws.retry[b].failed(ms);++k;}
  }
  assert(t==62 && k==62);
  printf("1 h, ideal 10 ms steps, no bus latency: TAC %u -> %u, KWS probes %u\n",old,t,k);
  for(auto& v:online)v=false;
  unsigned seen[15]={};
  tac.reset();
  for(unsigned i=0;i<120;++i){
    meterProbeSent=false;
    byte a=tac.nextDue(i*500,500,15,online,[](byte){return true;});
    if(a<15)++seen[a];
  }
  for(auto n:seen)assert(n==4);
}
'''
with TemporaryDirectory() as tmp:
    run(['g++','-std=c++17','-O2','-iquote',modules,'-x','c++','-','-o',tmp+'/test'],
        input=body,text=True,check=True)
    run([tmp+'/test'],check=True,cwd=tmp)
