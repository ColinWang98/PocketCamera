#pragma once
#include <AudioGeneratorWAV.h>
#include "music_playback.h"
class MusicWav : public AudioGeneratorWAV {
    uint32_t dataStart=0,dataBytes=0;
public:
    bool begin(AudioFileSource* source,AudioOutput* output) override {
        if(!AudioGeneratorWAV::begin(source,output))return false;
        dataStart=source->getPos();
        uint32_t remaining=source->getSize()-dataStart;
        dataBytes=availBytes;
        return dataBytes<=remaining;
    }
    bool failed() const {return availBytes!=0;}
    unsigned percent() {return pocket::musicPercent(dataStart,dataBytes,file->getPos()-(buffLen-buffPtr));}
    bool seekBy(int direction) {
        uint32_t target=pocket::musicSeek(dataStart,dataBytes,file->getPos()-(buffLen-buffPtr),direction,channels*(bitsPerSample/8));
        if(!file->seek(target,SEEK_SET))return false;
        buffPtr=buffLen=0;availBytes=dataBytes-(target-dataStart);lastSample[0]=lastSample[1]=0;
        return true;
    }
};
