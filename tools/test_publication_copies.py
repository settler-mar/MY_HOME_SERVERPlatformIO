"""Проверка копий аргументов публикации на host. Не измеряет heap ESP."""
from pathlib import Path
import subprocess,tempfile
p=Path(__file__).resolve().parents[1] / 'src/base/base_module.h'
s=p.read_text()
start=s.index('void pub_value(String addr, byte j, String val)\n')
end=s.index('#if defined(ESP32) && defined(TWO_CORE)', start)
wrappers=s[start:end]
stub=r'''
#include <cassert>
#include <cstdlib>
#include <string>
#include <cstdio>
#include <utility>
using byte = unsigned char;
struct String : std::string {
  using std::string::string;
  static unsigned copies, moves;
  String() = default;
  String(const String& other) : std::string(other) { ++copies; }
  String(String&& other) : std::string(std::move(other)) { ++moves; }
  String(unsigned n) : std::string(std::to_string(n)) {}
  String(int n) : std::string(std::to_string(n)) {}
  String(double n) : std::string(std::to_string(n)) {}
  String(unsigned char n) : std::string(std::to_string(n)) {}
  char charAt(size_t i) { return (*this)[i]; }
  String substring(size_t a) { return String(c_str()+a); }
};
unsigned String::copies=0, String::moves=0;
static const char *a="lrewriter-0-3:id=10.ch_0";
static const char *v="12345678901234567890";
unsigned delivered=0;
void pub_value(String addr, byte j, String val, unsigned key) {
  assert(addr == a && j==255 && key==0); assert(val==v || val=="123"); ++delivered;
}
void pub_value_t(String addr, byte j, String val) {
  assert(addr == a && j==255); assert(val==v || val=="123"); ++delivered;
}
'''
main=r'''
template<class F> void test(const char *name,F f) {
 String::copies=String::moves=0;
 auto before=delivered;
 f();
 assert(delivered==before+1);
 assert(String::copies == (std::string(name).find("lvalues") != std::string::npos ? 2u : 0u));
 printf("%s copies=%u moves=%u delivered=1\n",name,String::copies,String::moves);
}
int main(){
 test("pub_value String temporaries",[](){pub_value(String(a),String(v));});
 test("pub_value unsigned",[](){pub_value(String(a),123u);});
 test("pub_value_t String temporaries",[](){pub_value_t(String(a),String(v));});
 test("pub_value_t unsigned",[](){pub_value_t(String(a),123u);});
 test("pub_value_retained String temporaries",[](){pub_value_retained(String(a),String(v));});
 test("pub_value_retained unsigned",[](){pub_value_retained(String(a),123u);});
 const String address(a),value(v);
 test("pub_value String preserved lvalues",[&](){pub_value(address,value);});
 assert(address==a && value==v);
 test("pub_value_t String preserved lvalues",[&](){pub_value_t(address,value);});
 assert(address==a && value==v);
}
'''
with tempfile.TemporaryDirectory() as d:
 e=Path(d)/'test'
 subprocess.run(['g++','-std=c++11','-O2','-x','c++','-','-o',e],input=stub+wrappers+main,text=True,check=True)
 subprocess.run([e],check=True)
