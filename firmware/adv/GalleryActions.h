#pragma once
#include "PhotoJobs.h"
inline int galleryPageIndex(int index,int direction,int count) {
    if(count<=0)return 0;
    int pages=(count+7)/8,group=(index/8+(direction>0?1:pages-1))%pages;
    return std::min(count-1,group*8+index%8);
}
inline bool deleteGalleryPhoto(PhotoJobs& jobs,const String& path) {
    if(!path.startsWith("/DCIM/") || strstr(path.c_str(),"..") || strchr(path.c_str()+6,'/') || strchr(path.c_str(),'\\'))return false;
    String lower=path;lower.toLowerCase();
    if(!lower.endsWith("_orig.jpg") && !lower.endsWith("_fx.jpg"))
        return lower.endsWith(".jpg") && (!SD.exists(path) || SD.remove(path));
    String base=path.substring(0,path.length()-(lower.endsWith("_orig.jpg")?9:7));
    pocket::PhotoJob job;
    // Keep a durable stopped job until every image and temporary image is gone.
    // Otherwise an interrupted deletion could re-create a filter result on reboot.
    if(jobs.load(base,job)) {
        job.state=pocket::JobState::Done;job.retention=2;
        if(!jobs.store(base,job))return false;
    }
    for(const char* suffix:{"_ORIG.jpg.part","_FX.jpg.part","_ORIG.jpg","_FX.jpg",".json.part",".json",".fxjob.bak",".fxjob.part",".fxjob"}) {
        String target=base+suffix;
        if(SD.exists(target) && !SD.remove(target))return false;
    }
    return true;
}
