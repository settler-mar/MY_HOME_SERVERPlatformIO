#!/usr/bin/env python3
"""Check production Modbus JSON forms against the HTTP command contract."""
import json
import unittest
from subprocess import run
from tempfile import TemporaryDirectory
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
BASE = ROOT / 'data/pages_base'
HTTP = (ROOT / 'src/module/my_485/custom_http.h').read_text()
NAMES = ['', '_scan', '_templates', '_template', '_device']

class CustomHttpContract(unittest.TestCase):
    def test_forms(self):
        for suffix in NAMES:
            name = 'my_485_custom' + suffix
            page = json.loads((BASE / (name + '.json')).read_text())
            self.assertEqual(page['url'], '/' + name)
            self.assertEqual(page['sub-menu'], '/pages/my_485_custom_nav.json')
            for item in page['data']:
                self.assertIn(item['type'], ('form', 'table'))
                if item['type'] != 'form':
                    continue
                self.assertFalse(item['submit'])
                fields = {field.get('name') for field in item['data']}
                for section in item.get('sections', []):
                    self.assertTrue(set(section['fields']) <= fields)
                for field in item['data']:
                    if field['type'] == 'button':
                        command = field['vars']['command']
                        self.assertIn('command == "' + command + '"', HTTP, command)

    def test_write_separate_and_confirmed(self):
        page = json.loads((BASE / 'my_485_custom_device.json').read_text())
        forms = [x['data'] for x in page['data'] if x['type'] == 'form']
        names = [{f.get('name') for f in form} for form in forms]
        self.assertTrue(any('writeEnabled' in n and 'writeValue' not in n for n in names))
        self.assertTrue(any({'writeChannel','writeValue','confirmWrite'} <= n for n in names))
        self.assertIn('server.arg("confirmWrite") != "1"', HTTP)
        self.assertIn('!boot && v["writeEnabled"].as<bool>()', HTTP)
        self.assertIn('server.arg("bus_revision") != String(bus_revision)', HTTP)
        self.assertNotIn('MY_485_SERIAL.write', HTTP)

    def test_scanner_pages_and_service_confirmation(self):
        page = json.loads((BASE / 'my_485_custom_scan.json').read_text())
        fields = {f.get('name'): f for f in page['data'][0]['data'] if f.get('name')}
        self.assertEqual(set(fields['scanBaud']['variant']), {'0','1','9600','19200','38400','57600','115200'})
        self.assertEqual(set(fields['scanPage']['variant']), {'0','1'})
        self.assertIn('(!confirmed || !customServiceAvailable())', HTTP)
        self.assertEqual(set(fields['scanFormat']['variant']), set(map(str,range(7))))
        self.assertEqual(set(fields['addressMode']['variant']), {'0','1'})
        self.assertIn('if (byAddress && addressMode) { firstAddress = 1; lastAddress = 247; }', HTTP)
        self.assertEqual(fields['firstAddress']['visibleWhen'], {'addressMode':0})
        self.assertEqual(fields['lastAddress']['visibleWhen'], {'addressMode':0})
        self.assertNotIn('visibleWhen', fields['registerAddress'])
        self.assertIn('server.hasArg("registerAddress") ? "registerAddress" : "firstAddress"', HTTP)
        self.assertIn('response["registerAddress"] = scanRegisterAddress', HTTP)
        self.assertIn('offset = scan.done', HTTP)
        self.assertIn('scan.done >= scan.total', HTTP)
        self.assertIn('format = scan.formatMode; page = scan.page', HTTP)
        self.assertIn('row["format"] = Runtime::formatName(item.format)', HTTP)
        self.assertIn('response["serviceConfirmed"] = 0', HTTP)

    def test_mqtt_permission_is_session_only(self):
        page = json.loads((BASE / 'my_485_custom_device.json').read_text())
        forms = [x['data'] for x in page['data'] if x['type'] == 'form']
        names = [{f.get('name') for f in form} for form in forms]
        self.assertTrue(any({'mqttWriteEnabled','mqttToken','mqttCommandFormat'} <= n for n in names))
        self.assertIn('dev->mqttWriteEnabled = bool(allow)', HTTP)
        self.assertIn('candidate->mqttWriteEnabled = false', HTTP)
        self.assertNotIn('doc["mqttWriteEnabled"]', HTTP)
        self.assertIn('LocalAddress::busSlots.names[dev->slot]', HTTP)
        self.assertIn('/rs485/write_token', HTTP)

    def test_boot_load_uses_directory_record_ids(self):
        self.assertIn('uint8_t bits[32]', HTTP)
        self.assertIn('name.endsWith(".json.bak")', HTTP)
        self.assertIn('name.endsWith(".json")', HTTP)
        self.assertIn('recordIds(maps,devices)', HTTP)
        self.assertIn('!maps.has(id) || !read(true,id,doc)', HTTP)
        self.assertIn('!devices.has(id) || !read(false,id,doc)', HTTP)

    def test_slot_persisted_before_device(self):
        reserve = HTTP.index('int reserved = LocalAddress::busSlots.add(id)')
        persist = HTTP.index('if (!save())', reserve)
        device = HTTP.index('if (!store(false,id,doc))', persist)
        install = HTTP.index('custom_runtime.installDevice(candidate.get())',device)
        self.assertLess(reserve,persist)
        self.assertLess(persist,device)
        self.assertLess(device,install)
        self.assertIn('LocalAddress::busSlots.names[reserved] = 0',HTTP[persist:device])
        self.assertIn('if (recovered && !save())',HTTP)
        self.assertIn('LocalAddress::busSlots = before',HTTP)
        self.assertIn('LocalAddress::busSlots.find(id) != int(slot)',HTTP)

    def test_retirement_and_safe_metadata(self):
        self.assertIn('retired |= mqttReadMask(previous)',HTTP)
        self.assertIn('retired &= ~mqttReadMask(candidate.get())',HTTP)
        self.assertIn('mode == 1 || mode == 4 || mode == 5',HTTP)
        self.assertNotIn('customRuntimeDiscovery(true)',HTTP)
        self.assertIn('customRuntimeRetire(slot,stableNumber(slot,id),retired)',HTTP)
        self.assertIn('metadata.size() != dev->map->count',HTTP)
        self.assertIn('if (matches != 1)',HTTP)

    def test_timeout_and_operating_baud(self):
        for suffix in ('_device','_scan'):
            page = json.loads((BASE / ('my_485_custom'+suffix+'.json')).read_text())
            fields = [f for form in page['data'] for f in form.get('data',[]) if f.get('name')=='timeoutMs']
            self.assertEqual(fields[0]['number']['min'],50)
        self.assertIn('jsonUInt(v["timeoutMs"],50,1000)',HTTP)
        self.assertIn('customSetOperatingBaud(previous,true)',HTTP)
        self.assertIn('saveJsonFileAtomic(operatingPath,doc)',HTTP)
        self.assertIn('response["operatingActual"] = customOperatingBaud()',HTTP)
        self.assertIn('readControl(templateId,fc,firstReg)',HTTP)
        self.assertIn('&prefillFc=',HTTP)

    def test_offline_config_bounds(self):
        page = json.loads((BASE / 'my_485_custom_device.json').read_text())
        fields = {f.get('name'): f for item in page['data'] for f in item.get('data',[])}
        self.assertEqual(fields['offlineThreshold']['number']['min'],1)
        self.assertEqual(fields['retryMs']['number']['max'],3600000)
        label = HTTP[HTTP.index('static bool label('):HTTP.index('static String escape(')]
        uint = HTTP[HTTP.index('static bool jsonUInt('):HTTP.index('static bool readControl(')]
        parse = HTTP[HTTP.index('static Runtime::Device* parseDevice('):HTTP.index('static unsigned dependentCount(')]
        source = """
#include <ArduinoJson.h>
#include <cassert>
#include "my_485/custom_runtime.h"
using Runtime = CustomModbusRuntime;
""" + label + uint + parse + r"""
int main() {
  Runtime runtime;
  const ModbusMap::ParameterDescriptor param={1,0,0,1,ModbusMap::Access::R,ModbusRtu::ValueType::U16,ModbusRtu::ByteOrder::ABCD,0,3};
  auto* map=runtime.createMap(1,&param,1,nullptr,0,128,1);
  assert(map && runtime.installMap(map));
  DynamicJsonDocument doc(1024);
  doc["address"]=10; doc["slot"]=0; doc["mapId"]=1; doc["name"]="test";
  doc["periodMs"]=1000; doc["timeoutMs"]=250; doc["writeEnabled"]=false;
  doc.createNestedArray("modes").add(1);
  auto* dev=parseDevice(runtime,doc,10,true);
  assert(dev && dev->offlineThreshold==3 && dev->retryMs==5000); delete dev;
  doc["offlineThreshold"]=0; assert(!parseDevice(runtime,doc,10,true));
  doc["offlineThreshold"]=256; assert(!parseDevice(runtime,doc,10,true));
  doc["offlineThreshold"]="3"; assert(!parseDevice(runtime,doc,10,true));
  doc["offlineThreshold"]=255;
  doc["retryMs"]=99; assert(!parseDevice(runtime,doc,10,true));
  doc["retryMs"]=UINT32_MAX; assert(!parseDevice(runtime,doc,10,true));
  doc["retryMs"]=3600000;
  dev=parseDevice(runtime,doc,10,true);
  assert(dev && dev->offlineThreshold==255 && dev->retryMs==3600000); delete dev;
}
"""
        with TemporaryDirectory() as tmp:
            path = Path(tmp) / 'test.cpp'
            binary = Path(tmp) / 'test'
            path.write_text(source)
            run(['g++','-std=c++11','-DMY_485_CUSTOM_MODBUS',
                 '-iquote',str(ROOT/'src/module'),
                 '-I',str(ROOT/'.pio/libdeps/industrial_panel_eth01/ArduinoJson/src'),
                 str(path),'-o',str(binary)],check=True)
            run([str(binary)],check=True)

    def test_nav(self):
        entries = json.loads((BASE / 'my_485_custom_nav.json').read_text())
        self.assertEqual([x['url'] for x in entries], [
            '/#my_485','/#my_485_custom','/#my_485_custom_scan','/#my_485_custom_templates'])

if __name__ == '__main__':
    unittest.main()
