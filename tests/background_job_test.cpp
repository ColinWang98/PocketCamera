#include "photo_job.h"
#include <cassert>
#include <cstdio>
using namespace pocket;
int main() {
    PhotoJob job{}; job.sourceBytes=2572415; job.sourceCRC=123;
    job.style=18;job.mask=2;job.config=72;
    assert(validPhotoJob(job));
    auto bytes=encodePhotoJob(job);PhotoJob copy{};
    assert(decodePhotoJob(bytes.data(),bytes.size(),copy));
    assert(copy.sourceBytes==2572415 && copy.style==18 && copy.mask==2 && copy.config==72);
    bytes[20]^=1;assert(!decodePhotoJob(bytes.data(),bytes.size(),copy));
    assert(!decodePhotoJob(bytes.data(),bytes.size()-1,copy));
    job.sourceBytes=0;assert(!validPhotoJob(job));
    job.sourceBytes=5*1024*1024;assert(validPhotoJob(job));
    ++job.sourceBytes;assert(!validPhotoJob(job));
    job.sourceBytes=100;job.style=StyleCount;assert(!validPhotoJob(job));
    job.style=18;job.config=511;assert(!validPhotoJob(job));
    job.config=72;job.state=JobState::Failed;assert(validPhotoJob(job));
    assert(canQueuePhoto(31,true));assert(!canQueuePhoto(32,true));assert(canQueuePhoto(32,false));
    puts("PASS: durable recipe round-trip, corruption, length, settings, 5 MiB and queue bounds");
}
