"""Exercise the production MY_485 RTU scanner with isolated UART frames."""
from pathlib import Path
from subprocess import run
from tempfile import TemporaryDirectory
import sys
root = Path(__file__).resolve().parents[1]
source = Path(sys.argv[1]) if len(sys.argv)>1 else root/'src/module/my_485/nt18b07.h'
text=source.read_text()
body=r'''
#include <cstdint>
#include <cstring>
#include <deque>
#include <vector>
#include <iostream>
static uint32_t now;
uint32_t millis(){return now;}
struct SerialMock {std::deque<uint8_t> bytes; bool available(){return !bytes.empty();} int read(){auto b=bytes.front();bytes.pop_front();return b;}} serial;
#define MY_485_SERIAL serial
#define MY_485_NT18B07_RESPONSE_TIMEOUT_MS 250
struct Bus {
  enum Request {NT18B07_REQUEST_NONE,NT18B07_REQUEST_RELAY_INPUTS,NT18B07_REQUEST_RELAY_OUTPUTS,NT18B07_REQUEST_KWS303L_READ,NT18B07_REQUEST_TEMPERATURES,NT18B07_REQUEST_RELAY_SET_ADDRESS,NT18B07_REQUEST_RELAY_WRITE,NT18B07_REQUEST_KWS303L_RELAY_WRITE};
  Request nt18b07_request=NT18B07_REQUEST_NONE;
  uint8_t nt18b07_response[21]={};
  uint8_t nt18b07_response_length=0,nt18b07_expected_length=8,nt18b07_request_address=7,relay_set_address_new=8,kws303l_request_words=1,nt18b07_channel_count=1,relay_pending_channel=2;
  bool relay_pending_state=true;
  uint32_t nt18b07_request_started=0,nt18b07_next_request=0;
  uint8_t pending_address=0,mode=0;
  int acknowledgments=0,timeouts=0;
  bool hasQueuedStop(){return false;}
  void nt18b07ScheduleNext(){}
  void nt18b07FinishRequest(bool timeout){if(timeout)++timeouts;else ++acknowledgments;nt18b07_request=NT18B07_REQUEST_NONE;}
  void start(Request req,bool on){nt18b07_request=req;relay_pending_state=on;nt18b07_request_started=now;nt18b07_response_length=0;nt18b07_expected_length=8;acknowledgments=0;timeouts=0;serial.bytes.clear();}
'''
for name in ['nt18b07Crc','nt18b07Loop']:
    at=text.index('MY_485_Model::'+name+'(')
    start=text.rindex('\n',0,at)
    end=text.index('\n}',at)+2
    body+=text[start:end].replace('MY_485_Model::','')+'\n'
body+=r'''
  void add(std::vector<uint8_t> f,bool bad=false){auto crc=nt18b07Crc(f.data(),f.size());f.push_back(uint8_t(crc)^bad);f.push_back(uint8_t(crc>>8));for(auto b:f)serial.bytes.push_back(b);}
};
int main(){
  Bus b;int failures=0;
  auto check=[&](const char *label,bool ok){std::cout<<(ok?"PASS ":"FAIL ")<<label<<'\n';failures+=!ok;};
  for(auto request:{Bus::NT18B07_REQUEST_RELAY_WRITE,Bus::NT18B07_REQUEST_KWS303L_RELAY_WRITE})for(bool on:{true,false}){
    bool meter=request==Bus::NT18B07_REQUEST_KWS303L_RELAY_WRITE;
    std::vector<uint8_t> valid={7,uint8_t(meter?6:5),0,uint8_t(meter?63:2),uint8_t(!meter&&on?255:0),uint8_t(meter&&on?1:0)};
    b.start(request,on);b.add(valid);b.nt18b07Loop();check("exact write echo",b.acknowledgments==1);
    for(unsigned index:{2u,3u,4u,5u}){
      auto wrong=valid;wrong[index]^=1;
      b.start(request,on);b.add(wrong);b.nt18b07Loop();check("wrong register/value ignored",b.acknowledgments==0&&b.nt18b07_request==request);
      b.add(valid);b.nt18b07Loop();check("correct echo after unrelated frame",b.acknowledgments==1&&memcmp(b.nt18b07_response,valid.data(),6)==0);
    }
    b.start(request,on);b.add(valid,true);b.nt18b07Loop();check("bad CRC ignored",b.acknowledgments==0);
    now+=250;b.nt18b07Loop();check("timeout not acknowledgment",b.timeouts==1&&b.acknowledgments==0);
    b.start(request,on);b.add(valid);b.nt18b07Loop();check("recovery",b.acknowledgments==1);
  }
  return failures!=0;
}
'''
with TemporaryDirectory() as tmp:
    binary=tmp+'/test'
    run(['g++','-std=c++11','-O2','-x','c++','-','-o',binary],input=body,text=True,check=True)
    sys.exit(run([binary],cwd=tmp).returncode)
