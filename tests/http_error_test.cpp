#include "wifi_config.h"
#include <cassert>
#include <cstring>
#include <cstdio>
int main(){
 using namespace pocket;
 assert(!std::strcmp(cameraHttpFailure(400,0,2),"Update CamS3 firmware for this style"));
 assert(!std::strcmp(cameraHttpFailure(400,14),"Update CamS3 firmware for this style"));
 assert(!std::strcmp(cameraHttpFailure(400,24),"Update CamS3 firmware for this style"));
 assert(std::strcmp(cameraHttpFailure(200,24),cameraHttpFailure(400,24)));
 assert(!std::strcmp(cameraHttpFailure(401,14),"Camera key mismatch"));
 assert(!std::strcmp(cameraHttpFailure(503,14),"Camera sensor not ready"));
 assert(!std::strcmp(cameraHttpFailure(-1,14),"Camera HTTP connection failed"));
 puts("PASS: old-camera style rejection distinguished from key/sensor/transport/body errors");
}
