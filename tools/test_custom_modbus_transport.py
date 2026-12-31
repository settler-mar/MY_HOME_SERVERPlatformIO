"""Independent host test of the actual single-read MY_485 state machine."""
from pathlib import Path
from subprocess import run
from tempfile import TemporaryDirectory

root = Path(__file__).resolve().parents[1]
source = r'''
#include <cstdio>
#include <cstring>
#include <vector>
#include "my_485/custom_limits.h"
#if MY_485_CUSTOM_MODBUS_ENABLED
#include "my_485/custom_transport.h"
using Request = ModbusRtu::Request;
using State = CustomModbusRead;
using Phase = State::Phase;
using Result = State::Result;
using Frame = std::vector<uint8_t>;
unsigned passed=0, failed=0;
void check(bool ok, const char *label) {
  if(ok) ++passed;
  else {++failed; std::printf("FAIL %s\n",label);}
}
Frame crcFrame(Frame f) {
  static const uint16_t table[]={0,0xCC01,0xD801,0x1400,0xF001,0x3C00,0x2800,0xE401,
    0xA001,0x6C00,0x7800,0xB401,0x5000,0x9C01,0x8801,0x4400};
  uint16_t crc=0xFFFF;
  for(auto b:f) {crc=(crc>>4)^table[(crc^b)&15];crc=(crc>>4)^table[(crc^(b>>4))&15];}
  f.push_back(uint8_t(crc)); f.push_back(uint8_t(crc>>8)); return f;
}
constexpr Request req={7,3,0,1,0};
constexpr uint32_t gap=3646;
constexpr uint32_t timeout=100000;
constexpr uint32_t tx=20000;
void assertPhase(const State& r, Phase phase, Result result, bool owner, const char* label) {
  check(r.phase==phase && r.result==result && r.ownsBus()==owner,label);
}
void start(State& r, const Request& request=req, uint32_t when=tx, uint16_t ms=100) {
  check(r.queue(request,9600,ms),"queue valid read");
  assertPhase(r,Phase::Queued,Result::Pending,false,"queued not owner");
  r.claim(when-gap);
  assertPhase(r,Phase::Quiet,Result::Pending,true,"claim own");
  check(r.ready(when),"ready on T3.5");
  r.sent(when);
  assertPhase(r,Phase::Receive,Result::Pending,true,"sent read");
}
uint32_t feed(State& r,const Frame& f,uint32_t t,uint32_t increment=1000) {
  for(auto b:f) { r.receive(b,t); t+=increment; }
  return t-increment;
}
void expire(State& r,Result result,uint32_t t=tx) {
  r.step(t+timeout,false);
  assertPhase(r,Phase::Drain,Result::Pending,true,"deadline retain ownership");
  r.step(t+timeout+gap,false);
  assertPhase(r,Phase::Idle,result,false,"deadline grace release");
  check(r.length==0 && r.exception==0,"failed read exposes no payload");
}
int main() {
  check(crcFrame({1,3,0,0,0,10})==Frame({1,3,0,0,0,10,0xC5,0xCD}),"independent CRC known vector");
  State r;
  assertPhase(r,Phase::Idle,Result::Idle,false,"initial idle");
  for(uint8_t fc: {1,2,3,4}) {
    for(uint8_t a: {1,247}) {
      Request x={a,fc,0,1,0}; start(r,x);
      check(ModbusRtu::buildReadFrame(r.request,r.frame,sizeof(r.frame))==8,"8-byte transmit only");
      const auto expected=crcFrame({a,fc,0,0,0,1});
      check(!std::memcmp(r.frame,expected.data(),8),"read request and CRC");
      Frame f=fc<=2 ? crcFrame({a,fc,1,1}) : crcFrame({a,fc,2,0x12,0x34});
      uint32_t end=feed(r,f,tx+1000);
      r.step(end+gap-1,false);
      assertPhase(r,Phase::Receive,Result::Pending,true,"quiet interval not reached");
      r.step(end+gap,true);
      assertPhase(r,Phase::Receive,Result::Pending,true,"bytes pending blocks parse");
      r.step(end+gap,false);
      assertPhase(r,Phase::Idle,Result::Normal,false,"validated read releases");
      check(r.length==f.size()&&!std::memcmp(r.frame,f.data(),f.size())&&r.exception==0,"exact retained response");
    }
  }
  for(const Request x: {Request{0,3,0,1,0},Request{248,3,0,1,0},Request{7,0,0,1,0},
         Request{7,5,0,1,0},Request{7,6,0,1,0},Request{7,16,0,1,0},Request{7,3,65535,2,0},
         Request{7,3,0,0,0},Request{7,3,0,126,0}}) {
    State denied; check(!denied.queue(x,9600,100),"reject invalid/write");
    assertPhase(denied,Phase::Idle,Result::Idle,false,"no claim on invalid");
    denied.claim(100); denied.sent(200); check(!denied.ready(100000),"invalid remains unsendable");
  }
  for(uint32_t b: {0u,4800u,9599u}) {State x;check(!x.queue(req,b,100),"reject unsupported baud");}
  for(uint16_t ms: {0,9,1001,65535}) {State x;check(!x.queue(req,9600,ms),"reject timeout outside bounds");}
  for(uint16_t ms: {10,1000}) {State x;check(x.queue(req,9600,ms),"timeout inclusive bounds");}
  for(auto b: {9600u,19200u,19201u,115200u}) {
    State x;check(x.queue(req,b,100),"baud request");
    const uint32_t g=b>19200?1750:(35000000+b-1)/b;
    x.claim(100);check(!x.ready(100+g-1)&&x.ready(100+g),"T3.5 exact threshold");
  }
  {
    State x;check(x.queue(req,9600,100),"initial queue");
    check(!x.queue({8,3,0,1,0},9600,100)&&x.request.address==7,"queued refuses new request");
    x.claim(0);check(!x.queue(req,9600,100),"quiet refuses new");
    check(!x.ready(gap-1),"quiet threshold");
    x.defer();assertPhase(x,Phase::Queued,Result::Pending,false,"defer releases without consume");
    x.claim(10000);check(!x.ready(10000+gap-1)&&x.ready(10000+gap),"new claim restarts quiet");
    x.cancel();assertPhase(x,Phase::Idle,Result::Cancelled,false,"cancel quiet releases");
    check(x.queue(req,9600,100),"requeue cancelled quiet");x.cancel();
    assertPhase(x,Phase::Idle,Result::Cancelled,false,"cancel queued releases");
  }
  {
    State x;start(x);
    const Frame f=crcFrame({7,0x83,2}); auto end=feed(x,f,tx+1000);
    x.step(end+gap,false);assertPhase(x,Phase::Idle,Result::Exception,false,"validated exception");
    check(x.exception==2&&x.length==f.size(),"exception retained");
    check(x.queue(req,9600,100)&&x.length==0&&x.exception==0,"requeue clears prior payload");
  }
  Frame valid=crcFrame({7,3,2,0x12,0x34});
  for(Frame f: {Frame{7,3,2,0x12},crcFrame({8,3,2,0x12,0x34}),crcFrame({7,4,2,0x12,0x34}),
         crcFrame({7,3,4,0,0,0,0}),Frame{7,3,2,0x12,0x34,0,0}}) {
    State x;start(x);auto end=feed(x,f,tx+1000);
    x.step(end+gap,false);assertPhase(x,Phase::Receive,Result::Pending,true,"bad frame no completion");
    expire(x,Result::Invalid);
  }
  {
    State x;start(x);
    Frame foreign=crcFrame({8,3,2,0x12,0x34}); auto end=feed(x,foreign,tx+1000);
    x.step(end+gap,false);
    end=feed(x,valid,end+gap+1000); x.step(end+gap,false);
    assertPhase(x,Phase::Idle,Result::Normal,false,"valid following foreign frame after gap");
  }
  {
    State x;start(x);
    // No step callback between known physically distinct receive times.
    auto end=feed(x,Frame(valid.begin(),valid.begin()+3),tx+1000);
    end=feed(x,Frame(valid.begin()+3,valid.end()),end+gap+1);
    x.step(end+gap,false);
    check(x.result!=Result::Normal,"fragment split by T3.5 may not become valid");
  }
  for(uint32_t distance: {1562u,1563u,1564u,3645u,3646u,3647u}) {
    State x;start(x);
    auto end=feed(x,Frame(valid.begin(),valid.begin()+3),tx+1000);
    end=feed(x,Frame(valid.begin()+3,valid.end()),end+distance);
    x.step(end+gap,false);
    if(distance<=1563) {
      assertPhase(x,Phase::Idle,Result::Normal,false,"T1.5 inclusive valid reply");
    } else {
      check(x.result!=Result::Normal,"T1.5+1 invalidates fragmented reply");
      expire(x,Result::Invalid);
    }
  }
  for(Frame previous: {Frame{7,3,2},crcFrame({8,3,2,0x12,0x34})}) {
    for(uint32_t distance: {3646u,3647u}) {
      State x;start(x);
      auto end=feed(x,previous,tx+1000);
      // The loop does not call step() between the two physical frames.
      end=feed(x,valid,end+distance);
      x.step(end+gap,false);
      assertPhase(x,Phase::Idle,Result::Normal,false,"T3.5 boundary isolates independent reply");
      check(x.length==valid.size()&&!std::memcmp(x.frame,valid.data(),valid.size()),
            "only independent reply retained");
    }
  }
  {
    State x;start(x);
    const uint32_t end=feed(x,Frame(257,0x55),tx+1000,100);
    check(x.length<=sizeof(x.frame),"overflow buffer bounded");
    x.step(end+gap,false);assertPhase(x,Phase::Receive,Result::Pending,true,"overflow not accepted");
    expire(x,Result::Invalid);
  }
  {
    State x;start(x);expire(x,Result::Timeout);
    feed(x,valid,tx+timeout+2*gap);x.step(tx+timeout+3*gap,false);
    assertPhase(x,Phase::Idle,Result::Timeout,false,"late idle ignored");
  }
  {
    State x;start(x);
    // Frame arrives only after deadline. It cannot turn timeout into success.
    auto end=feed(x,valid,tx+timeout+1);
    x.step(end+gap,false);
    assertPhase(x,Phase::Idle,Result::Timeout,false,"late full reply rejected");
  }
  {
    State x;start(x);
    auto end=feed(x,valid,tx+timeout-6000);
    x.step(end+gap,false);
    check(x.result!=Result::Normal,"frame not complete before deadline");
    x.step(end+gap+gap,false);assertPhase(x,Phase::Idle,Result::Invalid,false,"late partial releases");
  }
  {
    State x;start(x);x.cancel();
    assertPhase(x,Phase::Drain,Result::Pending,true,"cancel after TX keeps ownership");
    check(!x.queue(req,9600,100),"drain rejects new request");
    auto end=feed(x,valid,tx+1000);x.step(end+gap,false);
    assertPhase(x,Phase::Drain,Result::Pending,true,"cancelled response ignored");
    x.step(tx+timeout,false);assertPhase(x,Phase::Drain,Result::Pending,true,"cancel grace keep owner");
    x.step(tx+timeout+gap,false);
    assertPhase(x,Phase::Idle,Result::Cancelled,false,"cancel final releases");
    check(x.length==0,"cancel no data");
  }
  {
    State x;start(x);
    x.step(tx+timeout,true);
    x.receive(0x12,tx+timeout+49999);
    x.step(tx+timeout+50000,true);
    assertPhase(x,Phase::Noise,Result::Noise,false,"persistent noise releases ownership");
    check(!x.queue(req,9600,100),"noise prevents new query");
    x.step(tx+timeout+50000+gap,true);
    assertPhase(x,Phase::Noise,Result::Noise,false,"pending noise blocks quiet");
    x.step(tx+timeout+50000+gap,false);
    assertPhase(x,Phase::Idle,Result::Noise,false,"silent interval exits noise");
    check(x.queue(req,9600,100),"new query after silence");
  }
  {
    State x;const uint32_t claim=0xFFFFFF00u;
    check(x.queue(req,9600,100),"wrap queue");x.claim(claim);
    check(!x.ready(claim+gap-1)&&x.ready(claim+gap),"wrap quiet");
    x.cancel();
    const uint32_t t=0xFFFFFFFEu;
    start(x,req,t);auto end=feed(x,valid,t+1000);
    x.step(end+gap,false);assertPhase(x,Phase::Idle,Result::Normal,false,"wrap reply");
    start(x,req,t);expire(x,Result::Timeout,t);
  }
  std::printf("%u PASS, %u FAIL\n",passed,failed);
  return failed?1:0;
}
#else
int main() { std::puts("disabled PASS"); return 0; }
#endif
'''

with TemporaryDirectory() as temp:
    temp_path = Path(temp)
    src = temp_path / "test.cpp"
    src.write_text(source)
    for label, flags in (("enabled", ["-DMY_485_CUSTOM_MODBUS"]),
                         ("disabled", []),
                         ("disabled override", ["-DMY_485_CUSTOM_MODBUS", "-DDISABLE_MY_485_CUSTOM_MODBUS"])):
        print(label, flush=True)
        program = temp_path / label.replace(" ", "-")
        run(["g++", "-std=c++11", "-Wall", "-Wextra", "-Werror", "-pedantic",
             "-fsanitize=undefined", "-fno-sanitize-recover=all", "-I", str(root / "src/module"),
             *flags, str(src), "-o", str(program)], check=True)
        run([str(program)], check=True)
