"""Host tests for the production registry, scheduler and write RTU path."""
from pathlib import Path
from subprocess import run
from tempfile import TemporaryDirectory

ROOT = Path(__file__).resolve().parents[1]
SOURCE = r'''
#include <cassert>
#include <cstdio>
#include "my_485/custom_runtime.h"
using namespace ModbusMap;
using namespace ModbusRtu;
using Runtime=CustomModbusRuntime;
using State=CustomModbusRead;
int main() {
  Runtime r;
  ParameterDescriptor p[] = {
    {1,0,10,1,Access::RW,ValueType::U16,ByteOrder::ABCD,0,3},
    {1,0,11,2,Access::R,ValueType::U16,ByteOrder::ABCD,0,3},
    {1,0,12,3,Access::R,ValueType::U16,ByteOrder::ABCD,0,3}};
  WriteDescriptor w = {0,100,1,10,1,6,Confirmation::Readback};
  auto* m=r.createMap(1,p,3,&w,1,100,1);
  assert(m && r.installMap(m));
  assert(!r.createMap(1,p,3,&w,1,100,2));
  uint8_t modes[]={1,3,0};
  auto* d=r.createDevice(10,0,1,modes,100,100,false);
  assert(d && r.installDevice(d));
  assert(!r.createDevice(11,0,1,modes,100,100,true));
  assert(!r.removeMap(1));
  assert(!r.requestWrite(10,1,20));
  d->writeEnabled=true;
  assert(!r.requestWrite(10,1,101) && !r.requestWrite(10,2,1));
  assert(r.requestWrite(10,1,20) && !r.requestWrite(10,1,21));
  WritePlan plan; uint16_t timeout;
  assert(r.prepareWrite(plan,timeout) && plan.request.function==6 && plan.request.reg==10);
  State state;
  assert(!state.queue(plan.request,9600,100));
  assert(state.queueWrite(plan.request,plan.words,9600,100) && state.txLength==8);
  uint8_t response[8];
  for (int i=0;i<8;i++) response[i]=state.frame[i];
  state.claim(0); assert(state.ready(3646)); state.sent(4000);
  for (unsigned i=0;i<8;i++) state.receive(response[i],5000+i*500);
  state.step(13000,false);
  assert(state.result==State::Result::Normal);
  r.finishWrite(state); assert(r.task==Runtime::Task::Readback);
  Request request;
  assert(r.prepareReadback(request) && request.function==3);
  assert(state.queue(request,9600,100)); state.claim(14000); state.sent(18000);
  uint8_t read[7]={10,3,2,0,20};
  putCrc(read,7);
  for (unsigned i=0;i<7;i++) state.receive(read[i],19000+i*500);
  state.step(26000,false);
  assert(r.finishRead(state,26) && d->values[0].valid && d->values[0].value==20);
  assert(r.writeResult==Runtime::WriteResult::Confirmed); r.clearTask();
  assert(r.prepareRead(100,request,timeout) && request.reg==10);
  assert(!r.finishRead(state,100)); r.clearTask();
  assert(!r.prepareRead(101,request,timeout));
  assert(r.requestRead(10,2));
  assert(r.prepareRead(102,request,timeout) && request.reg==11); r.clearTask();
  assert(!r.requestRead(10,3));
  assert(r.startScan(1,3,3,0,0,100));
  assert(r.scan.total==3 && r.scanRequest().address==1);
  r.scanResult(State::Result::Exception,2);
  r.scanResult(State::Result::Timeout);
  r.scanResult(State::Result::Normal,0,55);
  assert(!r.scan.active && r.scan.done==3 && r.scan.results[0].exception==2);
  assert(r.startScan(10,10,4,65534,65535,100));
  r.scanResult(State::Result::Normal);
  assert(r.scanRequest().reg==65535);
  r.cancelScan(); assert(!r.scan.active);
  assert(r.requestWrite(10,1,30) && r.prepareWrite(plan,timeout));
  assert(state.queueWrite(plan.request,plan.words,9600,100)); state.claim(0); state.cancel();
  r.finishWrite(state);
  assert(r.writeResult==Runtime::WriteResult::Cancelled);
  r.clearTask();
  assert(r.requestWrite(10,1,30) && r.prepareWrite(plan,timeout));
  assert(state.queueWrite(plan.request,plan.words,9600,100)); state.claim(0); state.sent(4000); state.cancel();
  state.step(110000,false); state.step(115000,false);
  r.finishWrite(state);
  assert(r.writeResult==Runtime::WriteResult::Uncertain);
  r.clearTask();
  assert(r.requestWrite(10,1,40));
  r.cancelPending(); assert(!r.prepareWrite(plan,timeout));
  d->mqttWriteEnabled=true;
  assert(r.requestWrite(10,1,50,100,true));
  d->mqttWriteEnabled=false;
  assert(!r.prepareWrite(plan,timeout,101));
  d->mqttWriteEnabled=true;
  assert(r.requestWrite(10,1,50,100,true) && r.prepareWrite(plan,timeout,101));
  assert(r.mayTransmitWrite());
  d->mqttWriteEnabled=false;
  assert(!r.mayTransmitWrite());
  r.clearTask();
  d->mqttWriteEnabled=true;
  assert(r.requestWrite(10,1,50,100,true));
  r.cancelMqttCommands();
  assert(!r.prepareWrite(plan,timeout,101));
  assert(!r.startScan(1,2,3,0,0,100,12345,false,true));
  assert(!r.startScan(1,2,3,0,0,100,9600,true,false));
  assert(r.startScan(1,2,3,0,0,100,9600,true,true));
  assert(r.scan.total==10);
  for (unsigned i=0;i<10;++i) {
    assert(r.scan.baud==Runtime::scanBaud(i/2));
    assert(r.scanRequest().address==i%2+1);
    r.scanResult(State::Result::Normal,0,i);
  }
  assert(!r.scan.active && r.scan.done==10 && r.scan.resultCount==10);
  assert(r.scan.results[1].baud==115200 && r.scan.results[1].sequence==10);
  // Full address range, all five speeds and all six UART formats.
  assert(!r.startScan(1,247,3,0,0,50,9600,true,false,6));
  assert(!r.startScan(1,247,3,0,0,50,9600,true,true,7));
  assert(r.startScan(1,247,3,0,0,50,9600,true,true,6,true));
  assert(r.scan.total==7410 && r.scan.active);
  for (uint32_t pos=0;pos<7410;) {
    while(r.scan.active) {
      assert(r.scan.done==pos && r.scanRequest().address==pos%247+1);
      assert(r.scan.baud==Runtime::scanBaud(pos/(247*6)));
      assert(r.scan.format==(pos/247)%6);
      r.scanResult(State::Result::Normal,0,42);
      ++pos;
    }
    assert(!r.scan.active && r.scan.resultCount<=Runtime::Scan::capacity);
    const auto& last=r.scan.results[(r.scan.resultCount-1)%Runtime::Scan::capacity];
    assert(last.sequence==pos && last.format==(pos-1)/247%6);
    if(pos<7410) assert(r.startScan(1,247,3,0,0,50,9600,true,true,6,true,pos));
  }
  assert(r.scan.done==7410 && !r.startScan(1,247,3,0,0,50,9600,true,true,6,true,7410));
  // Sparse search covers the full address range without stopping after 8 probes.
  assert(r.startScan(1,247,3,0,0,50,9600,false,false,0,true));
  for (unsigned pos=0;pos<247;++pos) {
    assert(r.scan.active && r.scanRequest().address==pos+1);
    r.scanResult(pos==200 ? State::Result::Normal : State::Result::Timeout);
  }
  assert(!r.scan.active && r.scan.done==247 && r.scan.resultCount==1);

  assert(r.startScan(8,8,4,65534,65535,50,19200,false,true,5,true));
  assert(r.scan.format==5 && r.scanRequest().reg==65534);
  r.scanResult(State::Result::Normal);
  assert(r.scanRequest().reg==65535);
  r.scanResult(State::Result::Cancelled);
  assert(!r.scan.active && r.scan.done==1);
  assert(r.startScan(8,8,4,65534,65535,50,19200,false,true,5,true,1));
  assert(r.scanRequest().reg==65535);
  r.scanResult(State::Result::Timeout);
  assert(r.scan.done==2 && !r.scan.active);
  assert(Runtime::formatBits(0)==10 && Runtime::formatBits(1)==11 &&
         Runtime::formatBits(2)==11 && Runtime::formatBits(3)==12 &&
         Runtime::formatBits(4)==11 && Runtime::formatBits(5)==12);
  {
    State serial;
    assert(!serial.queue({1,3,0,1,0},9600,50,9));
    assert(serial.queue({1,3,0,1,0},9600,50,12));
    serial.claim(0);
    assert(!serial.ready(4374) && serial.ready(4375));
  }
  assert(r.removeDevice(10) && r.removeMap(1));
  auto* group=r.createMap(2,p,3,&w,1,100,1);
  assert(group && r.installMap(group));
  uint8_t groupModes[]={1,1,0};
  d=r.createDevice(10,0,2,groupModes,100,100,false);
  assert(d && r.installDevice(d));
  assert(r.prepareRead(500,request,timeout) && request.reg==10 && request.count==2 && r.batchCount==2);
  assert(state.queue(request,9600,100)); state.claim(0); state.sent(4000);
  uint8_t grouped[9]={10,3,4,0,31,0,42};
  putCrc(grouped,9);
  for (unsigned i=0;i<9;i++) state.receive(grouped[i],5000+i*500);
  state.step(15000,false);
  assert(r.finishRead(state,500));
  assert(d->values[0].value==31 && d->values[1].value==42 && !d->values[2].valid);
  r.clearTask();
  assert(!r.prepareRead(501,request,timeout));
  assert(r.prepareRead(601,request,timeout) && request.count==2);
  state.reject(State::Result::Exception);
  assert(!r.finishRead(state,601));
  assert(d->values[0].valid && d->values[1].valid);
  r.clearTask();
  assert(r.prepareRead(602,request,timeout) && request.reg==10 && request.count==1);
  r.clearTask();
  assert(r.prepareRead(603,request,timeout) && request.reg==11 && request.count==1);
  r.clearTask();
  assert(!r.prepareRead(604,request,timeout));
  std::printf("PASS registry, poll, grouping, fallback, multi-baud scan, MQTT revoke, write, readback, cancellation; runtime %zu, map %zu, device %zu, value %zu bytes (host)\n", sizeof(Runtime),sizeof(Runtime::Map),sizeof(Runtime::Device),sizeof(Runtime::Value));
}
'''
with TemporaryDirectory() as directory:
    source = Path(directory) / "runtime.cpp"
    binary = Path(directory) / "runtime"
    source.write_text(SOURCE)
    run(["g++", "-std=c++11", "-Wall", "-Wextra", "-Werror", "-DMY_485_CUSTOM_MODBUS",
         "-I", str(ROOT / "src/module"), str(source), "-o", str(binary)], check=True)
    run([str(binary)], check=True)
