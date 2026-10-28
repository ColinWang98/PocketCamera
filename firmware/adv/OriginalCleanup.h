#pragma once
#include "PhotoJobs.h"

// Explicit preflight/confirmation only; never infers success from an FX name.
class OriginalCleanup {
    File dir,check;String base;pocket::PhotoJob job;
    std::vector<String> candidates;unsigned index=0;
    uint32_t crc=0xffffffffu,bytes=0;
    bool deleting=false;
public:
    enum State {Idle,Scanning,Checking,Confirm,Removing,Finished};State state=Idle;
    unsigned cleaned=0,skipped=0,failed=0;uint64_t reclaim=0;
    bool active() const {return state!=Idle && state!=Finished;}
    unsigned count() const {return candidates.size();}
    void cancel() {dir.close();check.close();candidates.clear();state=Idle;}
    void begin() {cancel();cleaned=skipped=failed=0;reclaim=0;deleting=false;dir=SD.open("/DCIM");state=dir?Scanning:Finished;}
    void confirm() {if(state==Confirm){deleting=true;index=0;state=Scanning;}}
    void step(PhotoJobs& jobs,uint8_t* scratch,size_t capacity) {
        if(state==Checking) {
            size_t n=std::min(capacity,size_t(job.fxBytes-bytes));int got=check.read(scratch,n);
            if(got!=int(n)){check.close();++skipped;state=Scanning;return;}
            crc=pocket::crcUpdate(crc,scratch,n);bytes+=n;
            if(bytes==job.fxBytes) {
                check.close();state=Scanning;
                if(~crc!=job.fxCRC){++skipped;return;}
                if(deleting){state=Removing;return;}
                candidates.push_back(base);reclaim+=job.sourceBytes;
            }
            return;
        }
        if(state==Removing) {
            // Checkpoint cleanup debt before removing the only retry source.
            job.version=2;job.retention=1;
            if(!jobs.store(base,job)){++failed;state=Scanning;return;}
            if(SD.exists(base+"_ORIG.jpg") && !SD.remove(base+"_ORIG.jpg")){++failed;state=Scanning;return;}
            job.retention=2;if(!jobs.store(base,job))++failed;else ++cleaned;
            SD.remove(base+"_ORIG.jpg.thumb");state=Scanning;return;
        }
        if(state!=Scanning)return;
        if(deleting) {
            if(index==candidates.size()){candidates.clear();state=Finished;return;}
            base=candidates[index++];
        } else {
            File entry=dir.openNextFile();if(!entry){dir.close();state=Confirm;return;}
            String path=entry.name();if(!path.startsWith("/"))path="/DCIM/"+path;
            bool candidate=!entry.isDirectory()&&path.endsWith("_ORIG.jpg");entry.close();if(!candidate)return;
            base=path.substring(0,path.length()-9);
            if(candidates.size()==200){++skipped;return;}
        }
        if(!jobs.load(base,job)||job.state!=pocket::JobState::Done||!job.fxBytes||!SD.exists(base+"_FX.jpg")){++skipped;return;}
        File source=SD.open(base+"_ORIG.jpg");bool valid=source&&source.size()==job.sourceBytes;source.close();
        if(!valid){++skipped;return;}
        check=SD.open(base+"_FX.jpg");
        if(!check||check.size()!=job.fxBytes){check.close();++skipped;return;}
        crc=0xffffffffu;bytes=0;state=Checking;
    }
};
