// Host tests for the actual firmware resource handler with a fake HTTP server and FS.
#include <algorithm>
#include <cassert>
#include <cstdint>
#include <cstring>
#include <iostream>
#include <map>
#include <set>
#include <string>
#include <utility>
#include <vector>

struct String : std::string {
  using std::string::string;
  String() = default;
  String(const std::string &str) : std::string(str) {}
  explicit String(size_t value) : std::string(std::to_string(value)) {}
  bool startsWith(const char *s) const { return compare(0, strlen(s), s) == 0; }
  bool startsWith(const String &s) const { return startsWith(s.c_str()); }
  bool endsWith(const char *s) const { return size() >= strlen(s) && compare(size() - strlen(s), strlen(s), s) == 0; }
  int indexOf(const char *s) const { return (int)find(s); }
  int indexOf(char c) const { return (int)find(c); }
  int lastIndexOf(char c) const { return (int)rfind(c); }
  String substring(size_t start) const { return substr(start); }
  String substring(size_t start, size_t end) const { return substr(start, end-start); }
};

struct FSInfo { size_t totalBytes, usedBytes, blockSize; };
struct File {
  std::string *data = nullptr;
  size_t pos = 0;
  operator bool() const { return data != nullptr; }
  size_t size() { return data->size(); }
  bool isDirectory() { return false; }
  size_t read(uint8_t *dst, size_t n) {
    n = std::min(n, data->size()-pos);
    memcpy(dst, data->data()+pos, n); pos += n;
    return n;
  }
  size_t write(const uint8_t *src, size_t n);
  size_t write(uint8_t c) { return write(&c, 1); }
  void close() { data = nullptr; }
};

struct FakeFS {
  std::map<std::string,std::string> files;
  std::set<std::string> dirs;
  size_t freeBytes = 1024*1024;
  bool renameFail = false, shortWrite = false;
  bool exists(const String &path) { return files.count(path) || dirs.count(path); }
  File open(const String &path, const char *mode) {
    if (!strcmp(mode,"w")) return File{&files[path].assign(""), 0};
    auto it = files.find(path);
    return it == files.end() ? File{} : File{&it->second, 0};
  }
  bool remove(const String &path) { return files.erase(path); }
  bool rename(const String &src, const String &dst) {
    if (renameFail || !files.count(src)) return false;
    files[dst] = files[src]; files.erase(src); return true;
  }
  bool mkdir(const String &dir) { return dirs.insert(dir).second; }
  bool info(FSInfo &info) { info = {1024*1024,1024*1024-freeBytes,4096}; return true; }
} FileFS;
size_t File::write(const uint8_t *src, size_t n) {
  if (FileFS.shortWrite && n) n--;
  data->append(reinterpret_cast<const char *>(src), n);
  return n;
}

enum UploadStatus { UPLOAD_FILE_START, UPLOAD_FILE_WRITE, UPLOAD_FILE_END, UPLOAD_FILE_ABORTED };
struct HTTPUpload {
  UploadStatus status;
  String name = "file";
  size_t currentSize = 0, totalSize = 0;
  uint8_t buf[4096];
};

struct FakeServer {
  std::map<String,String> argsMap;
  HTTPUpload request;
  int code;
  String body;
  size_t args() { return argsMap.size(); }
  String arg(const char *key) { auto it = argsMap.find(key); return it == argsMap.end() ? String() : it->second; }
  HTTPUpload &upload() { return request; }
  void sendHeader(const char *,const char *) {}
  void send(int status,const char *,const String &text) { code = status; body = text; }
} server;

#define VERSION "test-fw"
#define MY_HOME_RESOURCE_PROFILE "test-profile"
#define ESP_auth_def
// These macros exist in the actual project. Test for accidental collisions.
#define entry dir
bool authorized = true;
bool is_authentified() { return authorized; }
String getChipId() { return "12345"; }
void yield() {}
#include "../src/base/resource_update.h"

static String hash(const String &data) {
  br_sha256_context ctx;
  uint8_t digest[32];
  char hex[65];
  br_sha256_init(&ctx);
  br_sha256_update(&ctx, data.data(), data.size());
  br_sha256_out(&ctx, digest);
  for (int i = 0; i < 32; ++i) snprintf(hex + i*2, 3, "%02x", digest[i]);
  return hex;
}

static void args(const String &path, const String &category, const String &data) {
  server.argsMap = {{"schema_version","1"},{"profile",MY_HOME_RESOURCE_PROFILE},{"firmware_version",VERSION},
    {"path",path},{"category",category},{"size",String(data.size())},{"sha256",hash(data)}};
}
static void start() { server.request = HTTPUpload{}; server.request.status=UPLOAD_FILE_START; resourceUpload(); }
static void write(const String &bytes) {
  server.request.status=UPLOAD_FILE_WRITE;
  server.request.currentSize=bytes.size(); server.request.totalSize+=bytes.size();
  memcpy(server.request.buf, bytes.data(), bytes.size()); resourceUpload();
}
static void end() { server.request.status=UPLOAD_FILE_END; resourceUpload(); }
static void finish() { resourceUploadFinish(); }
static void post(const String &data) { start(); write(data); end(); finish(); }
static void abortUpload() { server.request.status=UPLOAD_FILE_ABORTED; resourceUpload(); }

int main() {
  // Path validation separates static pages from generated forms and user data.
  for (const char *path : {"/config/wifi.json", "/screen/index.json", "/logs/a", "/backup/a", "/pages/main.json",
      "/pages_base/../config/x.json", "/pages_base//x.json", "/pages_base/./x.json", "/pages_base/rw/.x.json",
      "/pages_base/abc\\bad.json", "/.my-home-resource.tmp"}) {
    assert(!resourcePath(path,"template")); assert(!resourcePath(path,"static"));
  }
  assert(resourcePath("/pages/login.json","static"));
  assert(resourcePath("/new.chunk.js.gz","static"));
  assert(resourcePath("/tpls/new.js.gz","static"));
  assert(resourcePath("/img/new.png","static"));
  assert(!resourcePath("/img/nested/new.png","static"));
  assert(!resourcePath("/tpls/.new.js.gz","static"));
  assert(!resourcePath("/pages/login.json","template"));
  assert(resourcePath("/pages_base/rw/data.json","template"));

  const String path = "/main.js.gz", old="previous", data="replacement";
  FileFS.files[path] = old;
  args(path,"static",data);
  resourcePlan(); assert(server.code==200 && server.body.find("\"changed\":true")!=String::npos);
  assert(FileFS.files.size()==1);
  post(data); assert(server.code==200 && FileFS.files[path]==data && !FileFS.exists(resourceTemp));
  resourcePlan(); assert(server.body.find("\"changed\":false")!=String::npos && server.body.find("\"required_bytes\":0")!=String::npos);
  post(data); assert(server.code==200 && server.body.find("\"applied\":false")!=String::npos);

  // Identity and authorization checks must precede writes.
  args(path,"static",old); server.argsMap["profile"]="wrong"; post(old); assert(server.code==409 && FileFS.files[path]==data);
  args(path,"static",old); server.argsMap["firmware_version"]="wrong"; post(old); assert(server.code==409 && FileFS.files[path]==data);
  args(path,"static",old); authorized=false; post(old); assert(server.code==401 && FileFS.files[path]==data); authorized=true;
  start(); write(old); end(); authorized=false; finish();
  assert(server.code==401 && !FileFS.exists(resourceTemp) && FileFS.files[path]==data); authorized=true;
  // Insufficient space, short write, incorrect size or hash leave the original intact.
  FileFS.freeBytes=4096; resourcePlan(); assert(server.body.find("\"can_fit\":false")!=String::npos);
  post(old); assert(server.code==507 && FileFS.files[path]==data); FileFS.freeBytes=1024*1024;
  FileFS.shortWrite=true; post(old); assert(server.code==507 && FileFS.files[path]==data); FileFS.shortWrite=false;
  post("x"); assert(server.code==422 && FileFS.files[path]==data);
  post("12345678"); assert(server.code==422 && FileFS.files[path]==data);
  start(); write(old); end(); start(); write(old); end(); finish(); assert(server.code==400 && FileFS.files[path]==data);
  start(); write("pre"); abortUpload(); assert(!FileFS.exists(resourceTemp) && FileFS.files[path]==data);
  start(); write("pre"); resourceRecover(); assert(!FileFS.exists(resourceTemp) && FileFS.files[path]==data);
  FileFS.renameFail=true; post(old); assert(server.code==500 && FileFS.files[path]==data); FileFS.renameFail=false;

  // A known plain static path cannot override a legacy gzip sibling.
  FileFS.files["/pages/login.json.gz"]="legacy";
  args("/pages/login.json","static",data); resourcePlan(); assert(server.code==409);
  // Templates are staged atomically. Boot cleanup does not delete the pending flag.
  const String tpl="/pages_base/rw/data.json";
  args(tpl,"template",data); post(data); assert(server.code==200 && resourcePagesPending() && FileFS.files[tpl]==data);
  resourceRecover(); assert(resourcePagesPending());
  server.argsMap = {{"schema_version","1"},{"profile",MY_HOME_RESOURCE_PROFILE},{"firmware_version",VERSION}};
  resourceFormsVerified(); assert(server.code==409 && resourcePagesPending());
  resourceFormsBooted(); assert(resourcePagesPending() && resourceTemplatesBooted);
  resourceFormsVerified(); assert(server.code==200 && !resourcePagesPending());
  std::cout << "resource firmware handler tests: PASS\n";
}
