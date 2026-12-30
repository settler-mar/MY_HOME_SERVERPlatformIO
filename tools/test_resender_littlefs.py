"""Run ReSender::saveRules against LittleFS 2 on a RAM disk. No device access."""
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory

from test_resender_dispatch import ROOT, part

LFS = (Path.home() / ".platformio/packages/framework-arduinoespressif8266"
       / "libraries/LittleFS/lib/littlefs")

HOST = r'''
#include "lfs.h"
#include <cassert>
#include <cstring>
#include <iostream>
#include <string>
#include <vector>
using String = std::string;
using byte = uint8_t;
#include <ArduinoJson.h>
#include "signal_address.h"
#include "address_storage.h"
using Image = std::vector<uint8_t>;
static Image disk(32 * 4096, 0xff);
static std::vector<Image> cuts;
static lfs_t fs;
static lfs_config config;
static const char *path = "/config/rewriter-0.json";

static void configure() {
  config.read_size = config.prog_size = 16;
  config.block_size = 4096;
  config.block_count = 32;
  config.block_cycles = 100;
  config.cache_size = 256;
  config.lookahead_size = 8;
  config.read = [](const lfs_config*, uint32_t b, uint32_t off, void *dst, uint32_t n) {
    memcpy(dst, disk.data() + b * 4096 + off, n);
    return 0;
  };
  config.prog = [](const lfs_config*, uint32_t b, uint32_t off, const void *src, uint32_t n) {
    for (uint32_t i = 0; i < n; i++) {
      disk[b * 4096 + off + i] &= ((const uint8_t*)src)[i];
      if (i + 1 == n / 2) cuts.push_back(disk);
    }
    cuts.push_back(disk);
    return 0;
  };
  config.erase = [](const lfs_config*, uint32_t b) {
    for (int i : {0, 2048}) {
      memset(disk.data() + b * 4096 + i, 0xff, 2048);
      cuts.push_back(disk);
    }
    return 0;
  };
  config.sync = [](const lfs_config*) { return 0; };
}

struct File {
  lfs_file_t file = {};
  bool opened;
  File(const String& name, const String& mode) {
    int flags = mode == "r" ? LFS_O_RDONLY : LFS_O_WRONLY | LFS_O_CREAT | LFS_O_TRUNC;
    opened = !lfs_file_open(&fs, &file, name.c_str(), flags);
  }
  ~File() { close(); }
  void close() {
    if (opened) assert(!lfs_file_close(&fs, &file));
    opened = false;
  }
  operator bool() const { return opened; }
  size_t size() { return lfs_file_size(&fs, &file); }
  size_t readBytes(char *data, size_t n) { return lfs_file_read(&fs, &file, data, n); }
  size_t write(const uint8_t *data, size_t n) { return lfs_file_write(&fs, &file, data, n); }
};
struct {
  File open(const String& name, const String& mode) { return File(name, mode); }
  bool rename(const String& from, const String& to) {
    return !lfs_rename(&fs, from.c_str(), to.c_str());
  }
  void remove(const String& name) { lfs_remove(&fs, name.c_str()); }
} FileFS;
struct ReSender {
  String url = "rewriter-0";
  bool saveRules(const String&, bool* = nullptr);
};
'''

HOST += (ROOT / "src/base/storage_stats.h").read_text().replace("#pragma once", "")

TEST = r'''
String readRules() {
  File f(path, "r");
  assert(f && f.size() < 5000);
  String data(f.size(), ' ');
  assert(f.readBytes(&data[0], data.size()) == data.size());
  String decoded;
  assert(SignalStore::decode(data,decoded));
  return decoded;
}

int main() {
  configure();
  assert(!lfs_format(&fs, &config));
  assert(!lfs_mount(&fs, &config));
  assert(!lfs_mkdir(&fs, "/config"));
  ReSender group;
  String old = "[]";
  assert(group.saveRules(old));
  for (int length : {10, 1400, 1500, 0}) {
    String next = length ? R"([{"type":1,"addr":"l)" + String(length, 'a') + R"(","param":"{}"}])" : "[]";
    cuts.clear();
    assert(group.saveRules(next));
    assert(readRules() == next && !cuts.empty());
    assert(!lfs_unmount(&fs));
    Image committed = disk;
    unsigned previous = 0, updated = 0;
    auto snapshots = std::move(cuts);
    for (const auto &image : snapshots) {
      disk = image;
      assert(!lfs_mount(&fs, &config));
      String found = readRules();
      assert(found == old || found == next);
      if (found == old) previous++; else updated++;
      cuts.clear();
      assert(group.saveRules(next));
      assert(readRules() == next);
      assert(!lfs_unmount(&fs));
    }
    assert(previous && updated);
    disk = committed;
    assert(!lfs_mount(&fs, &config));
    cuts.clear();
    assert(group.saveRules(next) && cuts.empty());
    std::cout << next.size() << " bytes: old=" << previous << " new=" << updated << std::endl;
    old = next;
  }
  // Leave no free block for a non-inline configuration.
  String large(4080, 'x');
  {
    File fill("/fill", "w");
    assert(fill);
    for (int i = 0; i < 128; i++) {
      if (fill.write((const uint8_t*)large.data(), large.size()) != large.size())
        break;
      assert(!lfs_file_sync(&fs, &fill.file));
    }
    fill.close();
  }
  if (lfs_fs_size(&fs) < (int)config.block_count) {
    File last("/last", "w");
    assert(last && last.write((const uint8_t*)large.data(), 1024) == 1024);
  }
  assert(lfs_fs_size(&fs) == (int)config.block_count);
  large.resize(1024);
  assert(!group.saveRules("[\"" + large + "\"]"));
  assert(readRules() == old);
  assert(!lfs_unmount(&fs));
  assert(!lfs_mount(&fs, &config));
  assert(readRules() == old);
  assert(!lfs_unmount(&fs));
  std::cout << "Full filesystem OK" << std::endl;
}
'''

if __name__ == "__main__":
    method = part(ROOT / "src/module/resender.h", "bool ReSender::saveRules(", "bool ReSender::json(")
    with TemporaryDirectory() as temp:
        subprocess.run(["gcc", "-std=c99", "-c", LFS / "lfs.c", LFS / "lfs_util.c"],
                       cwd=temp, check=True)
        subprocess.run(["g++", "-std=c++17", "-I", LFS, "-I", ROOT / "src/base",
                        "-I", ROOT / ".pio/libdeps/industrial_panel_eth01/ArduinoJson/src", "lfs.o", "lfs_util.o",
                        "-x", "c++", "-", "-o", "check"], cwd=temp,
                       input=HOST + method + TEST, text=True, check=True)
        subprocess.run(["./check"], cwd=temp, check=True, timeout=10)
