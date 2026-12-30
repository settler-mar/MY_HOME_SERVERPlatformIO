"""Проверка копий аргументов ReSender на host в 64 правилах."""
from pathlib import Path
import subprocess, tempfile
root=Path(__file__).resolve().parents[1] / 'src/module/reSender'
base=(root/'base.h').read_text()
b=base.index('  virtual void _dataInAll(')
e=base.index('  virtual void _applyInput', b)
body=base[b:e]
derived=[]
for file,cls in [('diferent.h','RSDiferent'),('interrupts.h','RSInterruptsModel'),('tds.h','RSTDSModel')]:
 s=(root/file).read_text()
 b=s.index('void '+cls+'::_dataInAll(')
 e=s.index('\n}',b)+2
 declaration=s[b:s.index('\n',b)].replace(cls+'::','')+' override;'
 derived.append((declaration,s[b:e]))
pre=r'''
#include <cassert>
#include <string>
#include <cstdio>
#include <utility>
using byte=unsigned char;
struct String : std::string {
  using std::string::string;
  static unsigned copies;
  String(const String& other) : std::string(other) { ++copies; }
  String(String&& other) : std::string(std::move(other)) {}
};
unsigned String::copies=0;
float StringToFloat(const String& s){return std::stof(s);}
struct SignalAddress {
  String source;
  bool matches(const String& addr) const {return source==addr;}
};
struct ReSenderMod {
'''
main=r'''
int main(){
  const String secondary("lrewriter-0-3:id=12.ch_0"), other("lrewriter-0-3:id=13.ch_0"), value("123.000000000000000");
  ReSenderMod plain[61];
  RSDiferent d{{},0};
  RSInterruptsModel intr;
  RSTDSModel tds;
  d.input2.source=String(secondary); intr.values_in[0].source=String(secondary); intr.values_in[1].source=String(other); tds.temp_addr.source=String(secondary);
  ReSenderMod* rules[64]; for(unsigned i=0;i<61;i++)rules[i]=plain+i;
  rules[61]=&d; rules[62]=&intr; rules[63]=&tds;
  unsigned accepted=0;
  String::copies=0;
  for (unsigned i=0;i<64;i++) accepted+=rules[i]->_acceptInput(secondary,value,i==0);
  assert(accepted==1 && String::copies==0);
  assert(d.val2==123 && intr.data_in_has_update[0] && intr.data_in[0]==123 && !intr.data_in_has_update[1] && tds.temperture==123);
  printf("64 rules, 1 primary, 3 secondary matches: copies=%u, correct updates\n",String::copies);
  String::copies=0; accepted=0;
  for(unsigned i=0;i<64;i++)accepted+=rules[i]->_acceptInput(other,value,false);
  assert(String::copies==0 && !accepted && intr.data_in_has_update[1] && intr.data_in[1]==123);
  printf("64 rules, 0 primary, 1 secondary match: copies=%u, correct updates\n",String::copies);
}
'''
# std::string is intentionally a stub, counts actual overload argument copies, not ESP heap.
# make source assignable and initialized with empty values
pre=pre.replace('static unsigned copies;','static unsigned copies;\n  String()=default;\n  String& operator=(const String&)=default;\n  String& operator=(String&&)=default;')
source=pre+body+'};\n'
source+='struct RSDiferent: ReSenderMod {SignalAddress input2; float val2=0; '+derived[0][0]+'};\n'
source+='struct RSInterruptsModel: ReSenderMod {byte chenal_count=2; SignalAddress values_in[2]; float data_in[2]{}; bool data_in_has_update[2]{}; '+derived[1][0]+'};\n'
source+='struct RSTDSModel: ReSenderMod {SignalAddress temp_addr; float temperture=19; '+derived[2][0]+'};\n'
source+='\n'.join(d[1] for d in derived)+main.replace('RSDiferent d{{},0};','RSDiferent d;')
with tempfile.TemporaryDirectory() as folder:
 exe=Path(folder)/'test'
 subprocess.run(['g++','-std=c++11','-O2','-x','c++','-','-o',exe],input=source,text=True,check=True)
 subprocess.run([exe],check=True)
