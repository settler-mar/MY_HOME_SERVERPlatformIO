"""Host regression for numeric conversion. Extract the actual firmware functions."""
import argparse
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory

ROOT = Path(__file__).resolve().parents[1]
parser = argparse.ArgumentParser()
parser.add_argument("--source", type=Path, default=ROOT / "src/base/convert.h")
parser.add_argument("--baseline", action="store_true")
parser.add_argument("--word32", action="store_true")
args = parser.parse_args()
source = args.source.read_text()

def extract(signature):
    start = source.index(signature)
    return source[start:source.index("\n}", start) + 2]

host = r'''
#include <cassert>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <iostream>
#include <string>
using byte = uint8_t;
#ifdef WORD32
using word = uint32_t;
#else
using word = uint16_t;
#endif
struct String : std::string {
  using std::string::string;
  using std::string::operator=;
  String(const std::string &s) : std::string(s) {}
  String(const String &s) : std::string(s) { ++copies; }
  static unsigned copies, arrays, chars;
  String &operator=(char c) { ++chars; assign(1,c); return *this; }
  char charAt(size_t i) const { return at(i); }
  int toInt() const { return atoi(c_str()); }
  void toCharArray(char *out, size_t n) const {
    ++arrays; assert(n > size()); memcpy(out, data(), size()); out[size()]=0;
  }
};
unsigned String::copies=0, String::arrays=0, String::chars=0;
bool isDigit(char c) { return c >= '0' && c <= '9'; }
'''
cases = r'''
word expectedWord(const String &s) {
  word result=0;
  for (char c : s) {
    if (c<'0'||c>'9') break;
    result=word(result*10+c-'0');
  }
  return result;
}
int main(int argc, char **) {
  if(argc>1) {
    String s(std::string(256,'9'));
    assert(StringToWord(s)==expectedWord(s));
    return 0;
  }
  for(const String s : {"", "0", "65535", "65536", "4294967295", "4294967296", "9999999", "2.9", "-2", "+2",
                        " 12", "123abc", "12e2", "7,5", "1e-3", "NaN", "inf", "-0", "0x10"}) {
    assert(StringToWord(s)==expectedWord(s));
    float old=atof(s.c_str()), now=StringToFloat(s);
    assert((std::isnan(old)&&std::isnan(now)) || (old==now && std::signbit(old)==std::signbit(now)));
  }
  for(size_t n : {1, 254, 255}) {
    String s(std::string(n,'9'));
    assert(StringToWord(s)==expectedWord(s));
  }
  String embedded(std::string("14\0" "92",5));
  assert(StringToWord(embedded)==14 && StringToFloat(embedded)==14);
  String::copies=String::arrays=String::chars=0;
  String value("12345.5");
  assert(StringToWord(value)==12345 && StringToFloat(value)==12345.5);
  std::cout << "String copies=" << String::copies << " arrays=" << String::arrays
            << " digit assignments=" << String::chars << "\n";
#ifndef BASELINE
  assert(!String::copies && !String::arrays && !String::chars);
  for(size_t n : {256, 300, 4096}) {
    String s(std::string(n,'9'));
    assert(StringToWord(s)==expectedWord(s));
  }
#endif
}
'''
with TemporaryDirectory() as tmp:
    cpp = Path(tmp) / "conversion.cpp"
    exe = Path(tmp) / "conversion"
    cpp.write_text(host + extract("word StringToWord(") + "\n" +
                   extract("float StringToFloat(") + "\n" + cases)
    cmd = ["g++", "-std=c++11", "-O2", str(cpp), "-o", str(exe)]
    if args.baseline:
        cmd.append("-DBASELINE")
    if args.word32:
        cmd.append("-DWORD32")
    subprocess.run(cmd, check=True)
    subprocess.run([exe], check=True, timeout=5)
    try:
        subprocess.run([exe, "long"], check=True, timeout=1)
    except subprocess.TimeoutExpired:
        if not args.baseline:
            raise
        print("Baseline: 256-digit input does not terminate.")
    else:
        assert not args.baseline, "Expected the original byte index to wrap."
        print("PASS: long input terminates; no model String copies or temporary arrays.")
