"""Actual gallery page movement and confirmed photo-set deletion with SD fault injection."""
from pathlib import Path
import ast, os, subprocess
r=Path(__file__).resolve().parents[1]
c=r/'.cache/gallery-actions-test';c.mkdir(parents=True,exist_ok=True)
tree=ast.parse((r/'tests/photo_jobs_store_test.py').read_text(encoding='utf8'))
fixture=next(n.value.args[0].value for n in tree.body if isinstance(n,ast.Expr) and isinstance(n.value,ast.Call) and isinstance(n.value.func,ast.Attribute) and n.value.func.attr=='write_text')
fixture=fixture.replace('inline std::map<String,std::shared_ptr<Node>> disk;', 'inline std::map<String,std::shared_ptr<Node>> disk; inline String failRemove;')
fixture=fixture.replace('bool remove(const String& p){bool existed=', 'bool remove(const String& p){if(p==failRemove)return false;bool existed=')
fixture=fixture.replace('#include <map>','#include <cctype>\n#include <map>')
fixture=fixture.replace('size_t length()const{return size();}', 'void toLowerCase(){for(char& c:*this)c=std::tolower(static_cast<unsigned char>(c));} size_t length()const{return size();}')
(c/'SD.h').write_text(fixture,encoding='utf8')
source=r'''
#include "GalleryActions.h"
#include <cassert>
#include <cstdio>
using namespace pocket;
PhotoJobs jobs;
const String base="/DCIM/IMG_000001";
void seed(){disk.clear();failRemove="";operations=cutAt=0;PhotoJob j;j.sourceBytes=2572415;j.sourceCRC=987;j.style=18;assert(jobs.store(base,j));for(const char* suffix:{"_ORIG.jpg","_FX.jpg","_ORIG.jpg.part","_FX.jpg.part",".json",".json.part"})disk[base+suffix]=std::make_shared<Node>();}
int main(){
 assert(galleryPageIndex(0,1,19)==8);assert(galleryPageIndex(9,1,19)==17);
 assert(galleryPageIndex(15,1,19)==18);assert(galleryPageIndex(18,1,19)==2);
 assert(galleryPageIndex(0,-1,19)==16);assert(galleryPageIndex(7,-1,19)==18);
 assert(galleryPageIndex(0,-1,1)==0);assert(galleryPageIndex(0,1,0)==0);
 seed();assert(!deleteGalleryPhoto(jobs,"/Music/foo.mp3"));assert(jobs.count()==1);
 seed();assert(deleteGalleryPhoto(jobs,base+"_FX.jpg"));assert(disk.empty());
 seed();assert(deleteGalleryPhoto(jobs,base+"_ORIG.jpg"));assert(disk.empty());
 disk["/DCIM/imported.jpg"]=std::make_shared<Node>();assert(deleteGalleryPhoto(jobs,"/DCIM/imported.jpg"));assert(disk.empty());
 disk["/DCIM/imported.Jpg"]=std::make_shared<Node>();assert(deleteGalleryPhoto(jobs,"/DCIM/imported.Jpg"));assert(disk.empty());
 seed();assert(deleteGalleryPhoto(jobs,base+"_ORIG.JPG"));assert(disk.empty());
 seed();assert(deleteGalleryPhoto(jobs,base+"_Fx.JpG"));assert(disk.empty());
 // A failed image removal keeps the durable job Done; it must never re-create a deleted result.
 seed();failRemove=base+"_ORIG.jpg";assert(!deleteGalleryPhoto(jobs,base+"_FX.jpg"));
 assert(jobs.count()==0);PhotoJob stopped;assert(jobs.load(base,stopped)&&stopped.state==JobState::Done);
 failRemove="";assert(deleteGalleryPhoto(jobs,base+"_ORIG.jpg"));assert(disk.empty());
 // A reset during any removal/metadata commit never revives a job after its first image was removed.
 for(int cut=1;cut<=24;++cut){seed();operations=0;cutAt=cut;try{deleteGalleryPhoto(jobs,base+"_FX.jpg");}catch(Cut&){}cutAt=0;
  if(!SD.exists(base+"_ORIG.jpg")||!SD.exists(base+"_FX.jpg"))assert(jobs.count()==0);
  assert(deleteGalleryPhoto(jobs,base+"_ORIG.jpg"));assert(disk.empty());
 }
 puts("PASS: 8-tile page turns, clamp/wrap, whole-photo deletion, removal failure and 24 power-cut positions");
}
'''
cpp=c/'test.cpp';cpp.write_text(source,encoding='utf8');exe=c/'test.exe'
env=os.environ.copy();env['ZIG_GLOBAL_CACHE_DIR']=str(r/'.cache/zig-host')
subprocess.run([str(r/'.tools/ziglang/zig.exe'),'c++','-std=c++17','-I'+str(c),'-I'+str(r/'shared'),'-I'+str(r/'firmware/adv'),str(cpp),'-o',str(exe)],env=env,check=True)
subprocess.run([str(exe)],check=True)
