#include "photo_job.h"
#include "fx_job.h"
#include <cassert>
#include <cstdio>
using namespace pocket;
int main(){
    for(unsigned style=25;style<29;++style){
        PhotoJob job;job.sourceBytes=123456;job.sourceCRC=123;job.style=style;
        job.zoom=2;job.mask=1;job.config=72;
        auto bytes=encodePhotoJob(job);PhotoJob restored;
        assert(decodePhotoJob(bytes.data(),bytes.size(),restored));
        assert(restored.style==style&&restored.zoom==2&&restored.mask==1&&restored.config==72);
        char header[80];snprintf(header,sizeof(header),"1,%u,2,1,72,123,123456",style);
        FxJobRequest request;assert(parseFxJob(header,123456,request));
        assert(request.style==style&&request.zoom==2&&request.mask==1);
    }
    FxJobRequest invalid;assert(!parseFxJob("1,29,2,1,72,123,123456",123456,invalid));
    puts("PASS: four street styles survive durable queue and background upload parsing");
}
