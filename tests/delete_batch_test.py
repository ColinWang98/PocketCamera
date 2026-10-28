"""Run production delete journal across power cuts, failures and imported files."""
from pathlib import Path
import ast,os,subprocess
r=Path(__file__).resolve().parents[1];c=r/'.cache/delete-batch';c.mkdir(parents=True,exist_ok=True)
tree=ast.parse((r/'tests/photo_jobs_store_test.py').read_text())
fixture=next(n.value.args[0].value for n in tree.body if isinstance(n,ast.Expr) and isinstance(n.value,ast.Call) and isinstance(n.value.func,ast.Attribute) and n.value.func.attr=='write_text')
fixture=fixture.replace('#include <map>','#include <cctype>\n#include <map>')
fixture=fixture.replace('size_t length()const', 'void toLowerCase(){for(char& c:*this)c=std::tolower(static_cast<unsigned char>(c));} size_t length()const')
fixture=fixture.replace('inline unsigned fileReads', 'inline String failRemove; inline unsigned fileReads')
fixture=fixture.replace('bool remove(const String& p){', 'bool remove(const String& p){if(p==failRemove)return false;')
(c/'SD.h').write_text(fixture)
(c/'test.cpp').write_text(r'''
#include "DeleteBatch.h"
#include <cassert>
using namespace pocket;
const String base="/DCIM/IMG_001";
void seed(PhotoJobs& jobs){
 disk.clear();failRemove="";operations=cutAt=0;jobs=PhotoJobs{};
 PhotoJob job;job.sourceBytes=100;assert(jobs.store(base,job));
 for(auto suffix:{"_ORIG.jpg","_FX.jpg",".json","_ORIG.jpg.part","_FX.jpg.part","_ORIG.jpg.thumb","_FX.jpg.thumb"})disk[base+suffix]=std::make_shared<Node>();
 disk["/DCIM/imported.jpg"]=std::make_shared<Node>();disk["/DCIM/imported.jpg.thumb"]=std::make_shared<Node>();
 disk["/DCIM/unselected.jpg"]=std::make_shared<Node>();
}
void drain(DeleteBatch& b,PhotoJobs& jobs){int steps=0;while(b.busy()){b.step(jobs);assert(++steps<500);}}
int main(){
 PhotoJobs jobs;seed(jobs);DeleteBatch batch;
 assert(captureId(base+"_ORIG.jpg")==captureId(base+"_FX.jpg"));
 assert(!batch.begin({"/DCIM/../Music/song.jpg"}));assert(SD.exists(base+"_ORIG.jpg"));
 assert(batch.begin({base,"/DCIM/imported.jpg"}));assert(SD.exists(base+"_ORIG.jpg"));
 drain(batch,jobs);assert(!batch.held()&&batch.completed==2&&batch.failed==0);
 assert(disk.size()==1&&SD.exists("/DCIM/unselected.jpg"));
 for(int cut=1;cut<60;++cut){
  seed(jobs);DeleteBatch b;assert(b.begin({base,"/DCIM/imported.jpg"}));operations=0;cutAt=cut;
  try{drain(b,jobs);}catch(Cut&){}cutAt=0;
  DeleteBatch restarted;restarted.recover();PhotoJobs recovered;
  bool confirmed=SD.exists("/DCIM/.delete");
  if(confirmed){drain(restarted,recovered);assert(!restarted.held());}
  // Without a committed journal, no image may have been removed (unless all completed).
  if(!confirmed && SD.exists(base+".fxjob"))assert(SD.exists(base+"_ORIG.jpg")&&SD.exists(base+"_FX.jpg"));
  assert(SD.exists("/DCIM/unselected.jpg"));
 }
 seed(jobs);DeleteBatch fail;assert(fail.begin({base}));failRemove=base+"_ORIG.jpg";
 drain(fail,jobs);assert(fail.held()&&fail.failed==1&&SD.exists(base+".fxjob")&&jobs.count()==0);
 failRemove="";fail.retry();drain(fail,jobs);assert(!fail.held()&&!SD.exists(base+"_FX.jpg"));
 seed(jobs);DeleteBatch paused;assert(paused.begin({base}));
 while(!SD.exists("/DCIM/.delete"))paused.step(jobs);
 // Fully validate before pause, then reboot replays the confirmed remainder.
 for(int i=0;i<2;++i)paused.step(jobs);paused.pause();assert(paused.held()&&!paused.busy());
 DeleteBatch resumed;resumed.recover();drain(resumed,jobs);assert(!resumed.held());
 // Stop immediately after confirmation and during manifest read-back.
 for(int step=0;step<4;++step){seed(jobs);DeleteBatch stop;assert(stop.begin({base,"/DCIM/imported.jpg"}));for(int i=0;i<step;++i)stop.step(jobs);stop.pause();drain(stop,jobs);assert(SD.exists(base+"_ORIG.jpg")&&stop.held());stop.retry();drain(stop,jobs);assert(!stop.held());}
 seed(jobs);disk["/DCIM/holiday_ORIG.jpg"]=std::make_shared<Node>();disk["/DCIM/holiday_FX.jpg"]=std::make_shared<Node>();
 assert(captureId("/DCIM/holiday_ORIG.jpg")=="/DCIM/holiday_ORIG.jpg");DeleteBatch imported;assert(imported.begin({captureId("/DCIM/holiday_ORIG.jpg")}));drain(imported,jobs);assert(SD.exists("/DCIM/holiday_FX.jpg"));
 puts("PASS: stable IDs, confirmation, 59 power cuts, failure/retry, pause/reboot, imported and unselected files");
}
''')
env=os.environ.copy();env['ZIG_GLOBAL_CACHE_DIR']=str(r/'.cache/zig-host')
exe=c/'test.exe'
subprocess.run([str(r/'.tools/ziglang/zig.exe'),'c++','-w','-std=c++17','-I'+str(c),'-I'+str(r/'shared'),'-I'+str(r/'firmware/adv'),str(c/'test.cpp'),'-o',str(exe)],env=env,check=True)
subprocess.run([str(exe)],check=True)
