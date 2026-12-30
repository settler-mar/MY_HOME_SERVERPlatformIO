"""Compare original and candidate HTTP file type handlers with SDK endsWith semantics."""
from pathlib import Path
from subprocess import run
from tempfile import TemporaryDirectory
import sys

root = Path(__file__).resolve().parents[1]
source = Path(sys.argv[1]) if len(sys.argv) > 1 else root / 'src/base/web_server.h'
candidate = source.read_text()
# Contract reference: exact 57 MIME, static and cache conditions.
old = r'''
String oldType(String filename)
{
  if (server.hasArg("download"))
    return "application/octet-stream";
  elif (filename.endsWith(".htm")) return "text/html; charset=utf-8";
  elif (filename.endsWith(".html")) return "text/html; charset=utf-8";
  elif (filename.endsWith(".css")) return "text/css; charset=utf-8";
  elif (filename.endsWith(".js")) return "application/javascript; charset=utf-8";
  elif (filename.endsWith(".json")) return "application/json; charset=utf-8";
  elif (filename.endsWith(".png")) return "image/png";
  elif (filename.endsWith(".gif")) return "image/gif";
  elif (filename.endsWith(".jpg")) return "image/jpeg";
  elif (filename.endsWith(".ico")) return "image/x-icon";
  elif (filename.endsWith(".xml")) return "text/xml";
  elif (filename.endsWith(".pdf")) return "application/x-pdf";
  elif (filename.endsWith(".zip")) return "application/x-zip";
  elif (filename.endsWith(".gz")) return "application/x-gzip";
  return "text/plain";
}

boolean oldStatic(String filename)
{
  if (filename.endsWith(".css"))
    return true;
  elif (filename.endsWith(".js")) return true;
  elif (filename.endsWith(".png")) return true;
  elif (filename.endsWith(".gif")) return true;
  elif (filename.endsWith(".jpg")) return true;
  elif (filename.endsWith(".jpeg")) return true;
  elif (filename.endsWith(".ico")) return true;
  elif (filename.endsWith(".html")) return true;
  elif (filename.endsWith(".json")) return true;
  elif (filename.endsWith(".txt")) return true;
  elif (filename.endsWith(".htm")) return true;
  elif (filename.endsWith(".csv")) return true;
  return false;
}

std::string oldCache(const String &path) {
  server.cache.clear();
  // JS/CSS filenames are stable between releases, so revalidate them to avoid
  // keeping an old UI after an OTA update. Images remain safely cacheable.
  bool is_code_bundle = path.endsWith(".js") || path.endsWith(".css");
  bool is_bundle = path.endsWith(".jpg") || path.endsWith(".png") ||
                   path.endsWith(".ico") || path.endsWith(".gif") ||
                   path.startsWith("/tpls/");
  if (is_code_bundle)
    server.sendHeader("Cache-Control", "no-cache");
  else if (is_bundle)
    server.sendHeader("Cache-Control", "public, max-age=3600");

  return server.cache;
}
'''
new=candidate[candidate.index('enum HttpFileFlags'):candidate.index('bool handleFileRead(')]
new+=candidate[candidate.index('boolean isStatic('):candidate.index('void handleNotFound()')]
host=r'''
#include <cassert>
#include <cstring>
#include <string>
#include <vector>
#include <iostream>
using boolean = bool;
#define elif else if
struct String : public std::string {
  using std::string::string;
  String(std::string s) : std::string(std::move(s)) {}
  bool startsWith(const String &other) const {
    if(length()<other.length()) return false;
    return strncmp(c_str(),other.c_str(),other.length())==0;
  }
  bool endsWith(const String &other) const {
    if (length() < other.length() || !c_str() || !other.c_str()) return false;
    return strcmp(c_str()+length()-other.length(),other.c_str())==0;
  }
};
struct {
  bool download = false;
  std::string cache;
  void sendHeader(const char *name,const char *value) {
    assert(strcmp(name,"Cache-Control")==0); cache=value;
  }
  bool hasArg(const char *arg) { assert(strcmp(arg,"download")==0); return download; }
} server;
'''
def cache_code(text, name, prefix):
    start=text.index('  // JS/CSS filenames')
    end=text.index('  // Pre-gzipped sibling', start)
    return 'std::string '+name+'(const String &path) { server.cache.clear(); '+prefix+text[start:end]+'return server.cache; }'
new+=cache_code(candidate, 'newCache', 'const auto *type=httpFileType(path); ')
cases=r'''
int main() {
  unsigned count=0;
  for(std::string ext : {".htm",".html",".css",".js",".json",".png",".gif",".jpg",".ico",".jpeg",".txt",".csv",".xml",".pdf",".zip",".gz",".HTM",".CSS",".ZIP","",".","foo",".tar.gz",".json/abc",".jpeg/","..js"}) {
    for(std::string path : std::vector<std::string>{"","/file","/abc.xyz/file","/file.ext","/tpls/file","/tpls/.abc/file",std::string("a\0tail",6)}) {
      String name(path+ext);
      for(bool download : {false,true}) {
        server.download=download;
        assert(oldType(name)==getContentType(httpFileType(name)));
        assert(oldStatic(name)==isStatic(name));
        assert(oldCache(name)==newCache(name));
        const auto *type = httpFileType(name);
        assert(name.endsWith(".json") == bool(type && (type->flags & HTTP_FILE_JSON)));
        ++count;
      }
    }
  }
  for(std::string name : {std::string("/img.jpg\0tail",13),std::string("/file.js\0",9),std::string("a\0.png",6),std::string("\0",1)}) {
    for(bool download : {false,true}) {
      server.download=download;
      assert(oldType(String(name))==getContentType(httpFileType(String(name))));
      assert(oldStatic(String(name))==isStatic(String(name)));
      assert(oldCache(String(name))==newCache(String(name)));
      ++count;
    }
  }
  for(std::string ext : {".htm",".html",".css",".js",".json",".png",".gif",".jpg",".ico",".jpeg",".txt",".csv",".xml",".pdf",".zip",".gz"}) {
    std::string name = "/tpls/aaa.bbb" + ext;
    for(size_t i=0;i<name.size();++i) {
      std::string marked=name;
      marked[i]='\0';
      String path(marked);
      assert(oldType(path)==getContentType(httpFileType(path)));
      assert(oldStatic(path)==isStatic(path));
      assert(oldCache(path)==newCache(path));
      ++count;
    }
  }
  std::cout<<"PASS "<<count<<" file type and static routing cases\n";
}
'''
with TemporaryDirectory() as folder:
 b=Path(folder)/'test'
 run(['g++','-std=c++11','-Wall','-Wextra','-fsanitize=undefined','-x','c++','-','-o',b],input=host+old+new+cases,text=True,check=True)
 run([b],check=True)
