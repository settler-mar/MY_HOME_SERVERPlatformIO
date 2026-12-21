"""Compare F06 and F03 alternatives on the ReSender RAM disk. No ESP access."""
import json
import subprocess
from tempfile import TemporaryDirectory

from test_resender_littlefs import HOST, LFS, ROOT, part


def compact(value):
    return json.dumps(value, ensure_ascii=False, separators=(",", ":"))


def fixture():
    group = json.loads((ROOT / "web_app/public/rewriter-0").read_text())
    rows = [compact(dict(param=data, type=kind, addr=addr))
            for data, kind, addr in zip(group["mode_param"], group["mode_type"], group["mode"])]
    page = json.loads((ROOT / "data/pages_base/rewriter.json").read_text())
    page.update(title="ReSender", url="/rewriter-0")
    return ("const std::vector<String> rows = {" + ",".join(map(compact, rows)) + "};\n"
            + "const String page = " + compact(compact(page)) + ";\n")


if __name__ == "__main__":
    method = part(ROOT / "src/module/resender.h", "bool ReSender::saveRules(", "bool ReSender::json(")
    host = HOST.replace("return lfs_file_write(", "appBytes += n; return lfs_file_write(")
    assert "appBytes" in host
    host = host.replace("cuts.push_back(disk);", "if (capture) cuts.push_back(disk);")
    program = ("static unsigned appBytes; static bool capture = true;\n" + host + method + fixture()
               + (ROOT / "tools/benchmark_storage.cpp").read_text())
    with TemporaryDirectory() as temp:
        subprocess.run(["gcc", "-O2", "-std=c99", "-DLFS_NO_ERROR", "-c",
                        LFS / "lfs.c", LFS / "lfs_util.c"], cwd=temp, check=True)
        subprocess.run(["g++", "-O2", "-std=c++17", "-I", LFS, "lfs.o", "lfs_util.o",
                        "-x", "c++", "-", "-o", "bench"], cwd=temp, input=program,
                       text=True, check=True)
        subprocess.run(["./bench"], cwd=temp, check=True, timeout=30)
