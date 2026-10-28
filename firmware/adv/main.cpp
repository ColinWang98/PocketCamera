#include <Arduino.h>
#include <SD.h>
#include <SPI.h>
#include <WiFi.h>
#include <WebServer.h>
#include <lwip/sockets.h>
#include <errno.h>
#include <Preferences.h>
#include <M5Cardputer.h>
#include <AudioFileSourceSD.h>
#include "MusicMp3.h"
#include "MusicWav.h"
#include "music_gui.h"
#include <AudioOutput.h>
#include <time.h>
#include <esp_wifi.h>
#include <esp_heap_caps.h>
#include <esp_ota_ops.h>
#include "camera_core.h"
#include "photo_feedback.h"
#include "shutter_sound.h"
#include "avi_audio.h"
#include "WifiCamera.h"
#include "VideoMic.h"
#include "SpeakerOutput.h"
#include "camera_gui.h"
#include "menu_gui.h"
#include "photo_ui.h"
#include "preview_buffer.h"
#include "runtime_status.h"
#include "photo_progress.h"
#include "scroll_control.h"
#include "local_preview.h"
#include "PhotoJobs.h"
#include "GalleryActions.h"
#include "DeleteBatch.h"
#include "OriginalCleanup.h"
#include "photo_crop.h"
#include "mode_cards.h"

using namespace pocket;
namespace pocket { int lastWifiScanError(); }
auto& lcd=M5Cardputer.Display;
M5Canvas screen(&lcd);
auto& previewCanvas=screen;
bool screenReady=false,uiDirty=false,canvasFrameValid=true;
PreviewMode previewMode=PreviewMode::Panel;
uint32_t statusChangedAt=0;
PreviewRate previewRate;
IdleDimmer idleDimmer;
bool previewBufferOK=false,homeNeedsFullDraw=true;
uint8_t currentBrightness=120;
uint32_t storageAt=0,systemUiAt=0;
bool storageSampled=false,storageValid=false;
uint64_t storageFree=0;
char storageLabel[12]="SD --";
int signalRssi=0;
WifiCamera camera;
Preferences prefs;
class FileWebServer : public WebServer {
protected:
    size_t _currentClientWrite(const char* bytes,size_t length) override {
        size_t sent=0;uint32_t progressed=millis();
        while(sent<length && _currentClient.connected()) {
            if(millis()-progressed>=1500 || millis()-requestAt>=requestLimit) break;
            int n=::send(_currentClient.fd(),bytes+sent,length-sent,MSG_DONTWAIT);
            if(n>0) {sent+=size_t(n);progressed=millis();}
            else if(n<0 && errno!=EAGAIN && errno!=EWOULDBLOCK && errno!=EINTR) break;
            else delay(1);
        }
        if(sent!=length) {
            Serial.printf("[files-http] write stopped sent=%u wanted=%u\n",unsigned(sent),unsigned(length));
            _currentClient.stop();
        }
        return sent;
    }
public:
    FileWebServer():WebServer(80) {}
    unsigned requests=0;uint32_t requestAt=0,requestLimit=8000;
    void handleClient() override {
        if(_currentStatus==HC_NONE) {requestAt=millis();requestLimit=8000;}
        WebServer::handleClient();
    }
    // The framework's chunk footer bypasses _currentClientWrite; bound it too.
    void sendContent(const String& content) {
        if(_chunked) {
            char head[24];int n=snprintf(head,sizeof(head),"%x\r\n",unsigned(content.length()));
            if(_currentClientWrite(head,n)!=size_t(n))return;
        }
        if(_currentClientWrite(content.c_str(),content.length())!=content.length())return;
        if(_chunked) {
            if(_currentClientWrite("\r\n",2)!=2)return;
            if(!content.length())_chunked=false;
        }
    }
    template<class T>size_t streamFile(T& file,const String& type) {
        _streamFileCore(file.size(),file.name(),type,200);
        uint8_t bytes[1024];size_t sent=0;
        while(_currentClient.connected() && file.available()) {
            int n=file.read(bytes,sizeof(bytes));
            if(n<=0) {_currentClient.stop();break;}
            size_t written=_currentClientWrite(reinterpret_cast<const char*>(bytes),size_t(n));sent+=written;
            if(written!=size_t(n))break;
        }
        return sent;
    }
    bool listening() {return bool(_server);}
    int clientState() {return int(_currentStatus);}
    void noteRequest(const char* route) {
        ++requests;requestAt=millis();
        requestLimit=(!strcmp(route,"view") || !strcmp(route,"download"))?120000:8000;
        Serial.printf("[files-http] begin=%s count=%u heap=%u\n",route,requests,ESP.getFreeHeap());
    }
    void noteFinished() {Serial.printf("[files-http] end ms=%lu\n",(unsigned long)(millis()-requestAt));}
} server;
CameraMessage receiver;
enum class Page { Home, Photo, Video, Gallery, Music, Recorder, Network, Files, Settings };
Page page=Page::Home;
const auto& styles=StyleNames;
const char* zoomNames[]={"1.0x","1.25x","1.5x","2.0x"};
int selected=0, fileIndex=0, profile=0, zoom=0, volume=100;
ScrollControl scrollControl;
int snapshotExposure=0;
CaptureSettings captureSettings,snapshotSettings;
bool captureSettingsOpen=false,captureSettingsEdit=false;
bool modeCardsOpen=false;
ModeCards modeCards;
int captureSettingsRow=0;
uint16_t savedCaptureSettings=72;
bool sdOK=false, dirty=true, fileServer=false, recordOn=false, videoOn=false, paused=false;
bool requestPending=false, receivedStart=false, savePhoto=false, wantEffect=false, needsEffect=false;
bool stopVideoRequested=false;
bool shotQueued=false;
bool videoWriteFailed=false;
bool recordWriteFailed=false;
bool photoSounds=true,originalSaved=false;
PhotoProgress photoProgress;
uint32_t photoStarted=0,photoTransferAt=0,photoTransferMs=0,photoUiAt=0;
bool photoTransferActive=false,photoTimingAvailable=false;
bool hasPreview=false,cameraUiError=false;
bool compositionGrid=false,photoReview=false,galleryGrid=true;
uint8_t compositionMask=0,selfTimerSetting=0;
PhotoCountdown selfTimer;
uint32_t photoReviewStarted=0;
int galleryPage=-1,galleryThumbNext=0,galleryThumbEnd=0;
int gallerySingleIndex=-1;
bool galleryDeleteOpen=false,galleryDeleteFailed=false,gallerySinglePending=false,galleryListDirty=true;
uint32_t galleryThumbAt=0;
String galleryDeletePath,listedDirectory;
int soundVolume=80;
PhotoTone activeCue{};
uint32_t cueNext=0;
enum class CameraNetwork { Off, Preparing, Scanning, Connecting, Ready, Retry };
CameraNetwork cameraNetwork=CameraNetwork::Off;
uint32_t cameraNetworkAt=0;
String cameraSSID;
bool cameraTransportOK=false,legacyCameraNotice=false;
unsigned previewConnectFailures=0;
uint32_t requestId=0, received=0, expected=0, imageCRC=0xffffffffu, lastPacket=0;
uint32_t lastPreview=0, lastDraw=0, recordBytes=0, recordStarted=0, videoStarted=0;
uint16_t imageWidth=0,imageHeight=0;
int snapshotProfile=0,snapshotZoom=0,snapshotMask=0;
String status="Ready", imagePath, photoBase, serverPass, recordPath;
String wifiPass, selectedSSID;
bool passwordEntry=false, scanPending=false;
bool scanStarting=false;
uint32_t scanPreparedAt=0;
int networkCount=0;
std::vector<String> files;
bool galleryManaged[200]{};
File imageFile,recordFile,videoFile;
int recordPeak=0;
uint8_t* jpegBuffer=nullptr;
size_t jpegCapacity=0;
uint8_t* previewLut=nullptr;
int previewLutStyle=-1,requestedPreviewStyle=0;
bool previewLutPending=false,previewLocalFrame=false,localPreviewDisabled=false;
uint32_t previewRequestAt=0,previewWaitUs=0,previewRenderUs=0,previewLutUs=0,previewReportAt=0;
constexpr size_t JpegCapacity=96*1024;
File videoIndexFile;
uint32_t videoIndexCount=0,videoCapturedFrames=0,videoDrainAt=0;
uint32_t moviBytes=0;
String videoPath;
VideoMic videoMic;
uint32_t videoFrames=0,videoAudioSamples=0,videoMicStarted=0;
bool videoWarming=false,videoDraining=false;

#include "GalleryReader.h"
GalleryReader galleryReader;
DeleteBatch deleteBatch;
OriginalCleanup originalCleanup;
std::vector<String> gallerySelected;
bool galleryMulti=false,queueRetry=false;
File listDirectory;
String listExtension;
bool playRecordingAfterScan=false;
void playFile(const String& path);
PhotoJobs photoJobs;
PhotoJob backgroundJob;
String backgroundBase;
File uploadFile;
unsigned pendingJobs=0;
bool backgroundActive=false,backgroundHeld=false,deferShot=false,streamingImage=false;
bool progressUiDirty=false,footerOnlyFlush=false,photoOnlyFlush=false;
uint32_t uploadFed=0,backgroundAt=0,queueWaitAt=0,photoUiDrawAt=0;
size_t sdBuffered=0;
uint32_t sdWriteUs=0,bootToken=0,originalPhotoBytes=0,originalPhotoCRC=0,totalPhotoWriteUs=0;
constexpr size_t SdWriteBufferBytes=8192;
constexpr size_t MaintenanceScratchOffset=32768;
constexpr size_t BackgroundScratchBytes=MaintenanceScratchOffset+SdWriteBufferBytes;
static_assert(MaintenanceScratchOffset+SdWriteBufferBytes<=JpegCapacity-PreviewLutBytes,"CRC scratch must not overlap transport, gallery or preview LUT");
static_assert(JpegCapacity>=2*PreviewLutBytes && SdWriteBufferBytes<=JpegCapacity-PreviewLutBytes,"Preview LUT must not overlap upload/write scratch or its receive source");
String galleryId(int index){return galleryManaged[index]?photoStem(files[index]):files[index];}
void galleryReplace(const String& base,const String& finalName);
void stopSelectedBackground(const std::vector<String>& selection);
void backgroundTick();
void pauseBackground();
bool finishBackground();
bool saveRecipe(const String& base,const PhotoJob& job);
bool photoPending(const String& path);

void message(const String& s,bool error=false) { status=s;statusChangedAt=millis(); cameraUiError=error; dirty=true; }
bool onCameraPage() { return page==Page::Photo || page==Page::Video; }
void initializeUiBuffer() {
    screenReady=false;screen.setPsram(false);
    for(int depth:{16,8}) {
        screen.setColorDepth(depth);
        if(screen.createSprite(240,135)) {screenReady=true;break;}
    }
}
bool resizeJpegBuffer(size_t capacity) {
    if(jpegBuffer && jpegCapacity==capacity)return true;
    galleryReader.cancel();
    auto resized=static_cast<uint8_t*>(realloc(jpegBuffer,capacity));
    if(!resized)return false;
    jpegBuffer=resized;jpegCapacity=capacity;
    previewLut=nullptr;previewLutStyle=-1;previewLutPending=previewLocalFrame=false;
    return true;
}
void beginPreviewBuffer() {
    previewBufferOK=screenReady;
    previewCanvas.setFont(&fonts::Font0);previewCanvas.setTextSize(1);
    Serial.printf("[ui] buffer=%s bytes=%u free=%u largest=%u\n",previewBufferOK?"OK":"FAILED",
        unsigned(screen.bufferLength()),ESP.getFreeHeap(),heap_caps_get_largest_free_block(MALLOC_CAP_8BIT));
    if(!previewBufferOK) message("UI buffer unavailable",true);
}
void endPreviewBuffer() {previewBufferOK=false;previewRate.reset(millis());}
void stopPhotoSound() { activeCue={}; M5Cardputer.Speaker.stop(); }
void photoSound(PhotoCue event) {
    if(event==PhotoCue::Failed) { cameraUiError=true; dirty=true; }
    activeCue=photoCue(event,photoSounds,recordOn||videoOn||videoWarming);
    if(!activeCue.firstMs) return;
    M5Cardputer.Speaker.begin(); M5Cardputer.Speaker.setVolume(soundVolume);
    if(event==PhotoCue::Shutter) {
        M5Cardputer.Speaker.playRaw(ShutterPcm,sizeof(ShutterPcm)/sizeof(ShutterPcm[0]),ShutterSampleRate,false,1,0,true);
        activeCue={};return;
    }
    M5Cardputer.Speaker.tone(activeCue.firstHz,activeCue.firstMs,0,true);
    cueNext=millis()+activeCue.firstMs+15;
}
void photoSoundTick() {
    if(activeCue.secondHz && int32_t(millis()-cueNext)>=0) {
        if(!recordOn && !videoOn && !videoWarming)
            M5Cardputer.Speaker.tone(activeCue.secondHz,activeCue.secondMs,0,true);
        activeCue={};
    }
}
String uniquePath(const char* dir,const char* ext) {
    uint32_t n=prefs.getUInt("counter",0);
    String result;
    do {
        ++n; char out[80]; snprintf(out,sizeof(out),"%s/IMG_%06lu%s",dir,(unsigned long)n,ext); result=out;
    } while(SD.exists(result) || SD.exists(result+".part") || SD.exists(result+"_ORIG.jpg") || SD.exists(result+"_ORIG.jpg.part") || SD.exists(result+"_FX.jpg") || SD.exists(result+".json") || SD.exists(result+".fxjob") || SD.exists(result+".fxjob.part"));
    prefs.putUInt("counter",n); return result;
}
void drawList(const char* title,const std::vector<String>& rows,int cursor) {
    screen.fillScreen(TFT_BLACK); screen.setTextColor(TFT_WHITE,TFT_BLACK); screen.setTextSize(1);
    screen.setCursor(3,3); screen.println(title); screen.drawFastHLine(0,15,240,TFT_DARKGREY);
    int first=std::max(0,cursor-3);
    for(int i=first;i<int(rows.size()) && i<first+6;i++) {
        int y=21+(i-first)*14;
        screen.fillRect(0,y-2,240,13,i==cursor?TFT_DARKCYAN:TFT_BLACK);
        screen.setCursor(4,y); screen.print(rows[i].substring(0,38));
    }
}
void footer(const String& s) {
    screen.fillRect(0,121,240,14,TFT_BLACK); screen.setTextColor(TFT_YELLOW,TFT_BLACK);
    screen.setCursor(2,124); screen.print(s.substring(0,39));
}
void listFiles(const char* directory,const char* extension) {
    if(String(directory)==listedDirectory && (String(directory)!="/DCIM" || !galleryListDirty))return;
    listDirectory.close();galleryReader.cancel();files.clear();files.reserve(200);memset(galleryManaged,0,sizeof(galleryManaged));fileIndex=0;
    listedDirectory=directory;listExtension=extension?extension:"";
    if(!sdOK){message("Insert FAT32 SD and reboot");return;}
    listDirectory=SD.open(directory);
    if(listedDirectory=="/DCIM")galleryListDirty=false;
}
void listStep() {
    File f=listDirectory.openNextFile();
    if(!f || files.size()==200){f.close();listDirectory.close();dirty=true;
        if(playRecordingAfterScan){playRecordingAfterScan=false;if(page==Page::Recorder && !recordOn && !files.empty())playFile(files.back());}return;}
    bool directory=f.isDirectory();String n=f.name();f.close();if(directory)return;
    if(!n.startsWith("/"))n=listedDirectory+"/"+n;
    String lower=n;lower.toLowerCase();
    if(listExtension.length() && !lower.endsWith(listExtension.c_str()) && !(listedDirectory=="/Music"&&lower.endsWith(".wav")))return;
    String id=listedDirectory=="/DCIM"?captureId(n):n;
    if(listedDirectory=="/DCIM") {
        if(lower.endsWith("_orig.jpg") && id!=n && SD.exists(id+"_FX.jpg"))return;
        for(unsigned i=0;i<files.size();++i)if(matchesCapture(files[i],id)) {
            if(n.endsWith("_FX.jpg"))galleryReplace(id,n);return;
        }
    }
    String cursor=files.empty()?String(""):files[fileIndex];
    auto at=std::lower_bound(files.begin(),files.end(),n,[](const String& a,const String& b){return a.compareTo(b)<0;});
    if(at!=files.end()&&*at==n)return;unsigned index=at-files.begin();files.insert(at,n);
    for(unsigned i=files.size()-1;i>index;--i)galleryManaged[i]=galleryManaged[i-1];galleryManaged[index]=id!=n;
    if(cursor.length())fileIndex=std::find(files.begin(),files.end(),cursor)-files.begin();
    galleryPage=-1;dirty=true;
}
void galleryReplace(const String& base,const String& finalName) {
    if(listedDirectory!="/DCIM"){galleryListDirty=true;return;}
    for(unsigned i=0;i<files.size();++i)if(matchesCapture(files[i],base)) {
        if(files[i]==finalName)return;
        files[i]=finalName;galleryManaged[i]=true;
        if(page==Page::Gallery && (int(i)/8==fileIndex/8 || int(i)==gallerySingleIndex)) {
            galleryReader.cancel();galleryPage=gallerySingleIndex=-1;dirty=true;
        }
        return;
    }
}

SpeakerOutput audioOut;
AudioFileSourceSD* audioSource=nullptr;
AudioGenerator* decoder=nullptr;
bool audioIsWav=false;
void stopAudio();
#include "MusicControls.h"
void stopAudio() {
    activeCue={};
    audioOut.abort();
    if(decoder) { decoder->stop(); delete decoder; decoder=nullptr; }
    if(audioSource) { audioSource->close(); delete audioSource; audioSource=nullptr; }
    paused=false;
}
void playFile(const String& path) {
    stopAudio(); M5Cardputer.Mic.end(); M5Cardputer.Speaker.begin(); M5Cardputer.Speaker.setVolume(volume);
    audioSource=new AudioFileSourceSD(path.c_str());
    String lower=path; lower.toLowerCase();
    audioIsWav=!lower.endsWith(".mp3");
    if(audioIsWav) decoder=new MusicWav(); else decoder=new MusicMp3();
    musicClockAt=millis();musicElapsed=0;musicProgress=0;musicError=false;
    if(page==Page::Music)musicPath=path;
    if(!decoder->begin(audioSource,&audioOut)) { stopAudio();musicError=true;message("Unsupported or damaged audio"); }
    else message("Playing: "+path.substring(path.lastIndexOf('/')+1));
}
void drainRecording() {
    const int16_t* samples; size_t count;
    while(videoMic.take(samples,count)) {
        recordPeak=0;
        for(size_t i=0;i<count;i++) recordPeak=std::max(recordPeak,abs(int(samples[i])));
        if(!recordWriteFailed) {
            size_t bytes=count*sizeof(int16_t);
            size_t wrote=recordFile.write(reinterpret_cast<const uint8_t*>(samples),bytes);
            recordBytes+=wrote;
            if(wrote!=bytes) recordWriteFailed=true;
        }
        videoMic.release();
    }
    if(videoMic.failed()) recordWriteFailed=true;
}
void finishRecording() {
    if(!recordOn) return;
    videoMic.requestStop();
    uint32_t started=millis();
    while(!videoMic.drained() && millis()-started<1000) { drainRecording(); delay(1); }
    drainRecording();
    if(!videoMic.drained()) recordWriteFailed=true;
    videoMic.end();
    auto h=wavHeader(recordBytes,16000);
    bool ok=!recordWriteFailed && recordBytes && recordFile.seek(0);
    if(ok) ok=recordFile.write(h.data(),h.size())==h.size();
    recordFile.close(); recordOn=false; M5Cardputer.Speaker.begin();
    if(ok) ok=SD.rename((recordPath+".part").c_str(),recordPath.c_str());
    message(ok?"WAV saved - Enter new / P playback":"WAV failed (.part kept)");
}
void startRecording() {
    if(!sdOK) { message("No SD card"); return; }
    stopAudio(); M5Cardputer.Speaker.end();
    recordPath=uniquePath("/Recordings",".wav");
    recordFile=SD.open(recordPath+".part",FILE_WRITE);
    auto h=wavHeader(0,16000);
    if(!recordFile || recordFile.write(h.data(),h.size())!=h.size() || !videoMic.begin()) {
        recordFile.close(); videoMic.end(); M5Cardputer.Speaker.begin(); message("Cannot start WAV or microphone"); return;
    }
    recordBytes=0; recordPeak=0; recordWriteFailed=false; recordStarted=millis(); recordOn=true;
    message("Recording... Enter stops");
}

bool runtimeBusy() {
    return recordOn||videoOn||videoWarming||videoDraining||savePhoto||shotQueued||photoReview||selfTimer.active()
        ||fileServer||(decoder&&decoder->isRunning()&&!paused);
}
const char* cameraLiveLabel() {
    if(cameraNetwork==CameraNetwork::Preparing) return "WAIT";
    if(cameraNetwork==CameraNetwork::Scanning) return "SCAN";
    if(cameraNetwork==CameraNetwork::Connecting) return "JOIN";
    if(cameraNetwork==CameraNetwork::Retry) return "RETRY";
    if(cameraNetwork!=CameraNetwork::Ready) return "OFF";
    if(WiFi.status()!=WL_CONNECTED) return "LOST";
    if(savePhoto||shotQueued) return "SHOT";
    if(photoReview) return "VIEW";
    if(!previewBufferOK) return "MEM";
    if(!previewRate.hasFrame()) return "WAIT";
    return previewRate.stale(millis())?"STALL":"LIVE";
}
void drawRuntimeDiagnostics() {
    screen.setFont(&fonts::Font0);screen.setTextSize(1);
    screen.fillRect(0,52,240,68,TFT_BLACK);screen.setTextColor(TFT_WHITE,TFT_BLACK);screen.setCursor(3,52);
    screen.printf("Free heap: %u\n",ESP.getFreeHeap());
    screen.printf("Largest: %u\n",heap_caps_get_largest_free_block(MALLOC_CAP_8BIT));
    screen.printf("UI buffer: %u bytes / %dbpp\n",unsigned(screen.bufferLength()),screen.getColorDepth());
    screen.printf("%s free (GiB/MiB)\n",sdOK?storageLabel:"NO SD");
    screen.printf("Wi-Fi: %s %ddBm\n",WiFi.status()==WL_CONNECTED?"linked":"off",signalRssi);
    screen.printf("Backlight: %u / 255\n",currentBrightness);uiDirty=true;
}
void runtimeTick() {
    uint32_t now=millis();bool busy=runtimeBusy();
    uint8_t brightness=idleDimmer.tick(now,busy);
    if(brightness!=currentBrightness) {currentBrightness=brightness;lcd.setBrightness(brightness);}
    previewRate.tick(now);
    if(sdOK&&!busy&&((page==Page::Home&&!storageSampled) || (page==Page::Settings&&(!storageSampled||now-storageAt>=60000)))) {
        storageAt=now;storageSampled=true;
        uint64_t total=SD.totalBytes(),used=SD.usedBytes();storageValid=total>0&&used<=total;
        storageFree=storageValid?total-used:0;formatFreeSpace(storageLabel,sizeof(storageLabel),storageValid,storageFree);
    }
    if(now-systemUiAt<1000) return;
    systemUiAt=now;signalRssi=WiFi.status()==WL_CONNECTED?WiFi.RSSI():0;
    if(page==Page::Home||onCameraPage()) dirty=true;
    if(page==Page::Settings&&!dirty) drawRuntimeDiagnostics();
}
CameraGuiState cameraGuiState() {
    bool video=page==Page::Video;
    int shownProfile=(savePhoto||shotQueued)?snapshotProfile:profile;
    int shownZoom=(savePhoto||shotQueued)?snapshotZoom:zoom;
    CameraGuiState state{video?"ORIGINAL":styles[shownProfile],video?"1.0x":zoomNames[shownZoom],status.c_str(),
        video,cameraNetwork==CameraNetwork::Ready&&WiFi.status()==WL_CONNECTED,sdOK,photoSounds&&!video,
        savePhoto||shotQueued||videoWarming||videoDraining,cameraUiError,M5Cardputer.Power.getBatteryLevel(),
        videoAudioSamples/16000,videoCapturedFrames,videoOn&&!videoDraining};
    state.linkLabel=cameraLiveLabel();state.spaceLabel=storageLabel;
    state.exposure=(savePhoto||shotQueued)?snapshotExposure:scrollControl.exposure;
    state.exposureMode=!video && scrollControl.exposureMode;
    state.fpsTenths=previewRate.fpsTenths(millis());state.rssi=signalRssi;
    state.guide=PhotoMaskNames[compositionMask];state.grid=compositionGrid;state.review=photoReview;
    state.timer=selfTimer.remaining(millis());state.timerDelay=SelfTimerSeconds[selfTimerSetting];
    state.showMessage=cameraUiError||state.busy||photoReview||millis()-statusChangedAt<2500;
    if(cameraNetwork==CameraNetwork::Ready&&!previewBufferOK) state.error=true;
    return state;
}
void switchPreviewMode() {
    if(runtimeBusy()) {message("Finish media/timer before changing view");return;}
    previewMode=PreviewMode((int(previewMode)+1)%3);
    message(previewMode==PreviewMode::Panel?"Panel view":previewMode==PreviewMode::FullFit?"Fullscreen FIT - V changes view":"Fullscreen CROP - view only");
    hasPreview=false;canvasFrameValid=true;previewRate.reset(millis());screen.fillScreen(TFT_BLACK);dirty=true;
}
void applyLocalPreview(int x,int y,int w,int h) {
    uint32_t start=micros();
    filterPreviewPixels(static_cast<uint16_t*>(screen.getBuffer()),240,135,x,y,w,h,
        reinterpret_cast<const uint8_t (*)[3]>(previewLut));
    previewLutUs=micros()-start;
}
void flushUi() {
    if(!uiDirty||!screenReady) return;
    uint32_t displayAt=micros();
    if(footerOnlyFlush || photoOnlyFlush) {
        if(footerOnlyFlush) lcd.setClipRect(0,121,240,14);else lcd.setClipRect(10,24,220,88);
        screen.pushSprite(0,0);lcd.clearClipRect();footerOnlyFlush=photoOnlyFlush=false;
    } else if(onCameraPage()&&hasPreview&&!canvasFrameValid&&!savePhoto&&!shotQueued) {
        lcd.setFont(&fonts::Font0);auto state=cameraGuiState();
        if(previewMode==PreviewMode::Panel) drawCameraGui(lcd,state);else drawFullscreenGui(lcd,state);
    } else screen.pushSprite(0,0);
    uiDirty=false;
    if(onCameraPage()&&hasPreview&&millis()-previewReportAt>=2000) {
        previewReportAt=millis();
        Serial.printf("[preview] local=%d wait=%lu render=%lu lut=%lu lcd=%lu us heap=%u\n",previewLocalFrame,
            (unsigned long)previewWaitUs,(unsigned long)previewRenderUs,(unsigned long)previewLutUs,
            (unsigned long)(micros()-displayAt),ESP.getFreeHeap());
    }
}
String scanFailure() {
    int error=lastWifiScanError();
    if(!error) return "Wi-Fi scan timed out";
    char code[16]; snprintf(code,sizeof(code),"0x%04X",error);
    return String("Scan ")+code+" "+esp_err_to_name(error);
}
bool prepareWifiScan() {
    WiFi.setAutoReconnect(false);
    bool ready=WiFi.mode(WIFI_STA);
    WiFi.disconnect(false,false); WiFi.scanDelete();
    if(!ready) {
        wifi_mode_t mode; int error=esp_wifi_get_mode(&mode);
        message(String("Wi-Fi init: ")+esp_err_to_name(error)); return false;
    }
    return true;
}
void scheduleNetworkScan() {
    scanPending=false; scanStarting=prepareWifiScan(); scanPreparedAt=millis(); networkCount=0;
    if(scanStarting) message("Preparing Wi-Fi scan...");
}
void networkScanTick() {
    if(scanStarting && millis()-scanPreparedAt>=250) {
        scanStarting=false;
        int result=WiFi.scanNetworks(true); scanPending=result>=0 || result==WIFI_SCAN_RUNNING;
        message(scanPending?"Scanning Wi-Fi...":scanFailure());
    }
    if(!scanPending) return;
    int count=WiFi.scanComplete();
    if(count>=0) { networkCount=count; scanPending=false; fileIndex=0; message(String(count)+" networks - Enter join"); }
    else if(count==WIFI_SCAN_FAILED) { scanPending=false; networkCount=0; message(scanFailure()); }
}
bool cameraRadioActive=false;
wifi_ps_type_t cameraPreviousSleep=WIFI_PS_MIN_MODEM;
void cameraRadio(bool active) {
    if(active==cameraRadioActive) return;
    if(active) { cameraPreviousSleep=WiFi.getSleep();WiFi.setSleep(WIFI_PS_NONE); }
    else WiFi.setSleep(cameraPreviousSleep);
    cameraRadioActive=active;
}
void startCameraNetwork() {
    legacyCameraNotice=false;
    localPreviewDisabled=false;previewLutStyle=-1;
    cameraRadio(true);
    beginPreviewBuffer();previewRate.reset(millis());
    hasPreview=false;
    camera.cancel();
    scanPending=scanStarting=false;
    if(WiFi.status()==WL_CONNECTED && WiFi.SSID().startsWith(CameraApPrefix)) {
        cameraSSID=WiFi.SSID(); cameraNetwork=CameraNetwork::Ready; camera.resetCapabilities(); message("Camera Wi-Fi ready"); return;
    }
    bool ready=prepareWifiScan(); cameraNetworkAt=millis();
    cameraNetwork=ready?CameraNetwork::Preparing:CameraNetwork::Retry;
    if(ready) message("Preparing camera Wi-Fi...");
}
void leaveCameraNetwork() {
    previewLut=nullptr;previewLutStyle=-1;
    previewLutPending=previewLocalFrame=false;
    if(pendingJobs) {camera.cancel();endPreviewBuffer();return;}
    cameraRadio(false);
    endPreviewBuffer();
    camera.cancel(); cameraNetwork=CameraNetwork::Off; WiFi.disconnect(false,false); WiFi.scanDelete();
    WiFi.setAutoReconnect(true);
    String ssid=prefs.getString("ssid","");
    if(ssid.length()) WiFi.begin(ssid.c_str(),prefs.getString("pass","").c_str());
}
void cameraNetworkTick() {
    if(!onCameraPage() && !((page==Page::Home || page==Page::Gallery) && pendingJobs && !backgroundHeld)) return;
    if(cameraNetwork==CameraNetwork::Preparing && millis()-cameraNetworkAt>=250) {
        int result=WiFi.scanNetworks(true); cameraNetwork=CameraNetwork::Scanning;
        Serial.printf("[camera] scan start=%d SDK=0x%x mode=%d heap=%u\n",result,lastWifiScanError(),int(WiFi.getMode()),ESP.getFreeHeap());
        message("Scanning camera Wi-Fi...");
    }
    if(cameraNetwork==CameraNetwork::Scanning) {
        int count=WiFi.scanComplete();
        if(cameraScanState(count)==CameraScanState::Running) return;
        Serial.printf("[camera] scan result=%d heap=%u\n",count,ESP.getFreeHeap());
        if(cameraScanState(count)==CameraScanState::Failed) {
            cameraNetwork=CameraNetwork::Retry; cameraNetworkAt=millis();
            message(scanFailure(),true); return;
        }
        int best=-1; String paired=prefs.getString("camssid","");
        for(int i=0;i<count;i++) {
            Serial.printf("[camera] AP %d: %s RSSI=%d channel=%d\n",i,WiFi.SSID(i).c_str(),WiFi.RSSI(i),WiFi.channel(i));
            if(WiFi.SSID(i).startsWith(CameraApPrefix)) {
                if(best<0 || WiFi.SSID(i)==paired || (WiFi.SSID(best)!=paired && WiFi.RSSI(i)>WiFi.RSSI(best))) best=i;
            }
        }
        if(best<0) { cameraNetwork=CameraNetwork::Retry; cameraNetworkAt=millis(); message("Camera not found - retrying...",true); }
        else {
            cameraSSID=WiFi.SSID(best); WiFi.scanDelete(); WiFi.begin(cameraSSID.c_str(),CameraPassword);
            cameraNetwork=CameraNetwork::Connecting; cameraNetworkAt=millis(); message("Joining "+cameraSSID);
        }
    } else if(cameraNetwork==CameraNetwork::Connecting) {
        if(WiFi.status()==WL_CONNECTED) {
            cameraNetwork=CameraNetwork::Ready; camera.resetCapabilities(); prefs.putString("camssid",cameraSSID); message("Camera Wi-Fi ready");
            Serial.printf("[camera] connected %s IP=%s RSSI=%d\n",cameraSSID.c_str(),WiFi.localIP().toString().c_str(),WiFi.RSSI());
        } else if(millis()-cameraNetworkAt>10000) {
            cameraNetwork=CameraNetwork::Retry; cameraNetworkAt=millis(); message("Camera connection failed - retrying",true);
        }
    } else if(cameraNetwork==CameraNetwork::Retry && millis()-cameraNetworkAt>5000) startCameraNetwork();
    else if(cameraNetwork==CameraNetwork::Ready && WiFi.status()!=WL_CONNECTED) {
        cameraNetwork=CameraNetwork::Retry; cameraNetworkAt=millis(); message("Camera disconnected - retrying",true);
    }
}
void audioTick() {
    musicTick();
    if(decoder && !paused && decoder->isRunning()) {
        bool running=decoder->loop();
        if(!running || audioOut.failed()) {
            if(!running && !audioOut.failed()) audioOut.stop();
            bool failed=audioOut.failed() || audioOut.samples()<=1 || (audioIsWav?static_cast<MusicWav*>(decoder)->failed():!decoder->isRunning());
            if(page==Page::Music)musicEnded(failed);
            else {stopAudio();message(failed?"Audio output failed":"Playback finished");}
        }
    }
    if(!recordOn) return;
    drainRecording();
    if(recordWriteFailed || recordBytes>256u*1024u*1024u) finishRecording();
}

void send(Type type,const uint8_t* payload=nullptr,size_t n=0,uint32_t id=0) {
    auto p=packet(type,id?id:requestId,payload,n); camera.write(p.data(),p.size());
}
void acknowledge() {} // TCP backpressure replaces serial-link ACKs.
void previewTransportError(const String& why) {
    if(savePhoto || why!="Camera HTTP connection failed") {previewConnectFailures=0;return;}
    if(++previewConnectFailures<3)return;
    previewConnectFailures=0;localPreviewDisabled=false;
    camera.cancel();WiFi.disconnect(false,false);
    cameraNetwork=CameraNetwork::Retry;cameraNetworkAt=millis();
}
void abortImage(const String& why) {
    Serial.printf("[photo-error] id=%lu background=%d reason=%s\n",(unsigned long)requestId,backgroundActive,why.c_str());
    bool failedPhoto=savePhoto;
    if(backgroundActive) {
        uploadFile.close();backgroundJob.state=JobState::Failed;
        backgroundJob.activeMs+=millis()-backgroundAt;++backgroundJob.retries;
        photoJobs.store(backgroundBase,backgroundJob);
        backgroundActive=false;backgroundHeld=true;
    }
    sdBuffered=0;streamingImage=false;
    if(requestPending) send(Type::Cancel);
    imageFile.close(); if(imagePath.endsWith(".part")) SD.remove(imagePath);
    if(localPreviewDisabled) {previewLut=nullptr;previewLutStyle=-1;}
    previewLutPending=false;previewLocalFrame=false;
    requestPending=receivedStart=false; needsEffect=false; savePhoto=false; receiver.reset();
    photoTransferActive=false;
    if(videoOn) stopVideoRequested=true;
    message(failedPhoto && originalSaved?why+" (original kept)":why,true);
    if(failedPhoto) photoSound(PhotoCue::Failed);
}
bool requestImage(bool save,bool high=false) {
    if(requestPending || cameraNetwork!=CameraNetwork::Ready || !cameraTransportOK || jpegCapacity<JpegCapacity) return false;
    requestPending=true; receivedStart=false; savePhoto=save; received=expected=0; imageCRC=0xffffffffu;
    lastPacket=millis(); ++requestId; receiver.reset();sdBuffered=0;sdWriteUs=0;streamingImage=false;
    bool originalVideo=page==Page::Video;
    previewLutPending=previewLocalFrame=false;previewRequestAt=micros();
    if(!save && page==Page::Photo && localPreviewStyle(profile) && !localPreviewDisabled) {
        if(!previewLut) previewLut=previewLutStorage(jpegBuffer,JpegCapacity);
        if(!previewLut) {
            Serial.printf("[preview-lut] fallback: preview buffer unavailable heap=%u\n",ESP.getFreeHeap());
            localPreviewDisabled=true;
        }
        else {
            requestedPreviewStyle=profile;
            if(previewLutStyle!=profile) {
                previewLutPending=true;uint8_t style=profile;send(Type::Lut,&style,1);return true;
            }
            previewLocalFrame=true;
        }
    }
    uint8_t options[]={uint8_t(high?0:(originalVideo?0:profile)),uint8_t(high?0:(originalVideo?0:zoom)),uint8_t(high),0,
        uint8_t(exposureRegister(originalVideo?0:save?snapshotExposure:scrollControl.exposure)),0,0};
    if(previewLocalFrame) options[0]=0;
    put16(options+5,(save?snapshotSettings:captureSettings).bits);
    if(save && !high) { options[0]=snapshotProfile; options[1]=snapshotZoom; options[3]=snapshotMask; }
    send(save?Type::Capture:Type::Preview,options,sizeof(options));
    return true;
}
bool writeVideoChunk(const uint8_t* data,size_t bytes,bool audio) {
    if(videoWriteFailed) return false;
    uint8_t head[8]; memcpy(head,audio?"01wb":"00dc",4); put32(head+4,bytes);
    bool ok=videoFile.write(head,8)==8;
    if(bytes) ok=(videoFile.write(data,bytes)==bytes)&&ok;
    if(bytes&1) ok=(videoFile.write(uint8_t(0))==1)&&ok;
    uint8_t entry[16]; memcpy(entry,head,4); put32(entry+4,!audio && bytes?0x10:0);
    put32(entry+8,4+moviBytes); put32(entry+12,bytes);
    if(ok) ok=videoIndexFile.write(entry,16)==16;
    if(!ok) { videoWriteFailed=true; stopVideoRequested=true; message("AVI stopped: SD write failed"); return false; }
    moviBytes+=8+bytes+(bytes&1); ++videoIndexCount;
    if(audio) videoAudioSamples+=bytes/2; else ++videoFrames;
    if(moviBytes>=128u*1024u*1024u || videoAudioSamples>=16000u*300u) stopVideoRequested=true;
    return true;
}
void finalizeVideo() {
    videoMic.end(); M5Cardputer.Speaker.begin();
    bool ok=!videoWriteFailed && videoCapturedFrames && videoAudioSamples;
    // Empty AVI frames hold the previous image without changing the audio clock.
    uint32_t slots=videoSlotsForAudio(videoAudioSamples,16000,5);
    while(ok && videoFrames<slots) ok=writeVideoChunk(nullptr,0,false);
    uint32_t indexSize=videoIndexCount*16;
    videoIndexFile.close();
    File index=SD.open(videoPath+".idx.part",FILE_READ);
    ok=bool(index)&&index.size()==indexSize&&ok;
    uint8_t header[8]; memcpy(header,"idx1",4); put32(header+4,indexSize);
    if(ok) ok=videoFile.write(header,8)==8;
    uint8_t block[512];
    while(ok && index.available()) {
        int n=index.read(block,sizeof(block));
        if(n<=0 || videoFile.write(block,n)!=size_t(n)) ok=false;
    }
    index.close();
    auto h=aviAudioHeader(320,240,videoFrames,videoAudioSamples,16000,moviBytes,indexSize,videoFrames*200);
    if(ok) ok=videoFile.seek(0) && videoFile.write(h.data(),h.size())==h.size();
    videoFile.close(); SD.remove(videoPath+".idx.part");
    if(ok) ok=SD.rename((videoPath+".part").c_str(),videoPath.c_str());
    videoOn=videoWarming=videoDraining=stopVideoRequested=false;
    message(ok?"AVI + microphone saved":"AVI failed (.part kept)");
}
void startVideo() {
    if(!sdOK || !jpegBuffer || !cameraTransportOK || cameraNetwork!=CameraNetwork::Ready) {
        message("Connect camera Wi-Fi / check SD"); return;
    }
    stopAudio(); stopPhotoSound(); M5Cardputer.Speaker.end();
    videoPath=uniquePath("/Video",".avi");
    videoFile=SD.open(videoPath+".part",FILE_WRITE);
    videoIndexFile=SD.open(videoPath+".idx.part",FILE_WRITE);
    auto h=aviAudioHeader(320,240,0,0,16000,0,0,0);
    if(!videoFile || !videoIndexFile || videoFile.write(h.data(),h.size())!=h.size() || !videoMic.begin()) {
        videoFile.close(); videoIndexFile.close(); videoMic.end(); M5Cardputer.Speaker.begin();
        message("Cannot start AVI or microphone"); return;
    }
    videoOn=false; videoWarming=true; videoDraining=false; stopVideoRequested=false; videoWriteFailed=false;
    moviBytes=videoIndexCount=videoFrames=videoCapturedFrames=videoAudioSamples=0;
    videoMicStarted=millis(); message("Warming microphone...");
}
void videoAudioTick() {
    if(!videoWarming && !videoOn) return;
    const int16_t* data; size_t samples;
    while(videoMic.take(data,samples)) {
        if(videoOn && !videoWriteFailed) writeVideoChunk(reinterpret_cast<const uint8_t*>(data),samples*2,true);
        videoMic.release();
    }
    if(videoMic.failed()) { videoWriteFailed=true; stopVideoRequested=true; message("AVI stopped: microphone overrun"); }
    if(videoWarming && !stopVideoRequested && millis()-videoMicStarted>=1000) {
        videoWarming=false; videoOn=true; videoStarted=millis(); message("REC + MIC - Enter stop");
    }
    if(stopVideoRequested && !videoDraining) {
        videoMic.requestStop(); videoDraining=true; videoDrainAt=millis();
        if(requestPending) abortImage("Stopping video transfer...");
    }
    if(videoDraining) {
        if(videoMic.drained()) finalizeVideo();
        else if(millis()-videoDrainAt>1000) { videoWriteFailed=true; finalizeVideo(); }
    }
}
void saveVideoFrame() {
    if(videoDraining || stopVideoRequested) return;
    if(imageWidth!=320 || imageHeight!=240) { videoWriteFailed=true; stopVideoRequested=true; message("Invalid video dimensions"); return; }
    uint32_t slot=videoSlotForAudio(videoAudioSamples,16000,5);
    if(videoFrames>slot) return; // do not let network FPS speed up the recording
    while(videoFrames<slot && !videoWriteFailed) writeVideoChunk(nullptr,0,false);
    if(writeVideoChunk(jpegBuffer,received,false)) ++videoCapturedFrames;
}
Crop galleryCrop(const String& path,bool& waiting,uint32_t& signature);
bool drawPhotoFile(const String& path,PhotoRect rect,bool* waitingOut=nullptr) {
    bool waiting=false;uint32_t signature;auto crop=galleryCrop(path,waiting,signature);
    if(waitingOut)*waitingOut=waiting;
    return galleryReader.begin(path,rect,crop,false,signature,jpegBuffer?jpegBuffer+SdWriteBufferBytes:nullptr);
}

void startPhotoReview(const String& path) {
    if(page!=Page::Photo) return;
    auto viewport=previewViewport(previewMode);
    PhotoRect rect{viewport.x,viewport.y,viewport.w,viewport.h};
    if(drawPhotoFile(path,rect)) {
        photoReview=true; photoReviewStarted=millis(); hasPreview=true;canvasFrameValid=true;
        message("Saved - Enter returns to live view");
    } else { hasPreview=false; message("Saved - review unavailable"); }
}
void queuePhoto() {
    if(!sdOK || !cameraTransportOK || cameraNetwork!=CameraNetwork::Ready || WiFi.status()!=WL_CONNECTED || savePhoto || shotQueued) {
        message(!sdOK?"No SD card":cameraNetwork!=CameraNetwork::Ready?"Camera not connected":"Photo busy / transport unavailable");
        if(!savePhoto && !shotQueued) photoSound(PhotoCue::Failed);
        return;
    }
    deferShot=camera.deferredCapability()==1;
    if(!photoJobs.ready() || ((profile||zoom||compositionMask) && photoJobs.full()) || !canQueuePhoto(pendingJobs,profile||zoom||compositionMask)) {message(photoJobs.scanning()?"Recovering SD queue...":"FX queue full (32) - process first",true);return;}
    photoBase=uniquePath("/DCIM",""); snapshotProfile=profile; snapshotZoom=zoom; snapshotMask=compositionMask; snapshotExposure=scrollControl.exposure; snapshotSettings=captureSettings;
    photoProgress={};photoStarted=millis();photoTransferMs=0;photoTransferActive=false;photoTimingAvailable=false;
    originalPhotoBytes=originalPhotoCRC=totalPhotoWriteUs=0;
    originalSaved=false; shotQueued=true; photoSound(PhotoCue::Shutter); message("Photo queued...");
}
void photoInteractionTick() {
    if(page!=Page::Photo) return;
    if(photoReview && galleryReader.active()){photoReviewStarted=millis();return;}
    if(photoReview && !photoReviewActive(millis(),photoReviewStarted)) {
        photoReview=false;message("Live view - G grid / M frame / T timer");
    }
    if(!selfTimer.active()) return;
    if(cameraNetwork!=CameraNetwork::Ready || WiFi.status()!=WL_CONNECTED) {
        selfTimer.cancel();stopPhotoSound();message("Camera disconnected - timer cancelled",true);return;
    }
    int left=selfTimer.poll(millis());
    if(left<0) return;
    if(!left) { queuePhoto(); return; }
    photoSound(left<=3?PhotoCue::CountdownNear:PhotoCue::Countdown);
    message(String("Self timer ")+String(left)+"s - Enter cancels");
}
bool galleryChecked(const String& path) {
    auto it=std::find(files.begin(),files.end(),path);if(it==files.end())return false;
    auto id=galleryId(it-files.begin());return std::find(gallerySelected.begin(),gallerySelected.end(),id)!=gallerySelected.end();
}
void galleryToggle() {
    if(files.empty() || deleteBatch.held())return;
    String id=galleryId(fileIndex);auto it=std::find(gallerySelected.begin(),gallerySelected.end(),id);
    if(it==gallerySelected.end())gallerySelected.push_back(id);else gallerySelected.erase(it);dirty=true;
}
void gallerySelectPage() {
    bool all=true;int first=fileIndex/8*8,end=std::min(first+8,int(files.size()));
    for(int i=first;i<end;++i)all=all&&galleryChecked(files[i]);
    for(int i=first;i<end;++i){String id=galleryId(i);auto it=std::find(gallerySelected.begin(),gallerySelected.end(),id);
        if(all){if(it!=gallerySelected.end())gallerySelected.erase(it);}else if(it==gallerySelected.end())gallerySelected.push_back(id);}
    dirty=true;
}
void beginGalleryDelete() {
    if(files.empty() || deleteBatch.held() || originalCleanup.active())return;
    if(galleryMulti && gallerySelected.empty()){message("Select photos first");return;}
    galleryDeletePath=files[fileIndex];galleryDeleteOpen=true;galleryDeleteFailed=false;galleryReader.cancel();dirty=true;
}
void cancelGalleryDelete() {
    galleryDeleteOpen=galleryDeleteFailed=false;galleryDeletePath="";galleryPage=gallerySingleIndex=-1;dirty=true;
}
void confirmGalleryDelete() {
    if(!galleryDeleteOpen)return;
    std::vector<String> selection=galleryMulti?std::move(gallerySelected):std::vector<String>{galleryId(fileIndex)};
    stopSelectedBackground(selection);
    bool ok=deleteBatch.begin(std::move(selection));cancelGalleryDelete();message(ok?"Deleting / Q pauses":"Delete journal failed",!ok);
}
Crop galleryCrop(const String& path,bool& waiting,uint32_t& signature) {
    PhotoJob job;waiting=false;signature=0;Crop crop{};
    if(!photoJobs.load(captureId(path),job))return crop;
    signature=path.endsWith("_FX.jpg")?job.fxCRC:job.sourceCRC;
    waiting=path.endsWith("_ORIG.jpg") && job.state!=JobState::Done;
    if(!waiting)return crop;
    crop=photoCrop(job.sourceWidth,job.sourceHeight,job.zoom,job.mask);
    if(isGameBoyStyle(job.style)) {
        crop=centerCrop((job.sourceWidth+7)/8,(job.sourceHeight+7)/8,job.zoom);
        if(crop.w*112>crop.h*128){int w=crop.h*128/112;crop.x+=(crop.w-w)/2;crop.w=w;}
        else {int h=crop.w*112/128;crop.y+=(crop.h-h)/2;crop.h=h;}
        auto logical=photoCrop(128,112,0,job.mask);
        int x=crop.x+logical.x*crop.w/128,y=crop.y+logical.y*crop.h/112;
        int right=crop.x+(logical.x+logical.w)*crop.w/128,bottom=crop.y+(logical.y+logical.h)*crop.h/112;
        crop={x*8,y*8,(right-x)*8,(bottom-y)*8};
    }
    signature^=crc32(reinterpret_cast<const uint8_t*>(&crop),sizeof(crop));return crop;
}
bool startGalleryImage(int index,PhotoRect rect,bool thumb,bool& waiting) {
    uint32_t signature;auto crop=galleryCrop(files[index],waiting,signature);
    return galleryReader.begin(files[index],rect,crop,thumb,signature,jpegBuffer?jpegBuffer+SdWriteBufferBytes:nullptr);
}
void drawGallery() {
    if(originalCleanup.state!=OriginalCleanup::Idle) {
        screen.fillScreen(CameraGuiBackground);screen.setTextColor(CameraGuiText,CameraGuiBackground);screen.setTextSize(1);screen.setCursor(6,12);
        screen.print("CLEAN VERIFIED OLD ORIGINALS");screen.setCursor(6,36);
        screen.printf("Eligible %u  %llu KiB",originalCleanup.count(),originalCleanup.reclaim/1024);
        screen.setCursor(6,57);screen.printf("Cleaned %u  skipped %u  failed %u",originalCleanup.cleaned,originalCleanup.skipped,originalCleanup.failed);
        footer(originalCleanup.state==OriginalCleanup::Confirm?"Enter clean  Q cancel":originalCleanup.state==OriginalCleanup::Finished?"Q close":"Checking / cleaning... Q stops");return;
    }
    if(galleryDeleteOpen) {
        screen.fillScreen(CameraGuiBackground);screen.setFont(&fonts::Font0);screen.setTextSize(1);
        screen.setTextColor(CameraGuiAmber,CameraGuiBackground);screen.setCursor(12,14);screen.printf("DELETE %u PHOTO(S)?",unsigned(galleryMulti?gallerySelected.size():1));
        screen.setTextColor(CameraGuiText,CameraGuiBackground);screen.setCursor(12,40);screen.print("Original + FX + settings + cache");
        screen.setCursor(12,65);screen.print("This cannot be undone.");
        footer("Enter DELETE  Q / ` cancel");return;
    }
    if(!galleryGrid) {
        if(gallerySingleIndex!=fileIndex) {
            galleryReader.cancel();screen.fillScreen(TFT_BLACK);gallerySingleIndex=fileIndex;gallerySinglePending=false;
            if(!files.empty())startGalleryImage(fileIndex,{0,0,240,120},false,gallerySinglePending);
        }
        footer("Enter grid  D delete  , / next");return;
    }
    gallerySingleIndex=-1;int group=fileIndex/8;
    if(galleryPage!=group) {
        galleryReader.cancel();galleryPage=group;galleryThumbNext=group*8;galleryThumbEnd=std::min(int(files.size()),group*8+8);galleryThumbAt=millis()+100;
        screen.fillScreen(CameraGuiBackground);screen.setFont(&fonts::Font0);screen.setTextSize(1);
        screen.setTextColor(CameraGuiText,CameraGuiBackground);screen.setCursor(4,4);
        screen.printf("%s %d/%d  %u/200 loaded",galleryMulti?"SELECT":"GALLERY",group+1,std::max(1,(int(files.size())+7)/8),unsigned(files.size()));
        for(int i=0;i<8;++i){auto r=galleryTile(i);screen.fillRect(r.x,r.y,r.w,r.h,CameraGuiPanel);int index=group*8+i;
            if(index<int(files.size())){screen.setCursor(r.x+4,r.y+33);screen.printf("%s %03d",files[index].endsWith("_FX.jpg")?"FX":"IMG",index+1);}}
        if(files.empty()){screen.setCursor(80,57);screen.print(listDirectory?"Loading...":"No photos");}
    }
    for(int i=0;i<8;++i){auto r=galleryTile(i);int index=group*8+i;
        screen.drawRect(r.x,r.y,r.w,r.h,index==fileIndex&&!files.empty()?CameraGuiGreen:CameraGuiMuted);
        if(galleryMulti && index<int(files.size())){screen.fillRect(r.x+r.w-11,r.y+2,9,9,galleryChecked(files[index])?CameraGuiAmber:CameraGuiPanel);}}
    if(deleteBatch.held())footer(String("Delete ")+deleteBatch.completed+" / "+deleteBatch.count()+" Q pause R retry");
    else footer(galleryMulti?String("A page  D delete  B exit  #")+gallerySelected.size():"B select  C clean  Enter view  D del");
}
void galleryTick() {
    if(page!=Page::Gallery || galleryDeleteOpen || originalCleanup.state!=OriginalCleanup::Idle)return;
    if(galleryReader.active()){galleryReader.step();if(millis()-galleryThumbAt>=100 || !galleryReader.active()){footerOnlyFlush=photoOnlyFlush=false;uiDirty=true;galleryThumbAt=millis();}return;}
    if(!galleryGrid || galleryThumbNext>=galleryThumbEnd || int32_t(millis()-galleryThumbAt)<0)return;
    int index=galleryThumbNext++;if(index>=int(files.size()))return;
    auto tile=galleryTile(index%8);bool waiting=false;
    bool ok=startGalleryImage(index,{tile.x+3,tile.y+2,tile.w-6,29},true,waiting);
    if(!ok){screen.setTextColor(CameraGuiAmber,CameraGuiPanel);screen.setCursor(tile.x+4,tile.y+12);screen.print("NO JPEG");}
    if(waiting){screen.fillRect(tile.x+3,tile.y+32,tile.w-6,9,CameraGuiPanel);screen.setTextColor(CameraGuiAmber,CameraGuiPanel);screen.setCursor(tile.x+4,tile.y+33);screen.printf("WAIT %03d",index+1);}
    footerOnlyFlush=photoOnlyFlush=false;uiDirty=true;
}
void maintenanceTick() {
    uint32_t started=micros();size_t bytes=0;
    // Network consumption has already run. Never reuse scratch during preview.
    while(micros()-started<4000 && bytes<32768) {
        uint32_t before=micros();const char* task="idle";
        if(deleteBatch.busy()) {
            task="delete";deleteBatch.step(photoJobs);
            if(deleteBatch.changed.length()) {
                const auto id=deleteBatch.changed;
                String cursor=files.empty()?String(""):files[fileIndex];
                for(unsigned i=0;i<files.size();)if(matchesCapture(files[i],id)) {
                    files.erase(files.begin()+i);for(unsigned k=i;k<files.size();++k)galleryManaged[k]=galleryManaged[k+1];
                } else ++i;
                auto position=std::find(files.begin(),files.end(),cursor);if(position!=files.end())fileIndex=position-files.begin();
                gallerySelected.erase(std::remove(gallerySelected.begin(),gallerySelected.end(),id),gallerySelected.end());
                fileIndex=std::min(fileIndex,std::max(0,int(files.size())-1));galleryReader.cancel();galleryPage=gallerySingleIndex=-1;dirty=true;
            }
        } else if(photoReview && galleryReader.active() && page==Page::Photo) {task="review-mcu";galleryReader.step();bytes+=512;if(millis()-galleryThumbAt>=100||!galleryReader.active()){galleryThumbAt=millis();footerOnlyFlush=photoOnlyFlush=false;uiDirty=true;}}
        else if(!requestPending && !savePhoto && jpegBuffer && photoJobs.scanning()) {
            task="queue-recovery";photoJobs.recoveryStep(jpegBuffer+MaintenanceScratchOffset,SdWriteBufferBytes);bytes+=SdWriteBufferBytes;
        } else if((page==Page::Home||page==Page::Gallery) && originalCleanup.active() && originalCleanup.state!=OriginalCleanup::Confirm && jpegBuffer) {
            task="original-cleanup";originalCleanup.step(photoJobs,jpegBuffer+MaintenanceScratchOffset,SdWriteBufferBytes);bytes+=SdWriteBufferBytes;
            if(originalCleanup.state==OriginalCleanup::Confirm||originalCleanup.state==OriginalCleanup::Finished)dirty=true;
        } else if(listDirectory && (page==Page::Gallery || page==Page::Music || page==Page::Recorder)) {task="directory";listStep();}
        else if(queueRetry && !backgroundActive) {task="queue-retry";backgroundHeld=!photoJobs.retryFailed();queueRetry=!backgroundHeld && photoJobs.hasFailed();}
        else if(page==Page::Gallery && !dirty) {task="jpeg-mcu";galleryTick();bytes+=512;}
        else break;
        uint32_t elapsed=micros()-before;if(elapsed>4000)Serial.printf("[sd-stall] task=%s us=%lu\n",task,(unsigned long)elapsed);
        if(!strcmp(task,"jpeg-mcu") && !galleryReader.active())break;
        if(!strcmp(task,"delete") && !deleteBatch.busy()){dirty=true;message(deleteBatch.held()?"Delete paused / R retries":"Deletion complete",deleteBatch.failed);}
    }
    static uint32_t cleanupUiAt=0;
    if(originalCleanup.active() && millis()-cleanupUiAt>=250){cleanupUiAt=millis();dirty=true;}
    if(photoJobs.needsRescan() && (page==Page::Home||page==Page::Gallery))photoJobs.beginRecovery();
    pendingJobs=photoJobs.count();
}
#include "BackgroundJobs.h"
void stopSelectedBackground(const std::vector<String>& selection) {
    if(std::find(selection.begin(),selection.end(),backgroundBase)==selection.end())return;
    pauseBackground();fxRecoveryFile.close();finalizeStage=0;
}

void cameraTick() {
    cameraNetworkTick();
    uint32_t drainAt=micros();size_t budget=32768;
    while(budget && micros()-drainAt<4000 && camera.next(receiver)) {
        budget-=std::min(budget,receiver.size()+20);
        if(!requestPending || receiver.id()!=requestId) continue;
        lastPacket=millis(); auto p=receiver.data(); auto n=receiver.size();
        if(receiver.type()==Type::Error) {
            String why(reinterpret_cast<const char*>(p),n);
            if(previewLutPending) localPreviewDisabled=true;
            previewTransportError(why);abortImage(why);break;
        }
        if(receiver.type()==Type::Progress) {
            if(savePhoto && decodePhotoProgress(p,n,photoProgress)) {
                if(wantEffect && photoProgress.stage!=PhotoStage::Capture) photoTimingAvailable=true;
                progressUiDirty=true;
            }
            continue;
        }
        if(((receiver.type()==Type::Start && n==8) || (backgroundActive && receiver.type()==Type::StreamStart && n==4)) && !receivedStart) {
            previewConnectFailures=0;
            streamingImage=receiver.type()==Type::StreamStart;
            expected=streamingImage?CameraMaxTransferJpeg:get32(p);
            auto dimensions=p+(streamingImage?0:4);
            imageWidth=dimensions[0]|dimensions[1]<<8;imageHeight=dimensions[2]|dimensions[3]<<8;
            if(!expected || expected>CameraMaxTransferJpeg || (!savePhoto && (!jpegBuffer || expected>JpegCapacity))) {
                Serial.printf("[image-limit] bytes=%lu size=%ux%u buffer=%p capacity=%u save=%d lut=%d local=%d heap=%u largest=%u\n",(unsigned long)expected,imageWidth,imageHeight,jpegBuffer,unsigned(JpegCapacity),savePhoto,previewLutPending,previewLocalFrame,ESP.getFreeHeap(),heap_caps_get_largest_free_block(MALLOC_CAP_8BIT));
                abortImage("Image exceeds memory/size limit"); break;
            }
            if(!savePhoto && !previewLutPending && previewLut && expected>JpegCapacity-PreviewLutBytes) {
                previewLutStyle=-1;
                if(previewLocalFrame) {localPreviewDisabled=true;abortImage("Preview JPEG too large for LUT; retrying");break;}
            }
            if(previewLutPending && (expected!=PreviewLutBytes || imageWidth!=17 || imageHeight!=289)) {
                localPreviewDisabled=true;abortImage("Invalid preview LUT");break;
            }
            if(savePhoto) {
                photoTransferAt=millis();photoTransferActive=true;photoProgress.stage=PhotoStage::Transfer;photoProgress.percent=0;
                imagePath=photoBase+(wantEffect?"_FX.jpg.part":"_ORIG.jpg.part"); imageFile=SD.open(imagePath,FILE_WRITE);
                if(!imageFile) { abortImage("Cannot create photo file"); break; }
            }
            receivedStart=true; acknowledge();
        } else if(receiver.type()==Type::Data && receivedStart && n>4) {
            size_t count=n-4;
            if(get32(p)!=received || count>expected-received) { abortImage("Image sequence error"); break; }
            if(savePhoto) {
                if(!bufferPhotoBytes(p+4,count)) { abortImage("Photo SD write error"); break; }
            } else memcpy(jpegBuffer+received,p+4,count);
            imageCRC=crcUpdate(imageCRC,p+4,count); received+=count; acknowledge();
        } else if(receivedStart && ((!streamingImage && receiver.type()==Type::End && n==4) || (streamingImage && receiver.type()==Type::StreamEnd && n==8))) {
            if(streamingImage) expected=get32(p);
            if(!expected || received!=expected || get32(p+(streamingImage?4:0))!=~imageCRC) { if(previewLutPending) localPreviewDisabled=true;abortImage("Image checksum mismatch"); break; }
            requestPending=false; receivedStart=false;camera.finish();
            if(previewLutPending) {
                memcpy(previewLut,jpegBuffer,PreviewLutBytes);previewLutStyle=requestedPreviewStyle;previewLutPending=false;continue;
            }
            if(savePhoto) {
                if(!flushPhotoBytes()) {abortImage("Photo SD flush error");break;}
                imageFile.close(); String finalName=imagePath.substring(0,imagePath.length()-5);
                PhotoJob job;bool queued=false;
                if(needsEffect && !wantEffect && deferShot && !backgroundActive) {
                    job.sourceBytes=received;job.sourceCRC=~imageCRC;
                    job.sourceWidth=imageWidth;job.sourceHeight=imageHeight;
                    job.style=snapshotProfile;job.zoom=snapshotZoom;job.mask=snapshotMask;job.config=snapshotSettings.bits;
                    job.queuedTick=millis();job.bootToken=bootToken;
                    job.exposure=snapshotExposure+3;job.readyMs=millis()-photoStarted;job.downloadMs=photoTransferMs+millis()-photoTransferAt;job.sdWriteMs=sdWriteUs/1000;
                    time_t now=time(nullptr);job.createdEpoch=now>1700000000?uint32_t(now):0;
                    queued=photoJobs.store(photoBase,job);
                }
                if(backgroundActive) {
                    backgroundJob.fxBytes=received;backgroundJob.fxCRC=~imageCRC;
                    if(!photoJobs.store(backgroundBase,backgroundJob)) {abortImage("FX commit record failed");break;}
                }
                if(!SD.rename(imagePath,finalName)) { abortImage("Photo rename failed"); break; }
                photoTransferMs+=millis()-photoTransferAt;photoTransferActive=false;
                if(backgroundActive) {
                    if(!finishBackground()) abortImage("FX metadata failed; retry with R");
                    break;
                }
                totalPhotoWriteUs+=sdWriteUs;
                if(!wantEffect) {galleryListDirty=true;originalSaved=true;originalPhotoBytes=received;originalPhotoCRC=~imageCRC;}
                if(needsEffect && !wantEffect && deferShot) {
                    bool recipe=queued && saveRecipe(photoBase,job);
                    pendingJobs=photoJobs.count();queueWaitAt=millis();
                    savePhoto=needsEffect=wantEffect=photoReview=false;hasPreview=false;
                    Serial.printf("[photo-ready] %s bytes=%lu quality=%u transfer_sd=%lu sd_write=%lu ready=%lu pending=%u heap=%u\n",photoBase.c_str(),(unsigned long)received,snapshotSettings.photoQuality(),(unsigned long)photoTransferMs,(unsigned long)(sdWriteUs/1000),(unsigned long)(millis()-photoStarted),pendingJobs,ESP.getFreeHeap());
                    photoSound(queued?PhotoCue::Saved:PhotoCue::Failed);
                    message(!queued?"Original kept; queue save failed":!recipe?"FX queued; metadata needs repair":"Original saved / FX pending",!queued||!recipe);
                    break;
                }
                if(needsEffect && !wantEffect) {
                    wantEffect=true;photoProgress.stage=PhotoStage::Process;photoProgress.percent=255;message("Processing full-size FX...");
                    if(!requestImage(true,false)) abortImage("Camera disconnected before FX");
                    break;
                }
                PhotoJob completed;completed.state=JobState::Done;completed.retention=needsEffect?1:2;
                completed.sourceBytes=originalPhotoBytes;completed.sourceCRC=originalPhotoCRC;
                completed.style=snapshotProfile;completed.zoom=snapshotZoom;completed.mask=snapshotMask;completed.config=snapshotSettings.bits;completed.exposure=snapshotExposure+3;
                completed.fxBytes=needsEffect?received:0;completed.fxCRC=needsEffect?~imageCRC:0;
                completed.readyMs=millis()-photoStarted;completed.decodeMs=photoProgress.decodeMs;completed.filterMs=photoProgress.filterMs;completed.encodeMs=photoProgress.encodeMs;
                completed.downloadMs=photoTransferMs;completed.sdWriteMs=totalPhotoWriteUs/1000;
                bool recordOK=photoJobs.store(photoBase,completed) && saveRecipe(photoBase,completed);
                if(!recordOK){savePhoto=false;message("Photo saved / metadata retry needed",true);break;}
                char timing[128];
                savePhoto=false;
                photoSound(PhotoCue::Saved);
                startPhotoReview(finalName);
                if(photoReview&&needsEffect&&photoTimingAvailable) {
                    snprintf(timing,sizeof(timing),"Saved D%lu.%lu F%lu.%lu J%lu.%lu T%lu.%lus",
                        (unsigned long)(photoProgress.decodeMs/1000),(unsigned long)(photoProgress.decodeMs/100%10),
                        (unsigned long)(photoProgress.filterMs/1000),(unsigned long)(photoProgress.filterMs/100%10),
                        (unsigned long)(photoProgress.encodeMs/1000),(unsigned long)(photoProgress.encodeMs/100%10),
                        (unsigned long)(photoTransferMs/1000),(unsigned long)(photoTransferMs/100%10));message(timing);
                } else if(photoReview) message(needsEffect?"Original + FX saved":"5MP original saved");needsEffect=false;
            } else {
                if(previewLocalFrame && requestedPreviewStyle!=profile) continue;
                if((page==Page::Photo || page==Page::Video) && imageWidth && imageHeight && previewBufferOK) {
                    previewWaitUs=micros()-previewRequestAt;uint32_t renderAt=micros();previewLutUs=0;
                    auto hud=cameraGuiState();canvasFrameValid=false;
                    bool rendered=renderBufferedPreview(previewCanvas,jpegBuffer,received,imageWidth,imageHeight,
                        page==Page::Photo,compositionMask,compositionGrid,selfTimer.remaining(millis()),previewMode,&hud,false,previewLocalFrame?applyLocalPreview:nullptr);
                    previewRenderUs=micros()-renderAt;
                    if(rendered) {
                        hasPreview=true;canvasFrameValid=true;previewRate.frame(millis());uiDirty=true;
                        if(status=="Preview JPEG decode failed") message("Preview recovered");
                    } else message("Preview JPEG decode failed",true);
                }
                if(videoOn) saveVideoFrame();
            }
        }
    }
    if(savePhoto&&millis()-photoUiAt>=250) {photoUiAt=millis();progressUiDirty=true;}
    if(requestPending && millis()-lastPacket>(savePhoto&&wantEffect?CameraFxTimeoutMs+5000:20000)) { if(previewLutPending) localPreviewDisabled=true;abortImage("Camera Wi-Fi transfer timeout"); if(videoOn) stopVideoRequested=true; }
    if(videoDraining || stopVideoRequested || photoReview || backgroundActive) return;
    if(onCameraPage() && camera.deferredCapability()==0 && !legacyCameraNotice) {
        legacyCameraNotice=true;message("Old camera: sync FX / update CamS3");
    }
    if(cameraNetwork==CameraNetwork::Ready && !requestPending && !shotQueued && camera.deferredCapability()<0) {
        if(camera.capabilityPending()) return;
        if(camera.queryCapabilities()) return;
    }
    if(shotQueued && !requestPending) {
        shotQueued=false; wantEffect=false; needsEffect=snapshotProfile||snapshotZoom||snapshotMask;
        if(cameraNetwork!=CameraNetwork::Ready) { needsEffect=false; photoSound(PhotoCue::Failed); message("Camera disconnected - shot cancelled"); return; }
        message("Saving 5MP original...");
        if(!requestImage(true,true)) { photoSound(PhotoCue::Failed); message("Camera unavailable - shot cancelled"); }
        return;
    }
    if(onCameraPage() && !photoJobs.scanning() && !captureSettingsOpen && cameraNetwork==CameraNetwork::Ready && !requestPending && !savePhoto && millis()-lastPreview>previewIntervalMs(videoOn||videoWarming) && !stopVideoRequested && !videoDraining) {
        lastPreview=millis(); requestImage(false);
    }
}

bool readScroll(uint8_t reg,uint8_t* p,uint8_t n) {
    // User wiring: PaHub v2.1 at 0x70, Scroll on the labelled channel 3.
    // With no hub present, keep supporting a directly connected Scroll.
    if(M5Cardputer.Ex_I2C.scanID(0x70,100000)) {
        if(!M5Cardputer.Ex_I2C.start(0x70,false,100000)) return false;
        bool selected=M5Cardputer.Ex_I2C.write(uint8_t(1u<<3));
        bool stopped=M5Cardputer.Ex_I2C.stop();
        if(!selected || !stopped) return false;
    }
    bool ok=M5Cardputer.Ex_I2C.readRegister(0x40,reg,p,n,100000);
    static uint32_t logged=0;
    if(millis()-logged>=2000) {
        logged=millis();Serial.printf("[scroll] reg=%02x ok=%d value=%u port=%d sda=%d scl=%d\n",reg,ok,ok?p[0]:0,M5Cardputer.Ex_I2C.getPort(),M5Cardputer.Ex_I2C.getSDA(),M5Cardputer.Ex_I2C.getSCL());
    }
    return ok;
}
void closeCaptureSettings() {
    captureSettingsOpen=captureSettingsEdit=false;
    modeCardsOpen=false;modeCards.cancel();
    if(captureSettings.bits!=savedCaptureSettings) {
        if(prefs.putUShort("camcfg",captureSettings.bits)) savedCaptureSettings=captureSettings.bits;
        else message("Settings save failed",true);
    }
    hasPreview=false;canvasFrameValid=true;screen.fillScreen(TFT_BLACK);dirty=true;
}
int modeCardValue() {
    switch(modeCards.category) {
    case 0:return profile;
    case 1:return captureSettings.photoQuality();
    case 2:return scrollControl.exposure+3;
    case 3:return captureSettings.wb();
    default:return compositionMask;
    }
}
void applyModeCard() {
    int value=modeCards.value;
    switch(modeCards.category) {
    case 0:profile=value;break;
    case 1:captureSettings.bits=(captureSettings.bits&~uint16_t(3u<<3))|(value<<3);break;
    case 2:scrollControl.exposure=value-3;break;
    case 3:captureSettings.bits=(captureSettings.bits&~uint16_t(7))|value;break;
    case 4:compositionMask=value;break;
    }
    closeCaptureSettings();
}
void captureSettingsClick() {
    if(modeCardsOpen) {
        if(modeCards.editing) applyModeCard();else modeCards.begin(modeCardValue());
        dirty=true;return;
    }
    if(captureSettingsRow==5) closeCaptureSettings();
    else {captureSettingsEdit=!captureSettingsEdit;dirty=true;}
}
void drawCaptureSettings() {
    if(modeCardsOpen) {
        int value=modeCards.editing?modeCards.value:modeCardValue();
        const char* quality[]={"High","Normal","Low"};
        const char* wb[]={"Auto","Sunny","Office","Cloudy","Home"};
        char exposure[8];snprintf(exposure,sizeof(exposure),"%+d",value-3);
        const char* label=modeCards.category==0?styles[value]:modeCards.category==1?quality[value]:
            modeCards.category==2?exposure:modeCards.category==3?wb[value]:PhotoMaskNames[value];
        drawModeCards(screen,modeCards,label);return;
    }
    const char* labels[]={"White balance","Preview JPEG","Photo JPEG","Mirror","Flip","Back"};
    const char* wb[]={"Auto","Sunny","Office","Cloudy","Home"};
    const char* quality[]={"High","Normal","Low"};
    const char* values[]={wb[captureSettings.wb()],quality[captureSettings.previewQuality()],quality[captureSettings.photoQuality()],captureSettings.mirror()?"ON":"OFF",captureSettings.flip()?"ON":"OFF",""};
    screen.fillScreen(TFT_BLACK);screen.setTextSize(1);screen.setTextColor(CameraGuiText,TFT_BLACK);
    screen.setCursor(4,3);screen.print("CAPTURE SETTINGS / S back");
    for(int i=0;i<6;i++) {
        bool selected=i==captureSettingsRow;int y=20+i*17;
        screen.fillRect(2,y-2,236,16,selected?CameraGuiPanel:TFT_BLACK);
        screen.setTextColor(selected?CameraGuiAmber:CameraGuiText,selected?CameraGuiPanel:TFT_BLACK);
        screen.setCursor(5,y);screen.printf("%c %s",selected&&captureSettingsEdit?'*':' ',labels[i]);
        screen.setCursor(158,y);screen.print(values[i]);
    }
    screen.setTextColor(CameraGuiMuted,TFT_BLACK);screen.setCursor(4,125);screen.print("Wheel select / click edit");
}
void move(int delta) {
    if(galleryDeleteOpen)return;
    if(captureSettingsOpen) {
        if(modeCardsOpen) {modeCards.turn(delta);dirty=true;return;}
        if(captureSettingsEdit) captureSettings.adjust(captureSettingsRow,delta);
        else captureSettingsRow=(captureSettingsRow+(delta>0?1:5))%6;
        dirty=true;return;
    }
    if(page==Page::Home) { selected=(selected+delta+8)%8;homeNeedsFullDraw=true; }
    else if(page==Page::Photo) { if(selfTimer.active()||photoReview||savePhoto||shotQueued) return; zoom=zoomStep(zoom,delta); }
    else if(page==Page::Gallery || page==Page::Music) {
        if(!files.empty()) {
            fileIndex=(fileIndex+delta+int(files.size()))%files.size();
            if(page==Page::Music && !musicList && decoder) playFile(files[fileIndex]);
        }
    } else if(page==Page::Network && !passwordEntry && networkCount>0) fileIndex=(fileIndex+delta+networkCount)%networkCount;
    dirty=true;
}
void enterPage();
void scrollTick() {
    static uint32_t last=0; static bool down=false;
    if(millis()-last<30) return; last=millis();
    uint8_t enc[2],button;
    if(!readScroll(0x50,enc,2) || !readScroll(0x20,&button,1)) return;
    int16_t delta=int16_t(enc[0]|uint16_t(enc[1])<<8);
    if(delta || (button==0)!=down) Serial.printf("[scroll-event] delta=%d button=%u\n",delta,button);
    if(delta) {
        idleDimmer.activity(millis());
        int direction=delta>0?1:-1;
        if(galleryDeleteOpen || originalCleanup.state!=OriginalCleanup::Idle) {}
        else if(captureSettingsOpen) move(direction);
        else if(page==Page::Gallery && galleryGrid) {fileIndex=galleryPageIndex(fileIndex,direction,int(files.size()));dirty=true;}
        else if(page==Page::Music) musicVolume(direction);
        else if(page==Page::Photo) {
            scrollControl.turn(direction,zoom,selfTimer.active()||photoReview||savePhoto||shotQueued); dirty=true;
        } else move(direction);
    }
    bool pressed=button==0;
    if(pressed && !down) {
        idleDimmer.activity(millis());
        if(galleryDeleteOpen || originalCleanup.state!=OriginalCleanup::Idle) {}
        else if(captureSettingsOpen) captureSettingsClick();
        else if(page==Page::Photo) {
            scrollControl.click(selfTimer.active()||photoReview||savePhoto||shotQueued); dirty=true;
        }
        else if(page==Page::Music) musicToggle();
        else if(page==Page::Home) enterPage();
        else if(page==Page::Gallery && !files.empty()) {if(galleryMulti&&galleryGrid)galleryToggle();else {galleryGrid=!galleryGrid;galleryPage=-1;dirty=true;} }
    }
    down=pressed;
}
bool allowedPath(const String& p) {
    String lower=p; lower.toLowerCase();
    return p.length()<160 && p.indexOf("..")<0 && p.indexOf('\\')<0 &&
        (p.startsWith("/DCIM/") || p.startsWith("/Music/") || p.startsWith("/Recordings/") || p.startsWith("/Video/")) && !lower.endsWith(".part");
}
bool allowedPhotoPath(const String& p) {
    String lower=p; lower.toLowerCase();
    return allowedPath(p) && p.startsWith("/DCIM/") && p.indexOf('/',6)<0 && lower.endsWith(".jpg");
}
String htmlEscape(String s) { s.replace("&","&amp;"); s.replace("<","&lt;"); s.replace(">","&gt;"); s.replace("\"","&quot;"); s.replace("'","&#39;"); return s; }
String urlEncode(const String& value) {
    String out; const char* hex="0123456789ABCDEF";
    for(size_t i=0;i<value.length();i++) { uint8_t c=value[i]; if(isalnum(c)||c=='/'||c=='_'||c=='.'||c=='-') out+=char(c); else { out+='%'; out+=hex[c>>4]; out+=hex[c&15]; } }
    return out;
}
void setupServer() {
    server.on("/health",[]() {
        server.noteRequest("health");server.send(200,"text/plain","PocketCamera OK\n");server.noteFinished();
    });
    server.on("/",[]() {
        server.noteRequest("gallery");
        server.setContentLength(CONTENT_LENGTH_UNKNOWN);
        server.send(200,"text/html; charset=utf-8","");
        server.sendContent(R"HTML(<!doctype html><html lang="en"><head><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1"><title>Pocket Camera</title><style>
body{margin:0;background:#141917;color:#ece9da;font:16px system-ui,sans-serif}main{max-width:1100px;margin:auto;padding:24px 16px}h1{margin:0 0 8px}h2{margin-top:32px}p{color:#b7c1b8;line-height:1.5}a{color:#b9dfbb}a:focus-visible{outline:3px solid #f5c46b}header{border-bottom:1px solid #3c4840;padding-bottom:16px}.gallery{display:grid;grid-template-columns:repeat(auto-fill,minmax(145px,1fr));gap:12px}.photo{background:#222c26;border:1px solid #3c4840;border-radius:10px;overflow:hidden}.photo img{display:block;width:100%;aspect-ratio:4/3;object-fit:contain;background:#0c100d}.name{padding:10px 10px 0;font-size:13px;overflow-wrap:anywhere}.download{display:block;padding:10px}.file{display:block;padding:12px 0;border-bottom:1px solid #354137;overflow-wrap:anywhere}footer{margin-top:32px;color:#b7c1b8;font-size:13px}</style></head><body><main><header><h1>Pocket Camera</h1><p>Tap a photo to view its original. Use Download to save a file.</p><p>Up to 200 files per folder. Thumbnails load the original JPEG and scale it in your browser; large photos may load slowly.</p></header>)HTML");
        for(const char* root:{"/DCIM","/Music","/Recordings","/Video"}) {
            if(!server.client().connected())break;
            bool photos=String(root)=="/DCIM";
            server.sendContent("<h2>"+String(photos?"Photos":root)+"</h2>");
            if(photos) server.sendContent("<section class=\"gallery\">");
            File dir=SD.open(root); int count=0;
            for(File f=dir.openNextFile();f && count<200;f=dir.openNextFile()) {
                if(!server.client().connected()) {f.close();break;}
                String name=f.name(); if(!name.startsWith("/")) name=String(root)+"/"+name;
                if(!f.isDirectory() && (photos?allowedPhotoPath(name):allowedPath(name))) {
                    if(photos && name.endsWith("_ORIG.jpg") && captureId(name)!=name && SD.exists(captureId(name)+"_FX.jpg")){f.close();continue;}
                    String path=urlEncode(name),label=htmlEscape(name);
                    if(photos) server.sendContent("<article class=\"photo\"><a href=\"/view?path="+path+"\" target=\"_blank\" rel=\"noopener\"><img loading=\"lazy\" decoding=\"async\" src=\"/view?path="+path+"\" alt=\""+label+"\"></a><div class=\"name\">"+label+"</div><a class=\"download\" href=\"/download?path="+path+"\" download>Download</a></article>");
                    else server.sendContent("<a class=\"file\" href=\"/download?path="+path+"\" download>"+label+"</a>");
                    count++;
                }
                f.close();
            }
            dir.close();
            if(photos) server.sendContent("</section>");
            if(!count) server.sendContent("<p>No files in this folder.</p>");
        }
        server.sendContent("<footer>Refresh this page after taking new photos. Files stay on your SD card.</footer></main></body></html>");
        server.sendContent(""); // Finish the chunked response.
        server.noteFinished();
    });
    server.on("/download",[]() {
        server.noteRequest("download");
        String path=server.arg("path"); if(!allowedPath(path)) { server.send(403,"text/plain","Invalid path"); return; }
        File f=SD.open(path); if(!f || f.isDirectory()) { server.send(404,"text/plain","Not found"); return; }
        String filename=path.substring(path.lastIndexOf('/')+1);
        server.sendHeader("Content-Disposition","attachment; filename*=UTF-8''"+urlEncode(filename)); server.streamFile(f,"application/octet-stream"); f.close();server.noteFinished();
    });
    server.on("/view",[]() {
        server.noteRequest("view");
        String path=server.arg("path"); if(!allowedPhotoPath(path)) { server.send(403,"text/plain","Invalid photo path"); return; }
        File f=SD.open(path); if(!f || f.isDirectory()) { server.send(404,"text/plain","Not found"); return; }
        server.sendHeader("Content-Disposition","inline"); server.streamFile(f,"image/jpeg"); f.close();server.noteFinished();
    });
}
void toggleServer() {
    if(fileServer) {
        server.stop(); WiFi.softAPdisconnect(true); WiFi.mode(WIFI_OFF); fileServer=false;
        if(!jpegBuffer)resizeJpegBuffer(BackgroundScratchBytes);
        message(jpegBuffer?"File server stopped":"Preview memory unavailable",!jpegBuffer);return;
    }
    if(!sdOK) { message("No SD card"); return; }
    serverPass=prefs.getString("filepass","");
    if(serverPass.length()<8 || serverPass.length()>63) {
        char password[13];snprintf(password,sizeof(password),"%08lx%04lx",(unsigned long)esp_random(),(unsigned long)(esp_random()&0xffff));serverPass=password;
        if(prefs.putString("filepass",serverPass)!=serverPass.length()) {message("Cannot save Wi-Fi password",true);return;}
    }
    Serial.println("[files-net] starting AP");
    stopAudio(); WiFi.disconnect(); WiFi.mode(WIFI_AP);
    if(!WiFi.softAP("PocketCamera",serverPass.c_str())) { message("Hotspot failed"); return; }
    // Files owns the radio; its HTTP buffers need the idle preview arena's RAM.
    pauseBackground();camera.cancel();
    previewLut=nullptr;previewLutStyle=-1;previewLutPending=previewLocalFrame=false;
    free(jpegBuffer);jpegBuffer=nullptr;jpegCapacity=0;
    Serial.println("[files-net] starting HTTP");
    server.begin(); fileServer=true; message("Browser: 192.168.4.1");
    Serial.printf("[files-net] started listening=%d\n",server.listening());
}
void printFileNetworkStatus() {
    Serial.printf("[files-net] page=%d enabled=%d mode=%d ip=%s clients=%u listening=%d state=%d requests=%u save=%d video=%d record=%d heap=%u\n",
        int(page),fileServer,int(WiFi.getMode()),WiFi.softAPIP().toString().c_str(),unsigned(WiFi.softAPgetStationNum()),
        server.listening(),server.clientState(),server.requests,savePhoto,videoOn,recordOn,ESP.getFreeHeap());
}
void usbFileCommand(char* line) {
    if(!strcmp(line,"PCNET ?")) {printFileNetworkStatus();return;}
    if(!strcmp(line,"PCDIAG?")) {
        Serial.printf("[diag] jpeg=%p capacity=%u heap=%u largest=%u cfg=%u\n",jpegBuffer,unsigned(jpegCapacity),ESP.getFreeHeap(),heap_caps_get_largest_free_block(MALLOC_CAP_8BIT),captureSettings.bits);
        Serial.printf("[diag-page] page=%u selected=%d pending=%u status=%s\n",unsigned(page),selected,pendingJobs,status.c_str());
        for(unsigned addr=8;addr<120;++addr) if(M5Cardputer.Ex_I2C.scanID(addr,100000)) Serial.printf("[i2c-found] %02x\n",addr);
        Serial.println("[diag] scan complete");return;
    }
    if(strncmp(line,"PCFS ",5)) return;
    if(page!=Page::Files || fileServer || !sdOK || savePhoto || videoOn || recordOn) { Serial.println("PCFS ERR FILES");return; }
    idleDimmer.activity(millis());
    char* path=line+7;
    if(!strncmp(line+5,"L ",2) && (!strcmp(path,"/DCIM") || !strcmp(path,"/Music") || !strcmp(path,"/Recordings") || !strcmp(path,"/Video"))) {
        File dir=SD.open(path);
        if(!dir) { Serial.println("PCFS ERR OPEN");return; }
        for(File f=dir.openNextFile();f;f=dir.openNextFile()) {
            String name=f.name();if(!name.startsWith("/")) name=String(path)+"/"+name;
            if(!f.isDirectory() && allowedPath(name) && name.indexOf('\n')<0 && name.indexOf('\r')<0)
                Serial.printf("PCFS FILE %lu %s\n",(unsigned long)f.size(),name.c_str());
            f.close();
        }
        dir.close();Serial.println("PCFS END");return;
    }
    if(!strncmp(line+5,"R ",2) && *path>='0' && *path<='9') {
        char* end;unsigned long offset=strtoul(path,&end,10);path=end+1;
        if(*end==' ' && allowedPath(path)) {
            File f=SD.open(path);
            if(f && !f.isDirectory() && offset<=f.size() && f.seek(offset)) {
                uint8_t bytes[1024];size_t n=f.read(bytes,sizeof(bytes));
                Serial.printf("PCFS DATA %u %lu %lu\n",unsigned(n),(unsigned long)f.size(),(unsigned long)crc32(bytes,n));
                Serial.write(bytes,n);Serial.println("\nPCFS END");f.close();return;
            }
            f.close();
        }
    }
    Serial.println("PCFS ERR REQUEST");
}
void usbFilesTick() {
    static char line[192];static unsigned used=0;static bool overflow=false;
    unsigned budget=192;
    while(budget-- && Serial.available()) {
        char c=Serial.read();
        if(c=='\n') {line[used]=0;if(!overflow && used>=7) usbFileCommand(line);used=0;overflow=false;}
        else if(c!='\r') {if(used<sizeof(line)-1) line[used++]=c;else overflow=true;}
    }
}
void enterPage() {
    if(Page(selected+1)!=Page::Gallery)pauseBackground();
    galleryReader.cancel();
    if(fileServer) toggleServer();
    if(selected!=2 && selected!=3 && listDirectory){listDirectory.close();listedDirectory="";}
    if(!resizeJpegBuffer(selected<2?JpegCapacity:BackgroundScratchBytes)) {message("Camera memory unavailable",true);return;}
    page=Page(selected+1); dirty=true;playRecordingAfterScan=false;
    if(onCameraPage()) { stopAudio(); screen.fillScreen(TFT_BLACK); startCameraNetwork(); }
    if(page==Page::Gallery) { listFiles("/DCIM",".jpg"); galleryGrid=true; galleryPage=gallerySingleIndex=-1; }
    if(page==Page::Music) listFiles("/Music",".mp3");
    if(page==Page::Network) { fileIndex=0; passwordEntry=false; scheduleNetworkScan(); }
}
void goHome() {
    if(galleryDeleteOpen) {cancelGalleryDelete();return;}
    if(captureSettingsOpen) {closeCaptureSettings();return;}
    if(page==Page::Gallery && !galleryGrid) { galleryGrid=true;galleryPage=-1;dirty=true;return; }
    if(selfTimer.active()) { selfTimer.cancel();stopPhotoSound();message("Self timer cancelled");return; }
    photoReview=false;
    if(shotQueued || (savePhoto && requestPending && !backgroundActive)) { message("Photo saving - please wait"); return; }
    if(videoOn || videoWarming) { stopVideoRequested=true; message("Finishing AVI..."); return; }
    finishRecording(); stopAudio();
    galleryReader.cancel();
    if(requestPending && !backgroundActive) abortImage("Camera preview stopped");
    if(fileServer) toggleServer();
    if(onCameraPage()) leaveCameraNetwork();
    if(page==Page::Network) { scanPending=scanStarting=false; WiFi.setAutoReconnect(true); }
    resizeJpegBuffer(BackgroundScratchBytes);
    page=Page::Home;homeNeedsFullDraw=true; dirty=true;
}
void keyTick() {
    if(!M5Cardputer.Keyboard.isChange() || !M5Cardputer.Keyboard.isPressed()) return;
    idleDimmer.activity(millis());
    auto k=M5Cardputer.Keyboard.keysState();
    if(galleryDeleteOpen) {
        for(char c:k.word)if(c=='q' || c=='`') {cancelGalleryDelete();return;}
        if(k.enter)confirmGalleryDelete();
        return;
    }
    if(page==Page::Gallery && originalCleanup.state!=OriginalCleanup::Idle) {
        for(char c:k.word)if(c=='q'||c=='`'){originalCleanup.cancel();galleryPage=-1;dirty=true;return;}
        if(k.enter){originalCleanup.confirm();dirty=true;}return;
    }
    if(page==Page::Gallery) {
        for(char c:k.word) {
            if(c=='r' && deleteBatch.held()){deleteBatch.retry();message("Retrying deletion");return;}
            if(c=='q' && deleteBatch.held()){deleteBatch.pause();message("Deletion paused / R resumes");return;}
            if(c=='b' && galleryGrid && !deleteBatch.held()){galleryMulti=!galleryMulti;if(!galleryMulti)gallerySelected.clear();galleryPage=-1;dirty=true;return;}
            if(c=='c' && !deleteBatch.held()){galleryReader.cancel();originalCleanup.begin();dirty=true;return;}
            if(c=='a' && galleryMulti){gallerySelectPage();return;}
        }
        bool toggle=k.enter;for(char c:k.word)if(c==' ')toggle=true;
        if(galleryMulti && galleryGrid && toggle){galleryToggle();return;}
        bool remove=k.del;for(char c:k.word)if(c=='d')remove=true;
        if(remove) {beginGalleryDelete();return;}
    }
    if((page==Page::Home || page==Page::Gallery) && !backgroundActive) for(char c:k.word) if(c=='r') {
        camera.resetCapabilities();queueRetry=true;backgroundHeld=false;if(deleteBatch.held())deleteBatch.retry();message("Retrying pending work");
    }
    if(captureSettingsOpen) {
        for(char c:k.word) {
            if(modeCardsOpen && (c=='q' || c=='`')) {
                if(modeCards.editing) {modeCards.cancel();dirty=true;}else closeCaptureSettings();
                return;
            }
            if(c=='s' || c=='`') {closeCaptureSettings();return;}
            if(c==';'||c==','||c=='-') move(-1);
            if(c=='.'||c=='/'||c=='=') move(1);
        }
        if(k.enter) captureSettingsClick();return;
    }
    if(page==Page::Network && passwordEntry) {
        if(k.del && wifiPass.length()) wifiPass.remove(wifiPass.length()-1);
        for(char c:k.word) { if(c=='`') { passwordEntry=false; wifiPass=""; dirty=true; return; } if(c>=32 && c<=126 && wifiPass.length()<63) wifiPass+=c; }
        if(k.enter) { WiFi.setAutoReconnect(true); WiFi.begin(selectedSSID.c_str(),wifiPass.c_str()); prefs.putString("ssid",selectedSSID); prefs.putString("pass",wifiPass); wifiPass=""; passwordEntry=false; message("Connecting..."); }
        dirty=true; return;
    }
    for(char c:k.word) {
        if(c=='`') { goHome(); return; }
        if(page==Page::Music && musicKey(c))continue;
        if(c=='v' && onCameraPage()) { switchPreviewMode();continue; }
        if(c==';' || c==',') move(-1);
        if(c=='.' || c=='/') move(1);
        if(page==Page::Photo && !selfTimer.active() && !photoReview && !savePhoto && !shotQueued) {
            if(c=='s' || c=='q') {
                if(requestPending) {abortImage("Camera settings");cameraUiError=false;}
                captureSettingsOpen=true;captureSettingsEdit=false;captureSettingsRow=0;
                modeCardsOpen=c=='q';modeCards.cancel();
                hasPreview=false;canvasFrameValid=true;dirty=true;return;
            }
            if(c=='g') { compositionGrid=!compositionGrid;message(compositionGrid?"Grid ON":"Grid OFF"); }
            if(c=='m') { compositionMask=(compositionMask+1)%5;message(String("Photo frame ")+PhotoMaskNames[compositionMask]); }
            if(c=='t') { selfTimerSetting=(selfTimerSetting+1)%3;message(String("Self timer ")+SelfTimerSeconds[selfTimerSetting]+"s"); }
            if(c=='f' && !savePhoto && !shotQueued) { profile=(profile+1)%StyleCount; dirty=true; }
            if(c=='-' || c=='=') move(c=='='?1:-1);
        }
        if(page==Page::Recorder && c=='p' && !recordOn) { listedDirectory="";listFiles("/Recordings",".wav");playRecordingAfterScan=true; }
        if(page==Page::Network && c=='r' && !scanPending && !scanStarting) scheduleNetworkScan();
        if(page==Page::Settings && c=='s') {
            photoSounds=!photoSounds; prefs.putBool("photosound",photoSounds); activeCue={};
            M5Cardputer.Speaker.stop(); message(photoSounds?"Photo sounds on":"Photo sounds off");
            if(photoSounds) photoSound(PhotoCue::Saved);
        }
        if(page==Page::Settings && (c=='-' || c=='=')) {
            soundVolume=std::max(16,std::min(160,soundVolume+(c=='='?16:-16)));
            prefs.putUChar("soundvol",soundVolume); dirty=true; photoSound(PhotoCue::Shutter);
        }
    }
    if(!k.enter) return;
    switch(page) {
    case Page::Home: enterPage(); break;
    case Page::Photo:
        if(photoReview) { photoReview=false;message("Live view");break; }
        if(selfTimer.active()) { selfTimer.cancel();stopPhotoSound();message("Self timer cancelled");break; }
        if(SelfTimerSeconds[selfTimerSetting] && sdOK && cameraTransportOK && cameraNetwork==CameraNetwork::Ready && !savePhoto && !shotQueued) {
            selfTimer.start(millis(),SelfTimerSeconds[selfTimerSetting]);
        } else queuePhoto();
        break;
    case Page::Gallery:
        if(galleryMulti && galleryGrid){galleryToggle();break;}
        if(!files.empty()) { galleryGrid=!galleryGrid;galleryPage=-1;dirty=true; } break;
    case Page::Video: if(videoOn || videoWarming) stopVideoRequested=true; else startVideo(); break;
    case Page::Music: musicToggle();break;
    case Page::Recorder: if(recordOn) finishRecording(); else startRecording(); break;
    case Page::Network:
        if(networkCount>0) { selectedSSID=WiFi.SSID(fileIndex); passwordEntry=true; wifiPass=""; dirty=true; } break;
    case Page::Files: toggleServer(); dirty=true; break;
    default: break;
    }
}
void draw() {
    if(captureSettingsOpen) {drawCaptureSettings();return;}
    if(page==Page::Photo || page==Page::Video) {
        screen.setFont(&fonts::Font0); screen.setTextSize(1);
        bool video=page==Page::Video;
        auto viewport=previewViewport(previewMode);
        if(!hasPreview) {
            screen.fillRect(viewport.x,viewport.y,viewport.w,viewport.h,TFT_BLACK);
            screen.setTextColor(CameraGuiMuted,TFT_BLACK);
            screen.setCursor(viewport.x+(viewport.w-66)/2,viewport.y+viewport.h/2);screen.print("WAIT CAMERA");
        }
        CameraGuiState state=cameraGuiState();
        if(!video&&(savePhoto||shotQueued)) {
            if(previewMode==PreviewMode::Panel) drawCameraGui(screen,state);else drawFullscreenGui(screen,state);
            auto progress=photoProgress;if(photoTransferActive) progress.percent=photoPercent(received,expected);
            drawPhotoProgress(screen,progress,wantEffect&&!shotQueued,photoTransferMs+(photoTransferActive?millis()-photoTransferAt:0),millis()-photoStarted);return;
        }
        if(previewMode!=PreviewMode::Panel) {drawFullscreenGui(screen,state);return;}
        drawCameraGui(screen,state);
        if(!video) {
            screen.setTextColor(CameraGuiText,CameraGuiPanel);screen.setCursor(164,104);
            if(selfTimer.active()) screen.printf("%2us ",selfTimer.remaining(millis()));
            else if(photoReview) screen.print("VIEW");
            else if(SelfTimerSeconds[selfTimerSetting]) screen.printf("%2us ",SelfTimerSeconds[selfTimerSetting]);
            drawSelfTimer(screen,selfTimer.remaining(millis()));
        }
        return;
    }
    if(page==Page::Home) {
        screen.setFont(&fonts::Font0); screen.setTextSize(1);
        time_t now=time(nullptr); struct tm t{}; localtime_r(&now,&t); char clock[8]="--:--";
        if(t.tm_year>=120) strftime(clock,sizeof(clock),"%H:%M",&t);
        drawMenuGui(screen,selected,WiFi.status()==WL_CONNECTED,sdOK,M5Cardputer.Power.getBatteryLevel(),clock,storageLabel,!homeNeedsFullDraw);
        homeNeedsFullDraw=false;
        if(cameraUiError)footer(status);
        else if(pendingJobs) footer(String("FX ")+pendingJobs+(backgroundActive?" processing ":backgroundHeld?(" "+status.substring(0,20)+" / R"):String(" queued "))+(backgroundActive?(photoProgress.percent<=100?String(photoProgress.percent)+"%":String("...")):""));
        return;
    }
    if(page==Page::Gallery) { drawGallery();if(pendingJobs && !galleryDeleteOpen && !galleryMulti && !deleteBatch.held() && originalCleanup.state==OriginalCleanup::Idle) footer(String("FX ")+pendingJobs+(backgroundActive?" processing ":" pending / R retry")+(backgroundActive?(photoProgress.percent<=100?String(photoProgress.percent)+"%":String("...")):""));return; }
    if(page==Page::Music) {
        screen.setFont(&fonts::Font0);
        MusicGuiState state;state.list=musicList;state.mode=musicMode;state.volume=volume;
        state.playing=decoder;state.paused=paused;state.scanning=bool(listDirectory);
        state.count=int(files.size());state.cursor=fileIndex;state.active=decoder?musicIndex():-1;
        state.track=decoder?state.active:fileIndex;state.first=fileIndex/4*4;
        state.progress=musicProgress;state.seconds=musicElapsed/250;state.approximate=decoder&&!audioIsWav;
        String title=decoder?musicPath:files.empty()?String("ADD MP3 / WAV TO /Music"):files[fileIndex];
        if(decoder || !files.empty())title=title.substring(title.lastIndexOf('/')+1);state.title=title.c_str();
        String rows[4];
        for(int i=0;i<4 && state.first+i<state.count;++i) {
            rows[i]=files[state.first+i];rows[i]=rows[i].substring(rows[i].lastIndexOf('/')+1);state.rows[i]=rows[i].c_str();
        }
        String error=status.substring(0,36);if(musicError)state.error=error.c_str();
        drawMusicGui(screen,state);return;
    }
    screen.fillScreen(TFT_BLACK); screen.setCursor(3,4); screen.setTextColor(TFT_WHITE,TFT_BLACK);
    if(page==Page::Recorder) {
        screen.println("VOICE RECORDER / WAV 16k mono"); screen.println();
        screen.println(recordOn?"RECORDING":"Enter start / P latest playback");
        if(recordOn) { screen.printf("Time: %lu sec\n",(unsigned long)((millis()-recordStarted)/1000)); screen.printf("Peak: %d\n",recordPeak); }
    } else if(page==Page::Network) {
        if(passwordEntry) { screen.println("Wi-Fi password / ` cancel"); screen.println(selectedSSID); screen.println(); for(size_t i=0;i<wifiPass.length();i++) screen.print('*'); }
        else {
            std::vector<String> rows; for(int i=0;i<networkCount;i++) rows.push_back(WiFi.SSID(i)+" "+String(WiFi.RSSI(i)));
            drawList("Wi-Fi / Enter join / R rescan",rows,fileIndex);
        }
    } else if(page==Page::Files) {
        screen.println("LOCAL MEDIA DOWNLOADS"); screen.println("Enter: start/stop hotspot");
        if(fileServer) { screen.println("SSID: PocketCamera"); screen.println("Wi-Fi password:"); screen.println(serverPass); screen.println("http://192.168.4.1"); screen.println("Browser: no extra login"); }
        else screen.println("USB read-only ready / PC tool");
    } else if(page==Page::Settings) {
        screen.println("POCKET CAMERA V2 / Wi-Fi"); screen.println("Camera: PY260 / USB retained");
        screen.printf("S: Photo sounds %s\n",photoSounds?"ON":"OFF");
        screen.printf("-/=: Sound volume %d\n",soundVolume);
        screen.println("Video: QVGA MJPEG + PCM mic"); screen.println("No XiaoZhi / Scroll optional");
        drawRuntimeDiagnostics();
    }
    footer(status);
}
void setup() {
    auto cfg=M5.config(); cfg.fallback_board=m5::board_t::board_M5CardputerADV; M5Cardputer.begin(cfg,true);
    lcd.setRotation(1);lcd.setBrightness(120);Serial.begin(115200);
    initializeUiBuffer();
    if(!screenReady) {
        lcd.fillScreen(TFT_BLACK);lcd.setTextColor(TFT_WHITE,TFT_BLACK);lcd.setCursor(4,4);
        lcd.println("UI RAM allocation failed");Serial.println("UI RAM allocation failed");return;
    }
    screen.setFont(&fonts::Font0);screen.setTextSize(1);screen.fillScreen(TFT_BLACK);
    screen.setCursor(4,4);screen.println("Pocket Camera V2.10.0-rc1");screen.pushSprite(0,0);
    bootToken=esp_random();
    prefs.begin("pocket",false);
    captureSettings.load(prefs.getUShort("camcfg",72));
    if(!prefs.getBool("quality290",false)) {
        captureSettings.bits=(captureSettings.bits&~uint16_t(3u<<3))|(1u<<3);
        if(prefs.putUShort("camcfg",captureSettings.bits)) prefs.putBool("quality290",true);
    }
    savedCaptureSettings=captureSettings.bits;
    Serial.println("Pocket Camera ADV V2.10.0-rc1 / queue-gallery");
    const esp_partition_t* running=esp_ota_get_running_partition();
    if(running) Serial.printf("[boot] app=%s offset=0x%lx bytes=%lu\n",running->label,(unsigned long)running->address,(unsigned long)running->size);
    photoSounds=prefs.getBool("photosound",true); soundVolume=prefs.getUChar("soundvol",80);
    SPI.begin(40,39,14,12); sdOK=SD.begin(12,SPI,20000000);
    if(sdOK) for(auto dir:{"/DCIM","/Music","/Recordings","/Video"}) SD.mkdir(dir);
    // ADV's keyboard/audio use internal I2C port 1. Keep Scroll on port 0.
    M5Cardputer.Ex_I2C.begin(I2C_NUM_0,2,1);
    resizeJpegBuffer(BackgroundScratchBytes);
    cameraTransportOK=camera.begin();
    if(sdOK) {deleteBatch.recover();photoJobs.beginRecovery();}queueWaitAt=millis();
    M5Cardputer.Speaker.setVolume(volume);
    setupServer();
    String ssid=prefs.getString("ssid",""); if(ssid.length()) { WiFi.mode(WIFI_STA); WiFi.begin(ssid.c_str(),prefs.getString("pass","").c_str()); }
    idleDimmer.activity(millis());previewRate.reset(millis());
    dirty=true;
}
void loop() {
    if(!screenReady) {delay(20);return;}
    uint32_t loopAt=micros();
    M5Cardputer.update(); keyTick(); scrollTick(); audioTick(); videoAudioTick(); photoInteractionTick(); backgroundTick(); cameraTick(); photoSoundTick();
    networkScanTick();usbFilesTick();
    static bool connected=false;
    bool now=WiFi.status()==WL_CONNECTED;
    if(now && !connected && !onCameraPage() && !pendingJobs) { configTime(8*3600,0,"pool.ntp.org","time.cloudflare.com"); message("Connected: "+WiFi.localIP().toString()); }
    connected=now;
    if(fileServer && !videoOn && !recordOn && !savePhoto) server.handleClient();
    if(dirty || ((recordOn || videoOn || videoWarming) && millis()-lastDraw>500)) { draw();dirty=false;uiDirty=true;if(!onCameraPage()||!hasPreview) canvasFrameValid=true;lastDraw=millis(); }
    if(progressUiDirty && savePhoto && millis()-photoUiDrawAt>=250) {
        progressUiDirty=false;photoUiDrawAt=millis();
        if(!uiDirty) {
            if(backgroundActive) {
                String stage=camera.uploading()?String("upload ")+photoPercent(uploadFed,backgroundJob.sourceBytes)+"%":photoProgress.percent<=100?String(photoProgress.percent)+"%":"processing";
                footer(String("FX ")+pendingJobs+" / "+stage+" / camera pauses");footerOnlyFlush=true;
            } else {
                auto progress=photoProgress;if(photoTransferActive)progress.percent=photoPercent(received,expected);
                drawPhotoProgress(screen,progress,wantEffect,photoTransferMs+(photoTransferActive?millis()-photoTransferAt:0),millis()-photoStarted);photoOnlyFlush=true;
            }
            uiDirty=true;
        }
    }
    maintenanceTick();
    runtimeTick();flushUi();
    uint32_t loopUs=micros()-loopAt;
    static uint32_t bins[6]{},samples=0;unsigned bin=loopUs<10000?0:loopUs<25000?1:loopUs<50000?2:loopUs<100000?3:loopUs<250000?4:5;++bins[bin];
    if(loopUs>=100000)Serial.printf("[ui-stall] page=%u us=%lu background=%u\n",unsigned(page),(unsigned long)loopUs,backgroundActive);
    if(++samples==1000){Serial.printf("[ui-loop-hist] <10/<25/<50/<100/<250/>=250ms %lu %lu %lu %lu %lu %lu\n",(unsigned long)bins[0],(unsigned long)bins[1],(unsigned long)bins[2],(unsigned long)bins[3],(unsigned long)bins[4],(unsigned long)bins[5]);memset(bins,0,sizeof(bins));samples=0;}
    delay(1);
}
