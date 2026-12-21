"""Host CPU time. Run with python3 tools/benchmark_resender.py [src]."""
from pathlib import Path
import subprocess
import sys
from tempfile import TemporaryDirectory

from test_resender_dispatch import ROOT, program

src = Path(sys.argv[1]) if len(sys.argv) > 1 else ROOT / "src"
code = program(src).split("void expect(")[0]
code = code.replace("using std::string::string;", """
  using std::string::string;
  explicit String(double x) : std::string(std::to_string(x)) {}
""")
code += r"""
#include <algorithm>
#include <ctime>
struct RSFormulaModel {
  int mode = 0;
  float a=2, b=3, c=4, d=5;
  String addr_out="lresult";
  void _dataIn(String);
  void send(String, String value) { result += value.size(); }
  volatile size_t result=0;
};
"""
formula = (src / "module/reSender/formula.h").read_text()
code += formula[formula.index("void RSFormulaModel::_dataIn"):]
code += r"""
template<class Fn> void measure(const char *label, Fn fn) {
  double samples[7];
  for (auto &ns : samples) {
    auto start = clock();
    for (int i=0; i<30000; i++) fn();
    ns = (clock()-start)*1e9/CLOCKS_PER_SEC/30000;
  }
  std::sort(samples, samples+7);
  std::cout << label << " " << samples[3] << " ns\n";
}
int main() {
  volatile double result=0;
  String value="12345.678", addr="lpanel.geiger.rate_sample";
  measure("float", [&]{result+=StringToFloat(value);});
  measure("word", [&]{result+=StringToWord(value);});
  RSFormulaModel formula;
  for(int mode : {0,1}) {
    formula.mode=mode;
    measure(mode ? "rational" : "cubic", [&]{formula._dataIn(value);});
  }
  for (int n : {1, 32, 128}) {
    ReSenderMod first("lother",0,1);
    auto last=&first;
    for (int i=1; i<n; i++) {
      last->next(new ReSenderMod("lother",i,1));
      last=last->next();
    }
    ReSender bus{&first};
    std::cout << n << " ";
    measure("dispatch-miss", [&]{bus.dataIn(addr,value);});
    assert(calls.empty());
    last->next(new ReSenderMod(addr, n, 1));
    last->next()->setParams(R"({"addr_out":"lresult"})");
    std::cout << n << " misses + 1 ";
    measure("dispatch-hit", [&]{
      bus.dataIn(addr,value);
      assert(calls.size() == 1);
      calls.clear();
    });
  }
}
"""
with TemporaryDirectory() as temp:
    binary = Path(temp) / "benchmark"
    subprocess.run(["g++", "-std=c++11", "-O2", "-I",
                    ROOT / ".pio/libdeps/industrial_panel_eth01/ArduinoJson/src",
                    "-x", "c++", "-", "-o", binary], input=code, text=True, check=True)
    subprocess.run([binary], check=True)
