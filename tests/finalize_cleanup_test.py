"""Execute completion ordering and incremental old-original cleanup with SD faults."""
from pathlib import Path
import ast,os,subprocess
r=Path(__file__).resolve().parents[1];c=r/'.cache/finalize-cleanup';c.mkdir(parents=True,exist_ok=True)
tree=ast.parse((r/'tests/photo_jobs_store_test.py').read_text())
fixture=next(n.value.args[0].value for n in tree.body if isinstance(n,ast.Expr) and isinstance(n.value,ast.Call) and isinstance(n.value.func,ast.Attribute) and n.value.func.attr=='write_text')
fixture=fixture.replace('inline unsigned fileReads','inline String failRemove;inline unsigned fileReads').replace('bool remove(const String& p){','bool remove(const String& p){if(p==failRemove)return false;')
(c/'SD.h').write_text(fixture)
code=(r/'firmware/adv/BackgroundJobs.h').read_text();finalize=code[code.index('File fxRecoveryFile;'):code.index('bool finishBackground()')]
(c/'test.cpp').write_text(r'''
#include "OriginalCleanup.h"
#include <cassert>
#include <cstdio>
using namespace pocket;
PhotoJobs photoJobs;PhotoJob backgroundJob;String backgroundBase="/DCIM/IMG_000001";
bool backgroundHeld=false,metadataFailure=false;
void message(const String&,bool=false){}
void galleryReplace(const String&,const String&){}
bool saveRecipe(const String& base,const PhotoJob&){if(metadataFailure)return false;File f=SD.open(base+".json",FILE_WRITE);uint8_t b=42;bool ok=f&&f.write(&b,1)==1;f.close();return ok;}
'''+finalize+r'''
void seed(){
 disk.clear();cutAt=operations=0;failRemove="";metadataFailure=backgroundHeld=false;photoJobs=PhotoJobs{};
 backgroundJob=PhotoJob{};backgroundJob.sourceBytes=111;std::vector<uint8_t> fx(17003,42);backgroundJob.fxBytes=fx.size();backgroundJob.fxCRC=crc32(fx.data(),fx.size());
 disk[backgroundBase+"_ORIG.jpg"]=std::make_shared<Node>(Node{std::vector<uint8_t>(111,3)});
 disk[backgroundBase+"_FX.jpg"]=std::make_shared<Node>(Node{fx});assert(photoJobs.store(backgroundBase,backgroundJob));finalizeStage=1;
}
void drain(){for(unsigned n=0;finalizeStage;++n){assert(n<10);finalizeTick();}}
int main(){
 for(int cut=1;cut<40;++cut){seed();operations=0;cutAt=cut;try{drain();}catch(Cut&){}cutAt=0;
  PhotoJob recovered;assert(photoJobs.load(backgroundBase,recovered));
  if(!SD.exists(backgroundBase+"_ORIG.jpg")){assert(recovered.state==JobState::Done&&SD.exists(backgroundBase+".json"));}
  backgroundJob=recovered;finalizeStage=1;drain();assert(!SD.exists(backgroundBase+"_ORIG.jpg")&&SD.exists(backgroundBase+"_FX.jpg"));
 }
 seed();metadataFailure=true;drain();assert(backgroundHeld&&SD.exists(backgroundBase+"_ORIG.jpg"));
 seed();failRemove=backgroundBase+"_ORIG.jpg";drain();PhotoJob done;assert(photoJobs.load(backgroundBase,done)&&done.state==JobState::Done&&done.retention==1&&photoJobs.count()==0);
 seed();backgroundJob.version=1;backgroundJob.retention=0;drain();assert(SD.exists(backgroundBase+"_ORIG.jpg"));
 // Old originals require verified completion, an explicit confirmation, and a fresh CRC check.
 OriginalCleanup cleanup;uint8_t scratch[8192];cleanup.begin();unsigned steps=0;
 while(cleanup.state!=OriginalCleanup::Confirm){cleanup.step(photoJobs,scratch,sizeof(scratch));assert(++steps<100);}
 assert(cleanup.count()==1&&cleanup.reclaim==111&&SD.exists(backgroundBase+"_ORIG.jpg"));
 disk[backgroundBase+"_FX.jpg"]->bytes[42]^=1;cleanup.confirm();
 while(cleanup.active()){cleanup.step(photoJobs,scratch,sizeof(scratch));assert(++steps<200);}
 assert(cleanup.cleaned==0&&cleanup.skipped==1&&SD.exists(backgroundBase+"_ORIG.jpg"));
 disk[backgroundBase+"_FX.jpg"]->bytes[42]^=1;cleanup.begin();while(cleanup.state!=OriginalCleanup::Confirm)cleanup.step(photoJobs,scratch,sizeof(scratch));
 cleanup.confirm();while(cleanup.active())cleanup.step(photoJobs,scratch,sizeof(scratch));assert(cleanup.cleaned==1&&!SD.exists(backgroundBase+"_ORIG.jpg"));
 // A cleanup debt beyond the 32 capture slots must not prevent processing those slots.
 photoJobs=PhotoJobs{};disk.clear();
 for(int i=0;i<32;++i){PhotoJob j;j.sourceBytes=1;char name[64];snprintf(name,sizeof(name),"/DCIM/IMG_%06d",i+10);assert(photoJobs.store(name,j));}
 PhotoJob extra;extra.sourceBytes=1;extra.fxBytes=1;extra.state=JobState::Done;assert(photoJobs.store("/DCIM/IMG_999999",extra));
 assert(photoJobs.ready()&&photoJobs.full());
 String base;PhotoJob job;for(int i=0;i<32;++i){assert(photoJobs.next(base,job));job.state=JobState::Done;job.retention=2;assert(photoJobs.store(base,job));}
 assert(photoJobs.needsRescan());photoJobs.beginRecovery();while(photoJobs.scanning())photoJobs.recoveryStep(scratch,sizeof(scratch));
 assert(photoJobs.next(base,job,true)&&base=="/DCIM/IMG_999999");
 puts("PASS: 39 completion power cuts, metadata/removal failure, legacy retention, CRC recheck before cleanup, bounded queue overflow recovery");
}
''')
env=os.environ.copy();env['ZIG_GLOBAL_CACHE_DIR']=str(r/'.cache/zig-host');exe=c/'test.exe'
subprocess.run([str(r/'.tools/ziglang/zig.exe'),'c++','-w','-std=c++17','-I'+str(c),'-I'+str(r/'shared'),'-I'+str(r/'firmware/adv'),str(c/'test.cpp'),'-o',str(exe)],env=env,check=True)
subprocess.run([str(exe)],check=True)
