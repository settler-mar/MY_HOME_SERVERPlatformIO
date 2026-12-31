"""Test actual Custom Modbus RTU C++11 header without firmware or network."""
from pathlib import Path
from subprocess import run
from tempfile import TemporaryDirectory
import sys

root = Path(__file__).resolve().parents[1]
source = r'''
#include <cstdio>
#include <cstring>
#include <cmath>
#include <limits>
#include <vector>
#include "my_485/rtu_codec.h"
using namespace ModbusRtu;
using Frame=std::vector<uint8_t>;
unsigned passed=0,failed=0;
void check(bool ok,const char* label) {
  if(ok) ++passed;
  else {++failed; std::printf("FAIL %s\n",label);}
}
// Independent nibble-table CRC; validate against a fixed frame before use.
Frame frame(const Frame& bytes) {
  static const uint16_t table[]={0,0xCC01,0xD801,0x1400,0xF001,0x3C00,0x2800,0xE401,
    0xA001,0x6C00,0x7800,0xB401,0x5000,0x9C01,0x8801,0x4400};
  Frame f(bytes); uint16_t crc=0xFFFF;
  for(auto b:f) {crc=(crc>>4)^table[(crc^b)&15];crc=(crc>>4)^table[(crc^(b>>4))&15];}
  f.push_back(uint8_t(crc));f.push_back(uint8_t(crc>>8));return f;
}
bool eq(const uint8_t* p,size_t n,const Frame& f) {return n==f.size()&&!memcmp(p,f.data(),n);}
void expect(const Request& r,const Frame& f,Response want,const char* name) {
  uint8_t e=0;check(parseResponse(r,f.data(),f.size(),e)==want,name);
}
const auto A=ByteOrder::ABCD;
void dec(uint16_t a,uint16_t b,size_t n,ValueType t,ByteOrder o,uint8_t bit,double k,double offset,double wanted) {
  uint16_t w[]={a,b};double v=0;
  check(decodeWords(w,n,t,o,bit,k,offset,v)&&std::fabs(v-wanted)<=1e-8*std::fmax(1.,std::fabs(wanted)),"decode expected value");
}
void enc(double v,ValueType t,ByteOrder o,double k,double offset,double min,double max,double step,uint16_t a,uint16_t b) {
  uint16_t w[2]={};
  check(encodeWords(v,t,o,k,offset,min,max,step,w,2)&&w[0]==a&&(wordCount(t)==1||w[1]==b),"encode expected words");
}

int main() {
  uint8_t out[256]={};
  const uint8_t ascii[]={'1','2','3','4','5','6','7','8','9'};
  check(crc16(ascii,9)==0x4B37,"fixed CRC");
  const Frame fixed={1,3,0,0,0,10,0xC5,0xCD};
  check(frame({1,3,0,0,0,10})==fixed,"fixture CRC");
  check(eq(out,buildReadFrame({1,3,0,10,0},out,256),fixed),"fixed FC03 ADU");
  for(uint8_t fc:{1,2,3,4}) {
    check(eq(out,buildReadFrame({247,fc,65535,1,0},out,256),frame({247,fc,255,255,0,1})),"boundary");
    Frame before(out,out+256);
    for(Request r: {Request{0,fc,0,1,0},Request{248,fc,0,1,0},Request{1,fc,0,0,0},Request{1,fc,65535,2,0}})
      check(!buildReadFrame(r,out,256),"invalid read request");
    check(!buildReadFrame({1,fc,0,1,0},out,7)&&eq(out,256,before),"read reject preserves buffer");
    check(!buildReadFrame({1,fc,0,1,0},nullptr,8),"null read output");
    uint16_t limit=fc<3?2000:125;
    check(buildReadFrame({1,fc,0,limit,0},out,256)==8,"max read count");
    check(!buildReadFrame({1,fc,0,uint16_t(limit+1),0},out,256),"read excess count");
    Request r={7,fc,0,uint16_t(fc<3?9:1),0};
    Frame f=fc<3?frame({7,fc,2,0x81,1}):frame({7,fc,2,9,1});
    expect(r,f,Response::Normal,"valid read");
    if(fc<3) {
      bool b=false;
      check(readBit(r,f.data(),f.size(),0,b)&&b,"bit zero");
      check(readBit(r,f.data(),f.size(),1,b)&&!b,"bit clear");
      check(readBit(r,f.data(),f.size(),8,b)&&b,"bit eight");
      check(!readBit(r,f.data(),f.size(),9,b),"padding bound");
    } else {
      uint16_t w=0;
      check(readWord(r,f.data(),f.size(),0,w)&&w==2305,"valid word");
      check(!readWord(r,f.data(),f.size(),1,w)&&w==2305,"word bounds preserve output");
    }
    expect(r,frame({8,fc,2,0x81,1}),Response::Invalid,"wrong address");
    expect(r,frame({7,uint8_t(fc==4?3:4),2,0x81,1}),Response::Invalid,"wrong FC");
    expect(r,frame({7,fc,2,1}),Response::Invalid,"wrong length");
    expect(r,frame({7,fc,1,1}),Response::Invalid,"wrong count");
    expect(r,frame({7,fc,2,1,0,0}),Response::Invalid,"extra data");
    Frame bad=f;bad.back()^=1;
    expect(r,bad,Response::Invalid,"bad CRC");
    for(size_t n=0;n<f.size();++n) {uint8_t e=0;check(parseResponse(r,f.data(),n,e)==Response::Invalid,"truncation");}
    Frame ex=frame({7,uint8_t(fc|128),2});uint8_t code=0;
    check(parseResponse(r,ex.data(),ex.size(),code)==Response::Exception&&code==2,"exception code");
    expect(r,frame({7,uint8_t(fc|128),0}),Response::Invalid,"zero exception");
    expect(r,frame({7,uint8_t(fc|128),2,0}),Response::Invalid,"extra exception");
    check(parseResponse(r,nullptr,5,code)==Response::Invalid,"null response");
  }
  for(uint8_t fc:{1,2,3,4}) {
    const uint16_t limit=fc<3?2000:125;
    Frame data={247,fc,250};
    data.resize(253,0xAB);
    Frame maximum=frame(data);
    Request r={247,fc,0,limit,0};
    check(maximum.size()==255,"maximum read response ADU");
    expect(r,maximum,Response::Normal,"maximum read response");
    if(fc<3) {
      bool b=false;
      check(readBit(r,maximum.data(),maximum.size(),1999,b)&&b,"maximum bit index");
      check(!readBit(r,maximum.data(),maximum.size(),2000,b),"bit overflow");
    } else {
      uint16_t w=0;
      check(readWord(r,maximum.data(),maximum.size(),124,w)&&w==0xABAB,"maximum word index");
      check(!readWord(r,maximum.data(),maximum.size(),125,w),"word overflow");
    }
  }
  expect({0,3,0,1,0},frame({0,3,2,1,0}),Response::Invalid,"invalid request address");
  expect({1,3,65535,2,0},frame({1,3,4,1,0,1,0}),Response::Invalid,"invalid request range");
  expect({1,7,0,1,0},frame({1,7,2,1,0}),Response::Invalid,"unsupported response FC");
  for(uint16_t val:{0,1}) {
    Request r={1,5,0x12AB,1,val};Frame f=frame({1,5,0x12,0xAB,uint8_t(val?255:0),0});
    check(eq(out,buildWriteFrame(r,nullptr,0,out,256),f),"FC05 request");
    expect(r,f,Response::Normal,"FC05 echo");
    expect(r,frame({1,5,0x12,0xAB,uint8_t(val?0:255),0}),Response::Invalid,"FC05 opposite echo");
  }
  Request single={247,6,65535,1,0x1234};Frame echo=frame({247,6,255,255,0x12,0x34});
  check(eq(out,buildWriteFrame(single,nullptr,0,out,256),echo),"FC06 request");
  expect(single,echo,Response::Normal,"FC06 echo");
  expect(single,frame({247,6,255,255,0x12,0x35}),Response::Invalid,"FC06 wrong value");
  expect(single,frame({247,6,255,254,0x12,0x34}),Response::Invalid,"FC06 wrong register");
  expect(single,frame({246,6,255,255,0x12,0x34}),Response::Invalid,"FC06 wrong address");
  expect(single,frame({247,5,255,255,0x12,0x34}),Response::Invalid,"FC06 wrong FC");
  expect(single,frame({247,6,255,255,0x12,0x34,0}),Response::Invalid,"FC06 wrong length");
  expect(single,frame({247,0x86,3}),Response::Exception,"FC06 exception");
  Frame badEcho=echo;badEcho.back()^=1;
  expect(single,badEcho,Response::Invalid,"FC06 wrong CRC");
  Frame before(out,out+256);
  for(Request r:{Request{0,6,0,1,9},Request{248,6,0,1,9},Request{1,6,0,2,9},Request{1,5,0,1,2},Request{1,15,0,1,0}})
    check(!buildWriteFrame(r,nullptr,0,out,256),"invalid write request");
  check(!buildWriteFrame(single,nullptr,0,out,7)&&eq(out,256,before),"write reject preserves buffer");
  const uint16_t words[]={0x1234,0xABCD};
  Request multi={1,16,65534,2,0};
  check(eq(out,buildWriteFrame(multi,words,2,out,256),frame({1,16,255,254,0,2,4,0x12,0x34,0xAB,0xCD})),"FC16 request");
  expect(multi,frame({1,16,255,254,0,2}),Response::Normal,"FC16 boundary echo");
  expect(multi,frame({1,16,255,254,0,1}),Response::Invalid,"FC16 wrong count");
  expect(multi,frame({1,16,255,255,0,2}),Response::Invalid,"FC16 wrong register");
  check(!buildWriteFrame(multi,words,1,out,256),"FC16 missing word");
  check(!buildWriteFrame(multi,nullptr,2,out,256),"FC16 null words");
  check(!buildWriteFrame(multi,words,2,out,12),"FC16 short buffer");
  check(!buildWriteFrame({1,16,65535,2,0},words,2,out,256),"FC16 reg overflow");
  uint16_t many[124]={};Request max16={247,16,65413,123,0};
  check(buildWriteFrame(max16,many,123,out,256)==255,"FC16 max ADU");
  expect(max16,frame({247,16,255,133,0,123}),Response::Normal,"FC16 max boundary echo");
  expect(max16,frame({247,16,255,133,0,124}),Response::Invalid,"FC16 max wrong echo");
  check(!buildWriteFrame({1,16,0,124,0},many,124,out,256),"FC16 count overflow");
  expect(multi,frame({1,0x90,2}),Response::Exception,"FC16 exception");
  check(!buildWriteFrame({1,16,0,0,0},many,0,out,256),"FC16 zero count");
  check(wordCount(ValueType::BOOL)==1&&wordCount(ValueType::BIT)==1&&wordCount(ValueType::U16)==1&&
    wordCount(ValueType::S16)==1&&wordCount(ValueType::U32)==2&&wordCount(ValueType::S32)==2&&wordCount(ValueType::FLOAT32)==2,"type widths");
  dec(0x0901,0,1,ValueType::U16,A,0,0.1,0,230.5);
  dec(0xFF9C,0,1,ValueType::S16,A,0,1,0,-100);
  dec(0,0,1,ValueType::U16,A,0,2,-5,-5);
  dec(0,0,1,ValueType::BOOL,A,0,1,0,0);
  dec(1,0,1,ValueType::BOOL,A,0,1,0,1);
  dec(0x8000,0,1,ValueType::BIT,A,15,1,0,1);
  dec(0x8000,0,1,ValueType::BIT,A,14,1,0,0);
  const ByteOrder orders[]={A,ByteOrder::BADC,ByteOrder::CDAB,ByteOrder::DCBA};
  const uint16_t u[][2]={{0x1234,0x5678},{0x3412,0x7856},{0x5678,0x1234},{0x7856,0x3412}};
  const uint16_t f[][2]={{0x3F80,0},{0x803F,0},{0,0x3F80},{0,0x803F}};
  const uint16_t s[][2]={{0xFFFF,0xFF9C},{0xFFFF,0x9CFF},{0xFF9C,0xFFFF},{0x9CFF,0xFFFF}};
  for(size_t i=0;i<4;++i) {
    dec(u[i][0],u[i][1],2,ValueType::U32,orders[i],0,1,0,305419896);
    dec(s[i][0],s[i][1],2,ValueType::S32,orders[i],0,1,0,-100);
    dec(f[i][0],f[i][1],2,ValueType::FLOAT32,orders[i],0,1,0,1);
    enc(305419896,ValueType::U32,orders[i],1,0,0,4294967295.0,0,u[i][0],u[i][1]);
    enc(-100,ValueType::S32,orders[i],1,0,-2147483648.0,2147483647.0,0,s[i][0],s[i][1]);
    enc(1,ValueType::FLOAT32,orders[i],1,0,-10,10,0,f[i][0],f[i][1]);
  }
  dec(0x8000,0,2,ValueType::S32,A,0,1,0,-2147483648.0);
  dec(65535,65535,2,ValueType::U32,A,0,1,0,4294967295.0);
  const double inf=std::numeric_limits<double>::infinity(),nan=std::numeric_limits<double>::quiet_NaN();
  const uint16_t nan32[]={0x7FC0,0},inf32[]={0x7F80,0},two[]={2,0};
  double value=123;
  check(!decodeWords(nan32,2,ValueType::FLOAT32,A,0,1,0,value),"FLOAT NaN");
  check(!decodeWords(inf32,2,ValueType::FLOAT32,A,0,1,0,value),"FLOAT infinity");
  check(!decodeWords(two,1,ValueType::U32,A,0,1,0,value),"missing second word");
  check(!decodeWords(two,1,ValueType::BIT,A,16,1,0,value),"BIT 16");
  check(!decodeWords(two,1,ValueType::BOOL,A,0,1,0,value),"nonbinary BOOL");
  check(!decodeWords(two,1,ValueType::U16,A,0,nan,0,value),"NaN scale");
  check(!decodeWords(two,1,ValueType::U16,A,0,1,inf,value),"inf offset");
  check(!decodeWords(two,1,ValueType::U16,A,0,std::numeric_limits<double>::max(),0,value),"scale overflow");
  check(!decodeWords(nullptr,1,ValueType::U16,A,0,1,0,value),"null input");
  check(value==123,"decode rejection preserves value");
  enc(230.5,ValueType::U16,A,0.1,0,0,1000,0,0x0901,0);
  enc(17,ValueType::U16,A,2,5,5,25,2,6,0);
  enc(5,ValueType::U16,A,-2,11,0,11,0,3,0);
  enc(0,ValueType::U16,A,1,0,0,65535,0,0,0);
  enc(-32768,ValueType::S16,A,1,0,-32768,32767,0,0x8000,0);
  enc(65535,ValueType::U16,A,1,0,0,65535,0,65535,0);
  enc(-2147483648.0,ValueType::S32,A,1,0,-2147483648.0,2147483647.0,0,0x8000,0);
  enc(4294967295.0,ValueType::U32,A,1,0,0,4294967295.0,0,65535,65535);
  enc(0,ValueType::BOOL,A,1,0,0,1,0,0,0);
  enc(1,ValueType::BOOL,A,1,0,0,1,0,1,0);
  uint16_t raw[]={uint16_t(0x1234),uint16_t(0x5678)};
  check(!encodeWords(1,ValueType::BIT,A,1,0,0,1,0,raw,2),"BIT read-only");
  check(!encodeWords(2,ValueType::BOOL,A,1,0,0,2,0,raw,2),"nonbinary BOOL encode");
  check(!encodeWords(3,ValueType::U16,A,0,0,0,10,0,raw,2),"zero scale");
  check(!encodeWords(4,ValueType::U16,A,1,0,1,10,2,raw,2),"step relative min");
  check(!encodeWords(1.5,ValueType::U16,A,1,0,0,10,0,raw,2),"inexact integer");
  check(!encodeWords(11,ValueType::U16,A,1,0,0,10,0,raw,2),"above max");
  check(!encodeWords(0,ValueType::U16,A,1,0,1,10,0,raw,2),"below min");
  check(!encodeWords(65536,ValueType::U16,A,1,0,0,100000,0,raw,2),"U16 overflow");
  check(!encodeWords(-1,ValueType::U16,A,1,0,-1,10,0,raw,2),"unsigned negative");
  check(!encodeWords(32768,ValueType::S16,A,1,0,-100000,100000,0,raw,2),"S16 overflow");
  check(!encodeWords(-32769,ValueType::S16,A,1,0,-100000,100000,0,raw,2),"S16 underflow");
  check(!encodeWords(4294967296.0,ValueType::U32,A,1,0,0,4294967296.0,0,raw,2),"U32 overflow");
  check(!encodeWords(2147483648.0,ValueType::S32,A,1,0,-2147483649.0,2147483648.0,0,raw,2),"S32 overflow");
  check(!encodeWords(-2147483649.0,ValueType::S32,A,1,0,-2147483649.0,2147483648.0,0,raw,2),"S32 underflow");
  check(!encodeWords(1e39,ValueType::FLOAT32,A,1,0,-1e40,1e40,0,raw,2),"FLOAT overflow");
  check(!encodeWords(nan,ValueType::FLOAT32,A,1,0,-10,10,0,raw,2),"NaN write");
  check(!encodeWords(inf,ValueType::FLOAT32,A,1,0,-10,10,0,raw,2),"inf write");
  check(!encodeWords(1,ValueType::U16,A,1,0,0,10,-1,raw,2),"negative step");
  check(!encodeWords(1,ValueType::U16,A,nan,0,0,10,0,raw,2),"NaN scale");
  check(!encodeWords(1,ValueType::U16,A,1,0,nan,10,0,raw,2),"NaN min");
  check(!encodeWords(1,ValueType::U16,A,1,0,0,inf,0,raw,2),"inf max");
  check(!encodeWords(1,ValueType::U16,A,1,0,2,1,0,raw,2),"reversed bounds");
  check(!encodeWords(1,ValueType::U32,A,1,0,0,10,0,raw,1),"short output");
  check(!encodeWords(1,ValueType::U32,A,1,0,0,10,0,nullptr,2),"null output");
  check(!encodeWords(16777217,ValueType::FLOAT32,A,1,0,0,20000000,1,raw,2),"FLOAT step precision");
  check(!encodeWords(1e-300,ValueType::FLOAT32,A,1e300,0,0,1,0,raw,2),"inverse underflow");
  const double denorm=std::numeric_limits<float>::denorm_min();
  check(!encodeWords(0.75*denorm,ValueType::FLOAT32,A,1,0,0,1,0,raw,2),"FLOAT subnormal rounding");
  check(raw[0]==0x1234&&raw[1]==0x5678,"encode reject preserves words");
  enc(denorm,ValueType::FLOAT32,A,1,0,0,1,0,0,1);
  std::printf("Custom Modbus codec: %u PASS, %u FAIL\n",passed,failed);return failed!=0;
}
'''
with TemporaryDirectory() as tmp:
    binary = str(Path(tmp) / 'test')
    run(['g++','-std=c++11','-O2','-Wall','-Wextra','-Werror',
         '-fsanitize=undefined','-fno-sanitize-recover=undefined',
         '-I',str(root/'src/module'),'-x','c++','-','-o',binary],
        input=source,text=True,check=True)
    sys.exit(run([binary],check=False,cwd=tmp).returncode)
