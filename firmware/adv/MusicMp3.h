#pragma once
#include <AudioGeneratorMP3.h>

class MusicMp3 : public AudioGeneratorMP3 {
    uint32_t primeUntil=0;
    // Rebuild the MP3 bit reservoir without sending pre-seek sound to the speaker.
    // Bound each priming loop so keyboard handling can continue.
    struct PrimeOutput : AudioOutput {
        AudioOutput* destination;
        unsigned budget=512;
        explicit PrimeOutput(AudioOutput* out):destination(out) {}
        bool SetRate(int n) override {return destination->SetRate(n);}
        bool SetChannels(int n) override {return destination->SetChannels(n);}
        bool SetBitsPerSample(int n) override {return destination->SetBitsPerSample(n);}
        bool ConsumeSample(int16_t*) override {if(!budget)return false;--budget;return true;}
        bool stop() override {return true;}
    };
public:
    // Used immediately after begin() on a fresh decoder, never on stale PCM.
    bool seekTo(uint32_t target) {
        if(!file->seek(target>3072?target-3072:0,SEEK_SET))return false;
        primeUntil=target;return true;
    }
    bool loop() override {
        if(!primeUntil)return AudioGeneratorMP3::loop();
        AudioOutput* destination=output;PrimeOutput discard(destination);output=&discard;
        bool running=AudioGeneratorMP3::loop();output=destination;
        if(file->getPos()>=primeUntil || !running)primeUntil=0;
        return running;
    }
};
