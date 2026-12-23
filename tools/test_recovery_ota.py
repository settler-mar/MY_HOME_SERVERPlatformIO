"""Local signing and firmware callback tests. Never contacts a device."""
import contextlib
import io
import hashlib
import os
from pathlib import Path
from subprocess import run
from tempfile import TemporaryDirectory
from unittest.mock import patch

import recovery_ota as client

base = Path(__file__).resolve().parents[1] / 'src/base'
profile = 'industrial_panel_eth01'
requests = []


class LocalConnection:
    def __init__(self, *args, **kwargs):
        self.status = 200

    def request(self, method, url, body=None, headers=None):
        assert url == '/recovery'
        requests.append((method, body, headers))

    def getresponse(self):
        return self

    def read(self, limit):
        return f'MY_HOME_RECOVERY:{profile} '.encode() + b'12345678' * 4

    def close(self):
        pass


source = r'''
#include <openssl/evp.h>
#include <openssl/sha.h>
#include <cassert>
#include <map>
#include <string>
#include <cstring>
#include <cstdio>
#define CONFIG_FILE "industrial_panel_eth01"
struct String : std::string {
  using std::string::string;
  String() = default;
  String(const std::string& s):std::string(s){}
  long toInt() const {return atol(c_str());}
};
using mbedtls_pk_context = EVP_PKEY*;
#define MBEDTLS_MD_SHA256 1
void mbedtls_pk_init(EVP_PKEY** p) {*p=nullptr;}
void mbedtls_pk_free(EVP_PKEY** p) {EVP_PKEY_free(*p);}
int mbedtls_pk_parse_public_key(EVP_PKEY** p,const unsigned char* k,size_t n) {
  return d2i_PUBKEY(p,&k,n) ? 0 : -1;
}
int mbedtls_sha256(const unsigned char* p,size_t n,unsigned char* out,int) {
  return SHA256(p,n,out) ? 0 : -1;
}
int mbedtls_pk_verify(EVP_PKEY** p,int,const unsigned char* h,size_t n,unsigned char* sig,size_t len) {
  auto c=EVP_PKEY_CTX_new(*p,nullptr);
  assert(EVP_PKEY_verify_init(c)>0 && EVP_PKEY_CTX_set_signature_md(c,EVP_sha256())>0);
  int ok=EVP_PKEY_verify(c,sig,len,h,n);
  EVP_PKEY_CTX_free(c);
  return ok==1 ? 0 : -1;
}
enum {RAW_START, RAW_WRITE, RAW_ABORTED, RAW_END, HTTP_GET, HTTP_POST, U_FLASH};
struct HTTPRaw {int status; unsigned char* buf; size_t currentSize;} data;
bool stopped, restarted;
uint32_t now;
uint32_t millis(){return now;}
uint32_t esp_random(){return 0x12345678;}
void supervisorFeedTask(){}
void delay(int){}
struct {void restart(){restarted=true;}} ESP;
struct {
  std::map<std::string,String> headers;
  void (*post)();
  void sendHeader(const char*,const char*){}
  void send(int,const char*,String){}
  void collectHeaders(const char**,int){}
  void on(const char*,int method,void (*fn)(),void (*)()=nullptr){if(method==HTTP_POST)post=fn;}
  String header(const char* k){return headers[k];}
  bool hasRaw(){return true;}
  HTTPRaw& raw(){return data;}
  auto& client(){return *this;}
  void stop(){stopped=true;}
} server;
struct {
  int starts=0;
  bool active=false;
  size_t expected;
  std::string body,digest;
  bool begin(long n,int type){
    assert(!active && type==U_FLASH); starts++; expected=n;body.clear();active=true;return true;
  }
  bool setSHA256(const char* s){digest=s;return true;}
  size_t write(unsigned char* p,size_t n){assert(active);body.append((char*)p,n);return n;}
  void abort(){active=false;}
  bool end(){
    active=false;
    unsigned char h[32]; char text[65];
    SHA256((const unsigned char*)body.data(),body.size(),h);
    for(int i=0;i<32;++i) snprintf(text+i*2,3,"%02x",h[i]);
    return body.size()==expected && digest==text;
  }
} Update;
#include "recovery_ota.h"
int main(int argc, char** argv){
  assert(argc==4);
  recoveryOtaInit();
  server.headers["Content-Type"]="application/octet-stream";
  server.headers["X-SHA256"]=argv[1];
  server.headers["Content-Length"]=argv[2];
  server.headers["X-Auth"]=argv[3];
  auto event=[](int status){data.status=status;recoveryReceive();};
  event(RAW_START);
  assert(stopped && !Update.starts);
  recoveryChallenge(); now=30000; event(RAW_START); assert(!Update.starts);
  recoveryChallenge(); server.headers["X-Auth"][0]='z'; event(RAW_START); assert(!Update.starts);
  server.headers["X-Auth"]=argv[3]; event(RAW_START); assert(!Update.starts);
  recoveryChallenge(); server.headers["X-SHA256"][0]^=1; event(RAW_START); assert(!Update.starts);
  server.headers["X-SHA256"]=argv[1];
  recoveryChallenge(); event(RAW_START); assert(Update.active);
  event(RAW_ABORTED); assert(!Update.active && !recoveryAccepted);
  recoveryChallenge(); event(RAW_START); now+=120000; event(RAW_WRITE);
  assert(!Update.active && !recoveryAccepted);
  unsigned char buf[413];
  for (bool corrupt:{true,false}) {
    stopped=false; recoveryChallenge(); event(RAW_START); assert(Update.active && !stopped);
    FILE* file=fopen("firmware.bin","rb");assert(file);data.buf=buf;
    while((data.currentSize=fread(buf,1,sizeof(buf),file))) {
      if(corrupt)buf[0]^=1;
      event(RAW_WRITE);
    }
    fclose(file); event(RAW_END);assert(recoveryAccepted==!corrupt);
    server.post();assert(restarted==!corrupt);
  }
}
'''

with TemporaryDirectory() as folder, patch.dict(os.environ, {'MY_HOME_RECOVERY_DIR': folder}), \
        patch.object(client, 'ROOT', Path(folder)), patch.object(client.http.client, 'HTTPConnection', LocalConnection):
    tmp = Path(folder)
    header = tmp / 'recovery_key.h'
    client.prepare(profile, header)
    initial = header.read_bytes()
    client.prepare(profile, header)
    assert header.read_bytes() == initial and client.key_path(profile).stat().st_mode & 0o777 == 0o600
    public = client.openssl('pkey', '-in', client.key_path(profile), '-pubout', '-outform', 'DER')
    image = b'\xe9' + bytes(5000) + public + b'MY_HOME_RECOVERY:' + profile.encode()
    path = tmp / '.pio/build' / profile / 'firmware.bin'
    path.parent.mkdir(parents=True)
    path.write_bytes(image)
    for invalid in (b'bad', image.replace(profile.encode(),b'other'), image.replace(public,b'')):
        path.write_bytes(invalid)
        try:
            client.send(profile, '192.168.0.1')
        except ValueError:
            pass
        else:
            raise AssertionError('Unexpected image accepted')
    assert not requests
    path.write_bytes(image)
    with contextlib.redirect_stdout(io.StringIO()):
        client.send(profile, '192.168.0.1')
    assert [r[0] for r in requests] == ['GET', 'POST']
    _, body, headers = requests[-1]
    assert image == body and hashlib.sha256(image).hexdigest() == headers['X-SHA256']
    (tmp/'firmware.bin').write_bytes(body)
    (tmp/'mbedtls').mkdir()
    for name in ('Update.h','esp_random.h','mbedtls/pk.h','mbedtls/sha256.h'):
        (tmp/name).touch()
    run(['g++','-std=c++17','-I',tmp,'-iquote',base,'-include','openssl/x509.h',
         '-x','c++','-','-lcrypto','-o',tmp/'test'],input=source,text=True,check=True)
    run([tmp/'test',headers['X-SHA256'],headers['Content-Length'],headers['X-Auth']],cwd=tmp,check=True)
print('PASS: local model only. No network requests or device writes.')
