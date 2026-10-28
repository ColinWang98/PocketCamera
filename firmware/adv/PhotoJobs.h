#pragma once
#include <SD.h>
#include "photo_job.h"

// Main-loop only: background network tasks never open or mutate SD files.
class PhotoJobs {
    static bool readOne(const String& path,pocket::PhotoJob& job) {
        if(!SD.exists(path))return false;
        File f=SD.open(path,FILE_READ);uint8_t bytes[pocket::PhotoJobBytes];
        size_t size=f?f.size():0;
        bool ok=f && (size==sizeof(bytes) || size==112) && f.read(bytes,size)==int(size);
        f.close();return ok && pocket::decodePhotoJob(bytes,size,job);
    }
    String paths[32];
    uint8_t states[32]{};
    unsigned used=0;
    File scan,repair;
    String repairing;
    uint32_t repairCRC=0xffffffffu,repairBytes=0;
    pocket::PhotoJob repairJob;
    bool recovering=false,overflow=false;
    void remember(const String& base,const pocket::PhotoJob& job) {
        bool needed=job.state!=pocket::JobState::Done || job.retention==1;
        unsigned i=0;while(i<used && paths[i]!=base)++i;
        if(!needed) {forget(base);return;}
        if(i==used) {if(used==32){overflow=true;return;}paths[used++]=base;}
        states[i]=uint8_t(job.state);
    }
public:
    static bool load(const String& base,pocket::PhotoJob& job) {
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
        SD.remove(backup);job=next;remember(base,job);return true;
    }
    void forget(const String& base) {
        for(unsigned i=0;i<used;++i)if(paths[i]==base) {
            for(unsigned k=i+1;k<used;++k){paths[k-1]=paths[k];states[k-1]=states[k];}
            paths[--used]="";break;
        }
    }
    unsigned count() const {unsigned n=0;for(unsigned i=0;i<used;++i)n+=states[i]!=uint8_t(pocket::JobState::Done);return n;}
    unsigned slots() const {return used;}
    bool ready() const {return !recovering;}
    bool needsRescan() const {return overflow && !used && !recovering;}
    bool scanning() const {return recovering;}
    bool full() const {return used==32 || overflow;}
    bool next(String& base,pocket::PhotoJob& job,bool cleanup=false) {
        unsigned best=used;
        for(unsigned i=0;i<used;++i)if(states[i]==uint8_t(cleanup?pocket::JobState::Done:pocket::JobState::Pending) &&
            (best==used || paths[i].compareTo(paths[best])<0))best=i;
        if(best==used)return false;
        base=paths[best];return load(base,job);
    }
    bool hasFailed() const {for(unsigned i=0;i<used;++i)if(states[i]==uint8_t(pocket::JobState::Failed))return true;return false;}
    bool retryFailed() {
        // At most one record per tick; no directory scan or unbounded writes.
        for(unsigned i=0;i<used;++i)if(states[i]==uint8_t(pocket::JobState::Failed)) {
            pocket::PhotoJob j;if(!load(paths[i],j))return false;
            j.state=pocket::JobState::Pending;return store(paths[i],j);
        }
        return true;
    }
    void beginRecovery() {
        scan.close();repair.close();for(auto& p:paths)p="";used=0;overflow=false;
        scan=SD.open("/DCIM");recovering=bool(scan);
    }
    // One directory entry or <=8 KiB of CRC per call. Caller owns the time budget.
    void recoveryStep(uint8_t* scratch,size_t capacity) {
        if(!recovering || !scratch || !capacity)return;
        if(repair) {
            size_t n=std::min(capacity,size_t(repairJob.sourceBytes-repairBytes));
            int got=repair.read(scratch,n);
            if(got!=int(n)){repair.close();remember(repairing,repairJob);return;}
            repairCRC=pocket::crcUpdate(repairCRC,scratch,n);repairBytes+=n;
            if(repairBytes==repairJob.sourceBytes) {
                repair.close();
                if(~repairCRC==repairJob.sourceCRC && !SD.exists(repairing+"_ORIG.jpg"))SD.rename(repairing+"_ORIG.jpg.part",repairing+"_ORIG.jpg");
                remember(repairing,repairJob);
            }
            return;
        }
        File f=scan.openNextFile();if(!f){scan.close();recovering=false;return;}
        String path=f.name();if(!path.startsWith("/"))path="/DCIM/"+path;
        bool directory=f.isDirectory();f.close();if(directory)return;
        bool primary=path.endsWith(".fxjob"),part=path.endsWith(".fxjob.part"),backup=path.endsWith(".fxjob.bak");
        if(!primary && !part && !backup)return;
        String base=path.substring(0,path.length()-(primary?6:part?11:10));
        if(!primary && SD.exists(base+".fxjob"))return;
        if(backup && SD.exists(base+".fxjob.part"))return;
        pocket::PhotoJob j;if(!load(base,j))return;
        if(j.state!=pocket::JobState::Done && !SD.exists(base+"_ORIG.jpg") && SD.exists(base+"_ORIG.jpg.part")) {
            repair=SD.open(base+"_ORIG.jpg.part");
            if(repair && repair.size()==j.sourceBytes){repairing=base;repairJob=j;repairCRC=0xffffffffu;repairBytes=0;return;}
            repair.close();
        }
        remember(base,j);
    }
};
