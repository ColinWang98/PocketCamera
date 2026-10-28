#include "photo_job.h"
#include <cassert>
using namespace pocket;
int main() {
    PhotoJob j;j.sourceBytes=123;j.sourceCRC=456;
    assert(j.version==2 && j.retention==1);
    auto b=encodePhotoJob(j);PhotoJob copy;
    assert(decodePhotoJob(b.data(),b.size(),copy) && copy.retention==1);
    j.state=JobState::Done;assert(!validPhotoJob(j));j.retention=2;j.fxBytes=100;
    b=encodePhotoJob(j);assert(decodePhotoJob(b.data(),b.size(),copy)&&copy.retention==2);
    // The deployed v1 format is exactly 112 bytes. It never opts into deletion.
    uint8_t old[112]{};memcpy(old,"PCJ1",4);put32(old+4,1);
    put32(old+16,123);put32(old+36,72);put32(old+44,2592);put32(old+48,1944);
    put32(old+108,crc32(old,108));
    assert(decodePhotoJob(old,sizeof(old),copy)&&copy.version==1&&copy.retention==0);
    old[25]^=1;assert(!decodePhotoJob(old,sizeof(old),copy));
}
