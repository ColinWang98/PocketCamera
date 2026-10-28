#pragma once
#include "GalleryActions.h"

inline String photoStem(const String& path) {
    String lower=path;lower.toLowerCase();
    return lower.endsWith("_orig.jpg")?path.substring(0,path.length()-9):lower.endsWith("_fx.jpg")?path.substring(0,path.length()-7):path;
}
inline String captureId(const String& path) {
    String lower=path;lower.toLowerCase();
    int suffix=lower.endsWith("_orig.jpg")?9:lower.endsWith("_fx.jpg")?7:0;
    if(!suffix)return path;
    String base=path.substring(0,path.length()-suffix);pocket::PhotoJob job;
    if(PhotoJobs::load(base,job))return base;
    // Older synchronous shots have a generated IMG name and a same-capture recipe.
    if(base.startsWith("/DCIM/IMG_") && SD.exists(base+".json")) {
        File f=SD.open(base+".json");char header[512]{};int n=f?f.read(reinterpret_cast<uint8_t*>(header),sizeof(header)-1):0;f.close();
        if(n>0 && strstr(header,"\"same_capture\":true"))return base;
    }
    return path; // Imported JPG: never infer a photo group from a suffix alone.
}
inline bool matchesCapture(const String& path,const String& id) {
    String lower=id;lower.toLowerCase();
    return path==id || (!lower.endsWith(".jpg") && (path==id+"_ORIG.jpg" || path==id+"_FX.jpg"));
}
inline bool validCaptureId(const String& id) {
    return id.startsWith("/DCIM/") && id.length()>6 && id.length()<92 && !strstr(id.c_str(),"..") && !strchr(id.c_str()+6,'/') && !strchr(id.c_str(),'\\');
}
// Immutable confirmed journal; replay is idempotent. The journal remains until
// every member succeeds, so a failed delete cannot be resurrected by the queue.
class DeleteBatch {
    static constexpr const char* Journal="/DCIM/.delete";
    std::vector<String> ids;
    File journal;unsigned cursor=0,stage=0,loaded=0;
    bool writing=false,loading=false,running=false,blocked=false,verified=false,paused=false;
    bool removed[200]{};
    static bool record(File& f,const String& id) {
        uint8_t bytes[96]{};if(!validCaptureId(id))return false;
        memcpy(bytes,id.c_str(),id.length());pocket::put32(bytes+92,pocket::crc32(bytes,92));
        return f.write(bytes,sizeof(bytes))==sizeof(bytes);
    }
public:
    unsigned completed=0,failed=0;
    String changed;
    bool busy() const {return writing||loading||running;}
    bool held() const {return blocked;}
    unsigned count() const {return ids.size();}
    bool contains(const String& id) const {return std::find(ids.begin(),ids.end(),id)!=ids.end();}
    void pause() {paused=true;running=false;}
    void retry() {
        paused=false;
        if(blocked&&verified&&!writing&&!loading){cursor=stage=failed=0;running=true;}
        else if(blocked&&!writing&&!loading){if(SD.exists(Journal))recover();else {std::vector<String> selection;selection.swap(ids);blocked=false;begin(std::move(selection));}}
    }
    bool begin(std::vector<String> selection) {
        if(blocked || selection.empty() || selection.size()>200)return false;
        for(const auto& id:selection)if(!validCaptureId(id))return false;
        ids.swap(selection);memset(removed,0,sizeof(removed));completed=failed=cursor=stage=0;
        SD.remove(String(Journal)+".part");journal=SD.open(String(Journal)+".part",FILE_WRITE);
        verified=paused=false;blocked=true;writing=bool(journal);if(!writing)failed=1;return writing;
    }
    void recover() {
        if(!SD.exists(Journal))return;
        blocked=true;journal=SD.open(Journal);
        if(!journal || !journal.size() || journal.size()%96 || journal.size()/96>200){journal.close();failed=1;return;}
        loaded=journal.size()/96;ids.clear();cursor=stage=completed=failed=0;memset(removed,0,sizeof(removed));loading=true;
    }
    void step(PhotoJobs& jobs) {
        changed="";
        if(writing) {
            if(cursor<ids.size()) {if(!record(journal,ids[cursor++])){journal.close();writing=false;failed=1;}return;}
            journal.close();writing=false;cursor=0;
            if(!SD.rename(String(Journal)+".part",Journal)){failed=1;return;}
            // Read back every checksummed entry before the first removal.
            recover();return;
        }
        if(loading) {
            uint8_t bytes[96];
            if(journal.read(bytes,sizeof(bytes))!=sizeof(bytes) || !memchr(bytes,0,92) || pocket::get32(bytes+92)!=pocket::crc32(bytes,92)) {journal.close();loading=false;failed=1;return;}
            String id=reinterpret_cast<const char*>(bytes);if(!validCaptureId(id)){journal.close();loading=false;failed=1;return;}
            ids.push_back(id);if(ids.size()==loaded){journal.close();loading=false;verified=true;running=!paused;}return;
        }
        if(!running)return;
        if(cursor==ids.size()) {
            running=false;if(!failed && SD.remove(Journal)){blocked=false;ids.clear();}else if(!failed)++failed;return;
        }
        if(removed[cursor]){++cursor;return;}
        const String& id=ids[cursor];String lower=id;lower.toLowerCase();bool imported=lower.endsWith(".jpg");
        static const char* suffix[]={"_ORIG.jpg.part","_FX.jpg.part","_ORIG.jpg","_FX.jpg",".json.part",".json","_ORIG.jpg.thumb.part","_FX.jpg.thumb.part","_ORIG.jpg.thumb","_FX.jpg.thumb",".fxjob.bak",".fxjob.part",".fxjob"};
        if(!stage && !imported) {
            pocket::PhotoJob job;
            if(jobs.load(id,job)){job.state=pocket::JobState::Done;job.retention=2;if(!jobs.store(id,job)){++failed;++cursor;return;}}
            jobs.forget(id);++stage;return;
        }
        String target=imported?id+(stage==0?"":stage==1?".thumb":".thumb.part"):id+suffix[stage-1];
        if(SD.exists(target) && !SD.remove(target)){++failed;++cursor;stage=0;return;}
        ++stage;
        if(stage==(imported?3:14)){removed[cursor]=true;changed=id;++completed;++cursor;stage=0;}
    }
};
