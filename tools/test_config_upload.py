"""Проверка замены рабочего файла через /edit без подключения к плате."""
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory

web = (Path(__file__).resolve().parents[1] / 'src/base/web_server.h').read_text()
handler = web[web.index('void handleFileUpload()'):web.index('void handleFileDelete()')]
host = r'''
#include <string>
#include <map>
#include <cassert>
#define elif else if
struct String: std::string {
  using std::string::string;
  String(const std::string &s):std::string(s){}
  bool startsWith(const char *s) const {return !find(s);}
};
enum Stage {UPLOAD_FILE_START,UPLOAD_FILE_WRITE,UPLOAD_FILE_END,UPLOAD_FILE_ABORTED};
struct HTTPUpload {
  Stage status;
  String filename="/config/rewriter-0.json";
  const char *buf="new";
  size_t currentSize=3, totalSize=3;
} msg;
struct Server {
  String uri(){return "/edit";}
  HTTPUpload &upload(){return msg;}
} server;
std::map<String,String> files;
bool shortWrite,failOpen,failRename,uploadFailed=true;
struct File {
  String path;
  operator bool() const { return path.length(); }
  size_t write(const char *s,size_t n) {
    if(shortWrite) --n;
    files[path].append(s,n);
    return n;
  }
  void close(){path.clear();}
  size_t size(){return files.at(path).size();}
} fsUploadFile;
struct FS {
  File open(String path,String mode){
    if(failOpen) return {};
    if(mode=="w") files[path]="";
    return {path};
  }
  void remove(String path){ files.erase(path); }
  bool rename(String from,String to){
    if(failRename) return false;
    files[to]=files.at(from);
    remove(from);
    return true;
  }
} FileFS;
'''
test = r'''
void stage(Stage s){msg.status=s;handleFileUpload();}
void check(const char *path){
  files.clear();
  msg.filename=path;
  files[msg.filename]="old";
  for(int n=0;n<6;n++){
    failOpen=n==0;
    shortWrite=n==1;
    failRename=n==2;
    msg.totalSize=n==3?4:3;
    stage(UPLOAD_FILE_START);
    stage(UPLOAD_FILE_WRITE);
    assert(files.at(msg.filename)=="old");
    stage(n==4?UPLOAD_FILE_ABORTED:UPLOAD_FILE_END);
    assert(uploadFailed==(n!=5));
    assert(files.size()==1 && files.at(msg.filename)==(n==5?"new":"old"));
  }
}
int main(){
  check("/config/rewriter-0.json");
  check("/screen/index.json");
  check("/screen/index.json.bak");
}
'''
with TemporaryDirectory() as tmp:
    subprocess.run(['g++','-std=c++11','-x','c++','-','-o','upload'],cwd=tmp,
                   text=True,input=host+handler+test,check=True)
    subprocess.run(['./upload'],cwd=tmp,check=True)
print('Проверены пять отказов и успешная замена файла.')
