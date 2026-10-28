#pragma once
#include <Arduino.h>
#include <M5Cardputer.h>
#include <AudioOutput.h>

class SpeakerOutput : public AudioOutput {
    int16_t buffers[3][512]{};
    int index=0, count=0;
    uint32_t sampleCount=0;
    bool aborted=false, outputFailed=false;
    static constexpr uint32_t drainTimeoutMs=1500;
    bool submit() {
        if(!count) return true;
        if(M5Cardputer.Speaker.isPlaying(0)>=2) return false;
        if(!M5Cardputer.Speaker.playRaw(buffers[index],count,hertz,false,1,0)) {
            outputFailed=true; return false;
        }
        index=(index+1)%3; count=0; return true;
    }
    bool drain() {
        if(aborted) return !outputFailed;
        uint32_t started=millis();
        while(count || M5Cardputer.Speaker.isPlaying(0)) {
            if(outputFailed || uint32_t(millis()-started)>=drainTimeoutMs) {
                outputFailed=true; abort(); return false;
            }
            if(count) submit();
            if(count || M5Cardputer.Speaker.isPlaying(0)) delay(1);
        }
        return !outputFailed;
    }
public:
    SpeakerOutput() { hertz=44100; channels=2; bps=16; gainF2P6=64; }
    bool begin() override {
        abort();
        // stop() only publishes a stop marker. Wait for task teardown before
        // recycling buffers that the previous playback could still own.
        M5Cardputer.Speaker.end();
        count=index=0;sampleCount=0; aborted=outputFailed=false;
        if(!M5Cardputer.Speaker.begin()) { aborted=outputFailed=true; return false; }
        return true;
    }
    bool ConsumeSample(int16_t s[2]) override {
        if(aborted || outputFailed) return false;
        if(count==512 && !submit()) return false;
        ++sampleCount;MakeSampleStereo16(s);
        buffers[index][count++]=channels==1?s[0]:int16_t((int32_t(s[0])+s[1])/2); return true;
    }
    void flush() override { drain(); }
    // Decoders call stop() at EOF: preserve the partial buffer and wait for
    // already queued audio before the file and decoder are destroyed.
    bool stop() override { bool ok=drain(); aborted=true; return ok; }
    // User cancellation must call abort() BEFORE decoder.stop(), otherwise
    // the decoder's normal stop would drain instead of cutting playback.
    void abort() { aborted=true; count=0; M5Cardputer.Speaker.stop(0); }
    void forceStop() { abort(); }
    uint32_t samples() const {return sampleCount;}
    bool failed() const { return outputFailed; }
};
