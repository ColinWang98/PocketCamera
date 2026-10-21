#pragma once
#include <SD.h>
#include "photo_job.h"

// Main-loop only: background network tasks never open or mutate SD files.
class PhotoJobs {
    static bool readOne(const String& path,pocket::PhotoJob& job) {
        if(!SD.exists(path))return false;
        File f=SD.open(path,FILE_READ);uint8_t bytes[pocket::PhotoJobBytes];
        bool ok=f && f.size()==sizeof(bytes) && f.read(bytes,sizeof(bytes))==sizeof(bytes);
        f.close();return ok && pocket::decodePhotoJob(bytes,sizeof(bytes),job);
    }
public:
    bool load(const String& base,pocket::PhotoJob& job) {
        bool found=false;
        for(const char* suffix:{".fxjob",".fxjob.part",".fxjob.bak"}) {
            pocket::PhotoJob candidate;
            if(readOne(base+suffix,candidate) && (!found || candidate.sequence>job.sequence)) {job=candidate;found=true;}
        }
        return found;
    }
    bool store(const String& base,pocket::PhotoJob& job) {
        if(!pocket::validPhotoJob(job)) return false;
        auto next=job;++next.sequence;auto bytes=pocket::encodePhotoJob(next);
        // Preserve the newest valid recovery copy before replacing .part.
        pocket::PhotoJob previous;
        if(load(base,previous) && previous.sequence>job.sequence) return false;
        String target=base+".fxjob",temp=target+".part",backup=target+".bak";
        pocket::PhotoJob primary,recovery;
        if(previous.sequence && (!readOne(target,primary) || primary.sequence<previous.sequence)) {
            String newest=readOne(temp,recovery) && recovery.sequence==previous.sequence?temp:backup;
            if(SD.exists(target) && !SD.remove(target)) return false;
            if(!SD.rename(newest,target)) return false;
        }
        SD.remove(temp);File f=SD.open(temp,FILE_WRITE);
        bool ok=f && f.write(bytes.data(),bytes.size())==bytes.size();f.close();
        pocket::PhotoJob verified;
        if(!ok || !readOne(temp,verified) || verified.sequence!=next.sequence) return false;
        if(SD.exists(target)) {
            if(SD.exists(backup) && !SD.remove(backup)) return false;
            if(!SD.rename(target,backup)) return false;
        }
        if(!SD.rename(temp,target)) return false;
        SD.remove(backup);job=next;return true;
    }
    // Visit durable records directly: legacy originals need no job-file probes.
    template<class Visit> void each(Visit visit) {
        File dir=SD.open("/DCIM");
        for(File f=dir.openNextFile();f;f=dir.openNextFile()) {
            String path=f.name();if(!path.startsWith("/")) path="/DCIM/"+path;
            bool directory=f.isDirectory();f.close();if(directory)continue;
            bool primary=path.endsWith(".fxjob"),part=path.endsWith(".fxjob.part"),backup=path.endsWith(".fxjob.bak");
            if(!primary && !part && !backup)continue;
            String base=path.substring(0,path.length()-(primary?6:part?11:10));
            // One visit per base; load still selects the newest valid recovery copy.
            if(!primary && SD.exists(base+".fxjob"))continue;
            if(backup && SD.exists(base+".fxjob.part"))continue;
            if(!SD.exists(base+"_ORIG.jpg"))continue;
            pocket::PhotoJob job;
            if(load(base,job) && !visit(base,job)) break;
        }
        dir.close();
    }
    unsigned count() {
        unsigned n=0;each([&](const String&,const pocket::PhotoJob& j){if(j.state!=pocket::JobState::Done) ++n;return true;});return n;
    }
    bool next(String& base,pocket::PhotoJob& job) {
        bool found=false;
        each([&](const String& path,const pocket::PhotoJob& j){
            if(j.state==pocket::JobState::Pending && (!found || path.compareTo(base)<0)) {base=path;job=j;found=true;}return true;
        });return found;
    }
    bool retryFailed() {
        bool ok=true;each([&](const String& base,pocket::PhotoJob j){
            if(j.state==pocket::JobState::Failed) {j.state=pocket::JobState::Pending;ok=store(base,j)&&ok;}return true;
        });return ok;
    }
    bool recoverOriginalCommits(uint8_t* scratch,size_t capacity) {
        if(!scratch || !capacity)return false;
        bool ok=true;File dir=SD.open("/DCIM");
        for(File f=dir.openNextFile();f;f=dir.openNextFile()) {
            String path=f.name();if(!path.startsWith("/"))path="/DCIM/"+path;
            if(f.isDirectory() || !path.endsWith("_ORIG.jpg.part")) {f.close();continue;}
            String base=path.substring(0,path.length()-14);pocket::PhotoJob job;
            if(!load(base,job) || job.sourceBytes!=f.size()) {f.close();continue;}
            uint32_t crc=0xffffffffu;size_t read=0;
            while(read<job.sourceBytes) {
                size_t n=std::min(capacity,size_t(job.sourceBytes)-read);
                if(f.read(scratch,n)!=int(n))break;
                crc=pocket::crcUpdate(crc,scratch,n);read+=n;
            }
            f.close();String finalName=base+"_ORIG.jpg";
            if(read==job.sourceBytes && ~crc==job.sourceCRC && !SD.exists(finalName))
                ok=SD.rename(path,finalName)&&ok;
        }
        dir.close();return ok;
    }
};
