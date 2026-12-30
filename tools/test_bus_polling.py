"""Exercise MY_485 production methods without a UART or a controller."""
import json
from pathlib import Path
from subprocess import run
from tempfile import TemporaryDirectory

root = Path(__file__).resolve().parents[1]
module = root / 'src/module'
master = (module / 'my_485.h').read_text()
bus = module / 'my_485'
fields = json.loads((root / 'data/pages_base/my_485.json').read_text())['data']
names = {item.get('name') for group in fields for item in group['data']}
assert {'retry_first_s', 'retry_next_s', 'retry_max_s', 'bus_requests', 'bus_timeouts',
        'bus_wait_ms', 'queue_depth', 'queue_full'} <= names
curtain_fields = json.loads((root / 'data/pages_base/my_485_curtain.json').read_text())['data']
for name in ('moving', 'unchanged_motion_polls'):
    field, = [item for group in curtain_fields for item in group['data'] if item.get('name') == name]
    assert field['type'] == 'text' and field['readonly'] is True and 'vars' not in field

def method(file, name):
    text = (bus / file).read_text() if file else master
    start = text.index('MY_485_Model::' + name + '(')
    result = text[text.rindex('\n', 0, start):text.index('\n}', start) + 2]
    return result.replace('MY_485_Model::', '').replace('unsigned long', 'uint32_t')

code = r'''
#include <cassert>
#include <string>
#include <algorithm>
#include <vector>
#include "meter_retry.h"
using byte = uint8_t;
using String = std::string;
uint32_t max(uint32_t a, uint32_t b) {return a>b?a:b;}
#define String(value) std::to_string(value)
#define to_debug(...)
#define MY_485_NT18B07_CHANNEL_COUNT 7
uint32_t now;
uint32_t millis() { return now; }
'''
code += master[master.index('enum RS485DeviceType'):master.index('class MY_485_Model')].replace('unsigned long','uint32_t')
code += '''
struct Bus {
  std::vector<String> sent;
  bool busy=false;
  bool lockSharedBus() {return shared_bus_locked || (shared_bus_locked = !busy);}
  void unlockSharedBus() {shared_bus_locked=false;}
  void processCurtainButtonFeedback(){}
  void processIncomingData(){}
  void yield(){}
  void print(String frame){sent.push_back(frame.substr(frame.find(':')+1,frame.size()-frame.find(':')-3));}
#define RS485_SHARED_BUS
#define MY_485_SERIAL (*this)
  void save() {}
  bool processQueuedCommand(){sent.push_back("CONTROL");return true;}
  void publishCurtainAvailability(RS485Device*){}
  void publishCurtainState(RS485Device*){}
  void progressCurtainCalibration(RS485Device* dev){assert(dev->calibration_phase==0);}
  bool getResponseField(const String& response, const String& key, String& value){
    const auto start=response.find(key+"=");
    if(start==String::npos)return false;
    const auto pos=start+key.size()+1;
    value=response.substr(pos,response.find(' ',pos)-pos);
    return !value.empty();
  }
  bool otherBusOwner(uint8_t address){return address==42;}
  bool addressPending(uint8_t address){return address==pending_bind_address;}
  RS485Device* findDevice(uint8_t address){
    for(auto d=devices;d;d=d->next) if (d->address==address) return d;
    return nullptr;
  }
'''
code += master[master.index('  byte mode = 0;'):master.index('  bool lockSharedBus()')].replace('unsigned long','uint32_t')
for file, methods in [
    ('', ['clearPendingRequest', 'assignFreeAddress', 'updateDeviceLastSeen', 'sendCommand', 'sendCommandBroadcast', 'loop', 'parseUInt']),
    ('bind.h', ['mode_waiting_for_new', 'assignDiscoveredDevice', 'validUid']),
    ('curtain.h', ['queueCurtainCommand', 'hasQueuedStop', 'parseCurtainState']),
    ('protocol.h', ['pollNextDevice']),
    ('relay.h', ['relayNextDevice']),
    ('nt18b07.h', ['nt18b07NextDevice']),
]:
    for name in methods:
        code += method(file, name).replace('uint8_t attempts, bool control)', 'uint8_t attempts=1, bool control=false)')
code += r'''
};
int main() {
  assert(!retrySchedule.set(0,2,3) && !retrySchedule.set(1,3,2) && !retrySchedule.set(1,2,3601));
  assert(retrySchedule.first==3 && retrySchedule.next==15 && retrySchedule.limit==60);
  assert(retrySchedule.set(2,8,3600));
  MeterRetry retry;
  for (uint32_t wait:{2000,8000,3600000,3600000}) {
    const uint32_t start=UINT32_MAX-1234;
    retry.failed(start);
    assert(!retry.due(start+wait-1,0) && retry.due(start+wait,0));
  }
  retrySchedule.set(3,15,60);
  Bus bus;
  bus.active=true;bus.polling_interval=1;
  RS485Device relay,temp,curtain;
  relay.active=temp.active=curtain.active=true;
  relay.device_type=RS485_DEVICE_RELAY;relay.address=3;relay.relay_poll_interval_ms=5000;
  temp.device_type=RS485_DEVICE_NT18B07;temp.address=4;
  curtain.device_type=RS485_DEVICE_CURTAIN;curtain.address=5;
  RS485Device feedback;
  feedback.address=6;
  bus.devices=&feedback;
  now=100;
  assert(bus.parseCurtainState(&feedback,"POS=100 TARGET=0 STATE=closing MOVING=1"));
  assert(feedback.last_seen==100);
  assert(feedback.unchanged_motion_polls==0);
  for(int i=1;i<=21;++i){
    assert(bus.parseCurtainState(&feedback,"POS=100 TARGET=0 STATE=closing MOVING=1"));
    assert(feedback.unchanged_motion_polls==(i<20?i:20) && feedback.moving);
  }
  now=200;
  assert(!bus.parseCurtainState(&feedback,"POS=99 TARGET=0 STATE=closing MOVING=0"));
  assert(feedback.last_seen==100 && feedback.error=="INVALID_STATE");
  assert(feedback.position==100 && feedback.unchanged_motion_polls==20);
  assert(bus.parseCurtainState(&feedback,"POS=99 TARGET=0 STATE=closing MOVING=1"));
  assert(feedback.unchanged_motion_polls==0 && feedback.moving && feedback.error.empty() && feedback.last_seen==200);
  assert(bus.parseCurtainState(&feedback,"POS=99 TARGET=0 STATE=stopped MOVING=0"));
  assert(!feedback.moving && feedback.unchanged_motion_polls==0 && bus.sent.empty());
  bus.devices=&relay;relay.next=&temp;
  unsigned polls=0;
  for(now=0;now<=60000;now+=100) {
    bus.pollNextDevice();
    assert(bus.sent.empty());
    if(bus.relayNextDevice()){relay.last_poll=now;++polls;}
  }
  assert(polls==12);
  relay.missedPoll();relay.missedPoll();relay.missedPoll();relay.missedPoll();
  temp.missedPoll();temp.missedPoll();temp.missedPoll();temp.missedPoll();
  now+=14999;
  assert(!bus.relayNextDevice() && !bus.nt18b07NextDevice());
  ++now;
  assert(bus.relayNextDevice()==&relay && bus.nt18b07NextDevice()==&temp);
  temp.next=&curtain;
  curtain.online=true;
  for (int i=0;i<3;++i) {
    bus.pollNextDevice();assert(bus.sent.back()=="GET_STATE");
    now+=1000;bus.pollNextDevice();assert(bus.pending_address==5);
    ++now;bus.pollNextDevice();assert(!bus.pending_address);
    if(i<2) now+=150;
  }
  assert(!curtain.online && bus.bus_timeouts==3 && bus.bus_wait_ms==3003);
  now+=2999;bus.pollNextDevice();assert(bus.sent.size()==3);
  ++now;bus.pollNextDevice();assert(bus.sent.size()==4);
  bus.updateDeviceLastSeen(5);bus.clearPendingRequest();
  assert(curtain.online && curtain.retry.stage==0 && !curtain.missed_responses);
  now+=1000;bus.pollNextDevice();assert(bus.sent.size()==5);
  bus.clearPendingRequest();
  RS485Device other;other.address=6;other.device_type=RS485_DEVICE_CURTAIN;curtain.next=&other;
  for(int i=0;i<4;++i)assert(bus.queueCurtainCommand(5,"OPEN",-1));
  assert(!bus.queueCurtainCommand(5,"CLOSE",-1));
  assert(!bus.queueCurtainCommand(6,"STOP",-1) && bus.queue_full==2);
  assert(bus.queueCurtainCommand(5,"STOP",-1) && bus.command_queue_count==1);
  bus.pollNextDevice();assert(bus.sent.back()=="CONTROL");
  Bus bind;
  bind.active=true;bind.response_timeout=100;
  bind.discovered_count=1;bind.discovered_devices[0].uid="ABC";bind.mode=1;
  now=UINT32_MAX-200;bind.waiting_mode_start=now;
  bind.busy=true;assert(!bind.assignDiscoveredDevice("ABC"));
  bind.busy=false;assert(bind.assignDiscoveredDevice("ABC"));
  assert(bind.shared_bus_locked && bind.sent.size()==1 && bind.sent[0]=="BIND_START");
  now+=299;bind.loop();assert(bind.shared_bus_locked && bind.sent.size()==1);
  ++now;bind.loop();assert(bind.shared_bus_locked && bind.sent.at(1)=="SET_ID 1 UID=ABC");
  ++now;bind.loop();assert(bind.sent.size()==2);
  now+=99;bind.loop();assert(bind.shared_bus_locked && bind.pending_bind_address==1);
  ++now;bind.loop();assert(!bind.shared_bus_locked && !bind.pending_bind_address);
  assert(bind.assignDiscoveredDevice("ABC"));
  now=bind.waiting_mode_start+90000;bind.loop();
  assert(!bind.shared_bus_locked && !bind.pending_bind_address && !bind.mode && bind.sent.size()==3);
}
'''
with TemporaryDirectory() as tmp:
    run(['g++', '-std=c++11', '-O2', '-iquote', module, '-x', 'c++', '-', '-o', tmp+'/test'],
        input=code, text=True, check=True)
    run([tmp+'/test'], check=True, cwd=tmp)
print('RS-485: relay 12 polls/60 s, retries, recovery, STOP, queue limits and deferred bind passed')

libraries = sorted((root / '.pio/libdeps').glob('*/ArduinoJson/src/ArduinoJson.h'))
if not libraries:
    print('Skipped JSON round trip. Install the PlatformIO ArduinoJson dependency first.')
else:
    config_test = r'''
#include <cassert>
#include <map>
#include <string>
#include <ArduinoJson.h>
using byte = uint8_t;
using String = std::string;
struct {
  std::map<String, String> values;
  bool hasArg(String name) {return values.count(name);}
  String arg(String name) {return values[name];}
  void send(int code, const char*, const char*) {assert(code == 400);}
} server;
#define String(value) std::to_string(value)
#define ENABLE_ADAPTIVE_METER_POLL
#include "my_485/retry_settings.h"
int main(){
  DynamicJsonDocument data(2048);
  loadRetrySettings(data);
  assert(readRetrySettings() && retrySchedule.limit==60);
  server.values={{"retry_first_s","5"},{"retry_next_s","10"},{"retry_max_s","300"}};
  assert(readRetrySettings());
  for (String bad:{"","0","60","-1","4a","123456"}){
    server.values["retry_first_s"]=bad;
    assert(!readRetrySettings() && retrySchedule.first==5);
  }
  saveRetrySettings(data);
  String saved;
  serializeJson(data,saved);
  retrySchedule=RetrySchedule();
  assert(!deserializeJson(data,saved));
  loadRetrySettings(data);
  assert(retrySchedule.first==5 && retrySchedule.next==10 && retrySchedule.limit==300);
#ifndef MY_485
  JsonArray fields=data.createNestedArray("data");
  addRetryFields(fields);
  addMeterStats(fields);
  assert(!data.overflowed() && fields.size()==6);
  assert(fields[3]["name"]=="bus_requests" && fields[4]["name"]=="bus_timeouts");
  assert(fields[5]["name"]=="bus_wait_ms" && fields[5]["readonly"]==true);
  String out="{";
  appendRetrySettings(out);
  assert(!deserializeJson(data,out+"\"end\":true}"));
  assert(data["retry_max_s"]==300);
#endif
}
'''
    with TemporaryDirectory() as tmp:
        for flags in [[], ['-DMY_485']]:
            run(['g++', '-std=c++11', '-O1', '-iquote', module, '-I', libraries[0].parent, *flags,
                 '-x', 'c++', '-', '-o', tmp+'/test'], input=config_test, text=True, check=True)
            run([tmp+'/test'], check=True, cwd=tmp)
    print('TAC/KWS and MY_485 retry fields, HTTP validation and JSON round trip passed')
