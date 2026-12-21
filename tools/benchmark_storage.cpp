// Host-only experiment. benchmark_storage.py supplies the RAM disk and saveRules.
#include <algorithm>
#include <chrono>
#include <cstddef>
#include <cstdlib>
#include <new>
using Clock = std::chrono::steady_clock;
using std::to_string;

// Count requested C++ heap bytes during a read. LittleFS uses separate C caches.
static size_t liveBytes, peakBytes;
struct alignas(std::max_align_t) Header { size_t bytes; };
void *operator new(size_t size) {
  auto p = static_cast<Header*>(std::malloc(sizeof(Header) + size));
  if (!p) throw std::bad_alloc();
  p->bytes = size;
  liveBytes += size;
  peakBytes = std::max(peakBytes, liveBytes);
  return p + 1;
}
void operator delete(void *data) noexcept {
  if (!data) return;
  auto p = static_cast<Header*>(data) - 1;
  liveBytes -= p->bytes;
  std::free(p);
}
void operator delete(void *data, size_t) noexcept { ::operator delete(data); }

static decltype(config.prog) program;
static decltype(config.erase) eraseBlock;
static unsigned programs, bytes, erases, directoryBytes;
static lfs_block_t pairBlocks[2];

void beginSample() {
  cuts.clear();
  programs = bytes = erases = appBytes = directoryBytes = 0;
  lfs_dir_t dir;
  assert(!lfs_dir_open(&fs, &dir, "/config"));
  assert(!dir.m.split);
  std::copy_n(dir.head, 2, pairBlocks);
  assert(!lfs_dir_close(&fs, &dir));
}

void report(const String& name) {
  assert(cuts.size() == 2 * (programs + erases));
  std::cout << name << " requested=" << appBytes << " programmed=" << bytes
            << " config_pair=" << directoryBytes << " prog=" << programs
            << " erase=" << erases << " cuts=" << cuts.size() << std::endl;
}

void resetDisk() {
  disk.assign(disk.size(), 0xff);
  assert(!lfs_format(&fs, &config));
  assert(!lfs_mount(&fs, &config));
  assert(!lfs_mkdir(&fs, "/config"));
}

String readFile(const String& name) {
  File f(name, "r");
  if (!f) return "";
  String value(f.size(), ' ');
  assert(f.readBytes(&value[0], value.size()) == value.size());
  return value;
}

String readPart(const String& name) {
  return readFile("/config/" + name + ".json");
}

struct Rule {
  unsigned id, revision;
  String data;
  String key() const { return "rule-" + to_string(id) + "-" + to_string(revision); }
};
using Group = std::vector<Rule>;

String join(const Group& group) {
  String value = "[";
  for (auto& rule : group) {
    if (value.size() > 1) value += ',';
    value += rule.data;
  }
  return value + "]";
}

// Two alternating lists. Each references immutable versions of the rule files.
// For this bounded prototype, the fixture supplies stable IDs and revisions.
String indexName(unsigned generation) {
  return "index-" + to_string(generation % 2);
}

bool save(const Group& group, unsigned generation, bool split) {
  if (!split) return ReSender().saveRules(join(group));
  String index = to_string(generation) + "\n";
  for (const auto& rule : group) {
    if (!ReSender{rule.key()}.saveRules(rule.data)) return false;
    index += rule.key() + "\n";
  }
  return ReSender{indexName(generation)}.saveRules(index);
}

String load(bool split) {
  if (!split) return readFile(path);
  String a = readPart(indexName(0)), b = readPart(indexName(1));
  if (std::atoi(a.c_str()) < std::atoi(b.c_str())) a.swap(b);
  for (const auto *index : {&a, &b}) {
    if (index->empty() || index->back() != '\n') continue;
    size_t pos = index->find('\n') + 1;
    String value = "[";
    while (pos < index->size()) {
      size_t end = index->find('\n', pos);
      String record = readPart(index->substr(pos, end - pos));
      if (record.empty()) break;
      if (value.size() > 1) value += ',';
      value += record;
      pos = end + 1;
    }
    if (pos == index->size()) return value + "]";
  }
  return "";
}

void checkCuts(const String& before, const String& after, bool split) {
  assert(!lfs_unmount(&fs));
  auto committed = disk;
  auto snapshots = std::move(cuts);
  unsigned previous = 0, current = 0;
  for (const auto& image : snapshots) {
    disk = image;
    assert(!lfs_mount(&fs, &config));
    String value = load(split);
    if (value == before) previous++;
    else if (value == after) current++;
    else assert(false);
    assert(!lfs_unmount(&fs));
  }
  assert(previous && current);
  disk = committed;
  assert(!lfs_mount(&fs, &config));
}

void sampleRead(bool split, const String& expected) {
  size_t startBytes = liveBytes;
  peakBytes = startBytes;
  auto start = Clock::now();
  for (int i = 0; i < 500; i++) assert(load(split) == expected);
  auto ns = std::chrono::duration_cast<std::chrono::nanoseconds>(Clock::now() - start);
  assert(liveBytes == startBytes);
  std::cout << "load_ns=" << ns.count() / 500 << " heap_B=" << peakBytes - startBytes << std::endl;
}

void fullDisk(Group group, bool split) {
  String before = join(group);
  String large(4080, 'x');
  {
    File fill("/fill", "w");
    assert(fill);
    while (fill.write((const uint8_t*)large.data(), large.size()) == large.size())
      assert(!lfs_file_sync(&fs, &fill.file));
  }
  if (lfs_fs_size(&fs) < (int)config.block_count) {
    File last("/last", "w");
    assert(last && last.write((const uint8_t*)large.data(), 1024) == 1024);
  }
  assert(lfs_fs_size(&fs) == (int)config.block_count);
  group.front().revision++;
  group.front().data = R"({"type":1,"addr":"l)" + String(1024,'a') + R"(","param":"{}"})";
  assert(!save(group, 5, split));
  assert(!lfs_unmount(&fs));
  assert(!lfs_mount(&fs, &config));
  assert(load(split) == before);
  std::cout << "full disk OK" << std::endl;
}

void benchmarkRules(bool split, size_t count) {
  resetDisk();
  Group group;
  for (auto& row : rows) group.push_back({unsigned(group.size()), 1, row});
  assert(count >= 2 && count <= group.size());
  group.resize(count);
  std::cout << (split ? "parts" : "group") << " rules=" << group.size() << std::endl;
  String before;
  for (unsigned generation : {1, 2, 3, 4}) {
    if (generation == 2) {
      group[0].revision++;
      auto pos = group[0].data.find("lanalog-34");
      assert(pos != String::npos);
      group[0].data.replace(pos, 10, "lanalog-32");
    }
    if (generation == 3) std::swap(group.front(), group.back());
    if (generation == 4) group.pop_back();
    String after = join(group);
    beginSample();
    assert(save(group, generation, split));
    report("generation-" + to_string(generation));
    assert(load(split) == after);
    checkCuts(before, after, split);
    if (generation == 1) sampleRead(split, after);
    beginSample();
    assert(save(group, generation, split) && cuts.empty() && !appBytes);
    if (generation == 1) report("repeat");
    if (split && generation > 1) {
      assert(!lfs_unmount(&fs));
      auto committed = disk;
      assert(!lfs_mount(&fs, &config));
      FileFS.remove("/config/" + indexName(generation) + ".json");
      assert(!lfs_unmount(&fs));
      assert(!lfs_mount(&fs, &config));
      assert(load(split) == before);
      assert(!lfs_unmount(&fs));
      disk = committed;
      assert(!lfs_mount(&fs, &config));
    }
    before = after;
  }
  // Export the current group as the old JSON array, then restore it to a clean disk.
  String exported = load(split);
  assert(exported == join(group));
  fullDisk(group, split);
  assert(!lfs_unmount(&fs));
  resetDisk();
  assert(ReSender().saveRules(exported));
  assert(load(false) == before);
  assert(!lfs_unmount(&fs));
}

const String pagePath = "/pages/rewriter-0.json";
enum Comparison { Disabled, Compare, ReadFault, NoScratch };

bool matchesPage(const String& data, Comparison mode) {
  if (mode == Disabled || mode == NoScratch) return false;
  File f(pagePath, "r");
  if (!f || f.size() != data.size()) return false;
  char buffer[128];
  for (size_t i = 0; i < data.size(); i += sizeof(buffer)) {
    auto n = std::min(sizeof(buffer), data.size() - i);
    if ((mode == ReadFault && i > 0) || f.readBytes(buffer, n) != n ||
        memcmp(buffer, data.data() + i, n)) return false;
  }
  return true;
}

bool render(const String& data, Comparison mode) {
  if (matchesPage(data, mode)) return false;
  File f(pagePath, "w");
  assert(f && f.write((const uint8_t*)data.data(), data.size()) == data.size());
  return true;
}

void benchmarkPage() {
  resetDisk();
  assert(!lfs_mkdir(&fs, "/pages"));
  auto run = [](const String& name, const String& data, Comparison mode, bool rewrite = true) {
    beginSample();
    assert(render(data, mode) == rewrite);
    assert(readFile(pagePath) == data);
    assert(rewrite == !cuts.empty());
    report(name);
  };
  run("first", page, Disabled);
  run("normal", page, Disabled);
  run("same", page, Compare, false);
  String other = page;
  other.replace(page.find("params"), 6, "config");
  run("template", other, Compare);
  other.replace(other.find("/rewriter-0"), 11, "/rewriter-1");
  run("config", other, Compare);
  FileFS.remove(pagePath);
  run("deleted", page, Compare);
  render(String(page.size(), 'x'), Disabled);
  run("corrupt", page, Compare);
  run("read_fault", page, ReadFault);
  run("no_scratch", page, NoScratch);
  // Exclude copying the entire RAM disk from timing samples.
  capture = false;
  for (auto mode : {Disabled, Compare}) {
    auto start = Clock::now();
    for (int i = 0; i < 200; i++) render(page, mode);
    auto ns = std::chrono::duration_cast<std::chrono::nanoseconds>(Clock::now() - start);
    assert(readFile(pagePath) == page);
    std::cout << "page mode=" << mode << " ns=" << ns.count() / 200 << std::endl;
  }
  assert(!lfs_unmount(&fs));
}

int main() {
  configure();
  program = config.prog;
  eraseBlock = config.erase;
  config.prog = [](const lfs_config* c, uint32_t b, uint32_t off, const void* src, uint32_t n) {
    programs++;
    bytes += n;
    if (b == pairBlocks[0] || b == pairBlocks[1]) directoryBytes += n;
    return program(c,b,off,src,n);
  };
  config.erase = [](const lfs_config* c, uint32_t b) {
    erases++;
    return eraseBlock(c,b);
  };
  for (size_t count : {size_t(2), rows.size()}) {
    benchmarkRules(false, count);
    benchmarkRules(true, count);
  }
  benchmarkPage();
}
