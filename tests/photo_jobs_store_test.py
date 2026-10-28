"""Compile actual SD job store against a filesystem with power-cut fault injection."""
from pathlib import Path
import os, subprocess
r=Path(__file__).resolve().parents[1]
c=r/'.cache/job-store-test';c.mkdir(parents=True,exist_ok=True)
(c/'SD.h').write_text(r'''
#pragma once
#include <map>
#include <vector>
#include <string>
#include <memory>
#include <algorithm>
#include <cstring>
struct String:std::string {
 using std::string::string;String(const std::string& s):std::string(s){}
 size_t length()const{return size();}bool startsWith(const char* p)const{return rfind(p,0)==0;}
 bool endsWith(const char* p)const{std::string t(p);return size()>=t.size()&&compare(size()-t.size(),t.size(),t)==0;}
 String substring(size_t a)const{return substr(a);} String substring(size_t a,size_t b)const{return substr(a,b-a);}int compareTo(const String& s)const{return compare(s);}
};
struct Cut{};inline int cutAt=0,operations=0;
inline void mutation(){if(++operations==cutAt)throw Cut{};}
struct Node{std::vector<uint8_t> bytes;};
inline std::map<String,std::shared_ptr<Node>> disk;
inline unsigned fileReads=0,missingReads=0;
constexpr int FILE_READ=0,FILE_WRITE=1;
struct File {
 std::shared_ptr<Node> node;String path;size_t position=0,index=0;bool directory=false;std::vector<String> entries;
 explicit operator bool()const{return node||directory;}bool isDirectory()const{return directory;}
 size_t size()const{return node?node->bytes.size():0;}String name()const{return path;}
 int read(uint8_t* out,size_t n){n=std::min(n,size()-position);memcpy(out,node->bytes.data()+position,n);position+=n;return n;}
 size_t write(const uint8_t* in,size_t n){node->bytes.insert(node->bytes.end(),in,in+n);mutation();return n;}
 void close(){node.reset();directory=false;}
 File openNextFile(){while(index<entries.size()){String p=entries[index++];auto it=disk.find(p);if(it!=disk.end())return {it->second,p};}return {};}
};
struct SDClass {
 File open(const String& p,int mode=FILE_READ){
  if(p=="/DCIM"){File f;f.directory=true;for(auto& pair:disk)f.entries.push_back(pair.first);return f;}
  if(mode==FILE_READ){++fileReads;if(!disk.count(p))++missingReads;}
  if(mode==FILE_WRITE){disk[p]=std::make_shared<Node>();mutation();}
  auto it=disk.find(p);return it==disk.end()?File():File{it->second,p};
 }
 bool exists(const String& p){return disk.count(p);}
 bool remove(const String& p){bool existed=disk.erase(p);if(existed)mutation();return existed;}
 bool rename(const String& from,const String& to){if(!exists(from)||exists(to))return false;disk[to]=disk[from];disk.erase(from);mutation();return true;}
} inline SD;
''',encoding='utf8')
source=r'''
#include "PhotoJobs.h"
#include <cassert>
#include <cstdio>
using namespace pocket;
void recover(PhotoJobs& j){uint8_t scratch[8192];j.beginRecovery();unsigned steps=0;while(j.scanning()){j.recoveryStep(scratch,sizeof(scratch));assert(++steps<10000);}}
unsigned recount(PhotoJobs& j){recover(j);auto opens=fileReads;unsigned n=j.count();assert(fileReads==opens);return n;}
bool recoverOriginal(PhotoJobs& j,uint8_t*,size_t){recover(j);return true;}
int main(){
 PhotoJobs jobs;PhotoJob original;original.sourceBytes=2572415;original.sourceCRC=987;original.style=18;original.mask=2;
 const String base="/DCIM/IMG_000001";
 // Legacy photos have no job records: missing loads must not call File.open or log errors.
 PhotoJob missing;assert(!jobs.load(base,missing));assert(missingReads==0);
 for(int i=0;i<100;++i){char path[64];snprintf(path,sizeof(path),"/DCIM/LEGACY_%06d_ORIG.jpg",i);disk[path]=std::make_shared<Node>();}
 fileReads=missingReads=0;assert(recount(jobs)==0);assert(fileReads==0&&missingReads==0);disk.clear();
 // A recovering record is enumerated once even when only .part/.bak survived.
 for(const char* suffix:{".fxjob.part",".fxjob.bak"}){
  auto j=original;assert(jobs.store(base,j));assert(SD.rename(base+".fxjob",base+suffix));
  disk[base+"_ORIG.jpg"]=std::make_shared<Node>();assert(recount(jobs)==1);
  String next;PhotoJob recovered;assert(jobs.next(next,recovered)&&next==base);
  disk.clear();
 }
 // Malformed primary is still one logical job through its valid backup.
 auto j=original;assert(jobs.store(base,j));disk[base+"_ORIG.jpg"]=std::make_shared<Node>();
 disk[base+".fxjob.bak"]=std::make_shared<Node>(*disk[base+".fxjob"]);disk[base+".fxjob"]->bytes[0]^=1;
 assert(recount(jobs)==1);disk.clear();
 for(int cut=1;cut<=10;++cut){
  disk.clear();operations=cutAt=0;auto first=original;assert(jobs.store(base,first));
  auto done=first;done.state=JobState::Done;done.fxBytes=54321;done.fxCRC=123;
  operations=0;cutAt=cut;try{jobs.store(base,done);}catch(Cut&){}
  cutAt=0;PhotoJob recovered;assert(jobs.load(base,recovered));
  assert(recovered.style==18&&recovered.mask==2&&recovered.sourceBytes==2572415);
  recovered.state=JobState::Done;recovered.fxBytes=54321;recovered.fxCRC=123;assert(jobs.store(base,recovered));
  PhotoJob final;assert(jobs.load(base,final)&&final.state==JobState::Done);
 }
 // Corrupted primary recovers its CRC-validated backup, never a partial newer record.
 disk.clear();auto first=original;assert(jobs.store(base,first));
 disk[base+".fxjob.bak"]=std::make_shared<Node>(*disk[base+".fxjob"]);
 disk[base+".fxjob"]->bytes[20]^=1;
 PhotoJob recovered;assert(jobs.load(base,recovered));assert(jobs.store(base,recovered));
 disk.clear();
 // Power cut before original rename: only CRC-verified complete parts may become visible.
 std::vector<uint8_t> photo(10001,42);auto pending=original;pending.sourceBytes=photo.size();pending.sourceCRC=crc32(photo.data(),photo.size());
 assert(jobs.store(base,pending));disk[base+"_ORIG.jpg.part"]=std::make_shared<Node>(Node{photo});
 uint8_t scratch[8192];assert(recoverOriginal(jobs,scratch,sizeof(scratch)));
 assert(SD.exists(base+"_ORIG.jpg")&&!SD.exists(base+"_ORIG.jpg.part")&&recount(jobs)==1);
 // The other side of that cut already has final original and is enumerated exactly once.
 assert(recoverOriginal(jobs,scratch,sizeof(scratch))&&recount(jobs)==1);
 SD.remove(base+"_ORIG.jpg");photo[42]^=1;disk[base+"_ORIG.jpg.part"]=std::make_shared<Node>(Node{photo});
 assert(recoverOriginal(jobs,scratch,sizeof(scratch))&&!SD.exists(base+"_ORIG.jpg"));
 disk.clear();
 for(int i=0;i<32;++i){char path[64];snprintf(path,sizeof(path),"/DCIM/IMG_%06d",i);String name=path;
  disk[name+"_ORIG.jpg"]=std::make_shared<Node>();auto j=original;assert(jobs.store(name,j));}
 assert(recount(jobs)==32);String next;PhotoJob job;assert(jobs.next(next,job)&&next=="/DCIM/IMG_000000");
 job.state=JobState::Failed;assert(jobs.store(next,job));String other;assert(jobs.next(other,job)&&other=="/DCIM/IMG_000001");
 assert(jobs.retryFailed());next="";assert(jobs.next(next,job)&&next=="/DCIM/IMG_000000");
 puts("PASS: job store survives commit cuts/recovery, scans 100 legacy photos without job opens, deduplicates recovery records and retries bounded queue");
}
'''
cpp=c/'test.cpp';cpp.write_text(source,encoding='utf8');exe=c/'test.exe'
env=os.environ.copy();env['ZIG_GLOBAL_CACHE_DIR']=str(r/'.cache/zig-host')
subprocess.run([str(r/'.tools/ziglang/zig.exe'),'c++','-w','-std=c++17','-I'+str(c),'-I'+str(r/'shared'),'-I'+str(r/'firmware/adv'),str(cpp),'-o',str(exe)],env=env,check=True)
subprocess.run([str(exe)],check=True)
