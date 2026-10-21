#pragma once
// Included after the main-loop capture/gallery helpers; all SD access stays here.
bool flushPhotoBytes() {
    if(!sdBuffered) return true;
    uint32_t start=micros();size_t written=imageFile.write(jpegBuffer,sdBuffered);sdWriteUs+=micros()-start;
    if(written!=sdBuffered)return false;sdBuffered=0;return true;
}
bool bufferPhotoBytes(const uint8_t* data,size_t size) {
    if(!jpegBuffer)return false;
    while(size) {
        size_t n=std::min(size,SdWriteBufferBytes-sdBuffered);
        memcpy(jpegBuffer+sdBuffered,data,n);sdBuffered+=n;data+=n;size-=n;
        if(sdBuffered==SdWriteBufferBytes && !flushPhotoBytes())return false;
    }
    return true;
}
bool photoPending(const String& path) {
    if(!path.endsWith("_ORIG.jpg"))return false;
    PhotoJob job;return photoJobs.load(path.substring(0,path.length()-9),job) && job.state!=JobState::Done;
}
bool saveRecipe(const String& base,const PhotoJob& job) {
    String path=base+".json",temporary=path+".part";
    SD.remove(temporary);File f=SD.open(temporary,FILE_WRITE);if(!f)return false;
    auto dimensions=isGameBoyStyle(job.style)?photoCrop(128,112,0,job.mask):photoCrop(job.sourceWidth,job.sourceHeight,job.zoom,job.mask);
    char text[1300];
    int n=snprintf(text,sizeof(text),
        "{\"version\":\"2.9.0\",\"style\":\"%s\",\"zoom_index\":%lu,\"aspect\":\"%s\",\"exposure_step\":%d,\"camera_config\":%lu,\"photo_quality\":%u,\"source\":\"5MP JPEG\",\"same_capture\":true,\"effect_scale\":%u,\"effect_width\":%u,\"effect_height\":%u,\"queue_wait_known\":%s,\"effect_state\":\"%s\",\"original_bytes\":%lu,\"original_crc\":%lu,\"effect_bytes\":%lu,\"effect_crc\":%lu,\"timing_ms\":{\"ready\":%lu,\"queue_wait\":%lu,\"upload\":%lu,\"decode\":%lu,\"filter\":%lu,\"jpeg\":%lu,\"download_wall\":%lu,\"sd_write\":%lu,\"processing_active\":%lu}}",
        styles[job.style],(unsigned long)job.zoom,PhotoMaskNames[job.mask],int(job.exposure)-3,(unsigned long)job.config,unsigned((job.config>>3)&3),isGameBoyStyle(job.style)?8:1,unsigned(job.fxBytes?dimensions.w:0),unsigned(job.fxBytes?dimensions.h:0),job.waitMs==UINT32_MAX?"false":"true",
        job.state==JobState::Done?"done":job.state==JobState::Failed?"failed":"pending",
        (unsigned long)job.sourceBytes,(unsigned long)job.sourceCRC,(unsigned long)job.fxBytes,(unsigned long)job.fxCRC,
        (unsigned long)job.readyMs,(unsigned long)(job.waitMs==UINT32_MAX?0:job.waitMs),(unsigned long)job.uploadMs,(unsigned long)job.decodeMs,(unsigned long)job.filterMs,(unsigned long)job.encodeMs,
        (unsigned long)job.downloadMs,(unsigned long)job.sdWriteMs,(unsigned long)job.activeMs);
    bool ok=n>0 && size_t(n)<sizeof(text) && f.write(reinterpret_cast<const uint8_t*>(text),n)==size_t(n);f.close();
    if(!ok)return false;
    // The checksummed .fxjob is authoritative and can rebuild this display metadata.
    if(SD.exists(path) && !SD.remove(path))return false;
    return SD.rename(temporary,path);
}
void pauseBackground() {
    if(!backgroundActive)return;
    camera.cancel();uploadFile.close();imageFile.close();
    if(imagePath.endsWith(".part"))SD.remove(imagePath);
    backgroundJob.activeMs+=millis()-backgroundAt;
    if(!photoJobs.store(backgroundBase,backgroundJob)) {backgroundHeld=true;message("Queue checkpoint failed",true);}
    backgroundActive=false;requestPending=receivedStart=savePhoto=wantEffect=needsEffect=false;
    sdBuffered=0;photoTransferActive=streamingImage=false;queueWaitAt=millis();receiver.reset();
}
bool finishBackground() {
    uploadFile.close();
    backgroundJob.uploadMs=camera.uploadMs();backgroundJob.decodeMs=photoProgress.decodeMs;
    backgroundJob.filterMs=photoProgress.filterMs;backgroundJob.encodeMs=photoProgress.encodeMs;
    backgroundJob.downloadMs+=photoTransferMs;backgroundJob.sdWriteMs+=sdWriteUs/1000;
    backgroundJob.activeMs+=millis()-backgroundAt;backgroundJob.state=JobState::Done;
    if(!photoJobs.store(backgroundBase,backgroundJob))return false;
    bool metadata=saveRecipe(backgroundBase,backgroundJob);
    Serial.printf("[fx-job] %s bytes=%lu upload=%lu decode=%lu filter=%lu jpeg=%lu download=%lu sd=%lu ready=%lu active=%lu heap=%u\n",
        backgroundBase.c_str(),(unsigned long)backgroundJob.fxBytes,(unsigned long)backgroundJob.uploadMs,(unsigned long)backgroundJob.decodeMs,(unsigned long)backgroundJob.filterMs,
        (unsigned long)backgroundJob.encodeMs,(unsigned long)backgroundJob.downloadMs,(unsigned long)backgroundJob.sdWriteMs,(unsigned long)backgroundJob.readyMs,(unsigned long)backgroundJob.activeMs,ESP.getFreeHeap());
    backgroundActive=false;requestPending=savePhoto=wantEffect=needsEffect=receivedStart=false;streamingImage=photoTransferActive=false;
    pendingJobs=photoJobs.count();queueWaitAt=millis();
    galleryListDirty=true;
    if(page==Page::Gallery) {listFiles("/DCIM",".jpg");galleryPage=gallerySingleIndex=-1;}
    message(metadata?"FX saved":"FX saved / metadata repair needed",!metadata);return true;
}
void backgroundTick() {
    bool eligible=(page==Page::Home || page==Page::Gallery) && !galleryDeleteOpen && !fileServer && !recordOn && !videoOn && !videoWarming && !decoder;
    if(!eligible) {pauseBackground();return;}
    if(backgroundActive) {
        uint32_t start=micros();
        while(uploadFed<backgroundJob.sourceBytes && camera.uploadRoom() && micros()-start<4000) {
            size_t n=std::min(size_t(MaxPayload),size_t(backgroundJob.sourceBytes-uploadFed));
            int got=uploadFile.read(jpegBuffer,n);
            if(got!=int(n) || !camera.feedUpload(jpegBuffer,n)) {abortImage("Original SD read/upload failed");return;}
            uploadFed+=n;lastPacket=millis();
        }
        if(uploadFed==backgroundJob.sourceBytes)uploadFile.close();
        return;
    }
    if(!pendingJobs) {if(cameraNetwork!=CameraNetwork::Off)leaveCameraNetwork();return;}
    if(backgroundHeld || requestPending || !jpegBuffer || !cameraTransportOK)return;
    if(cameraNetwork==CameraNetwork::Off) {startCameraNetwork();return;}
    if(cameraNetwork!=CameraNetwork::Ready || WiFi.status()!=WL_CONNECTED)return;
    if(camera.deferredCapability()<0) {camera.queryCapabilities();return;}
    if(camera.deferredCapability()!=1) {backgroundHeld=true;message("Update camera for queued FX / R retry",true);return;}
    if(!photoJobs.next(backgroundBase,backgroundJob)) {backgroundHeld=true;message("FX queue paused / R retry",true);return;}
    // A crash after image rename but before Done must not generate the image twice.
    String finalName=backgroundBase+"_FX.jpg";
    if(backgroundJob.fxBytes && SD.exists(finalName)) {
        File f=SD.open(finalName);bool ok=f && f.size()==backgroundJob.fxBytes;uint32_t crc=0xffffffffu;
        while(ok && f.available()) {int n=f.read(jpegBuffer,SdWriteBufferBytes);if(n<=0){ok=false;break;}crc=crcUpdate(crc,jpegBuffer,n);}
        f.close();
        if(ok && ~crc==backgroundJob.fxCRC) {
            backgroundJob.state=JobState::Done;
            if(!photoJobs.store(backgroundBase,backgroundJob)) {backgroundHeld=true;message("Queue recovery write failed",true);return;}
            saveRecipe(backgroundBase,backgroundJob);pendingJobs=photoJobs.count();return;
        }
        backgroundJob.state=JobState::Failed;photoJobs.store(backgroundBase,backgroundJob);backgroundHeld=true;
        message("Existing FX mismatch / original kept",true);return;
    }
    uploadFile=SD.open(backgroundBase+"_ORIG.jpg",FILE_READ);
    if(!uploadFile || uploadFile.size()!=backgroundJob.sourceBytes) {
        uploadFile.close();backgroundJob.state=JobState::Failed;photoJobs.store(backgroundBase,backgroundJob);backgroundHeld=true;
        message("Queued original missing or changed",true);return;
    }
    backgroundAt=millis();
    time_t now=time(nullptr);
    if(backgroundJob.bootToken==bootToken) {
        uint32_t elapsed=millis()-backgroundJob.queuedTick;
        backgroundJob.waitMs=elapsed>backgroundJob.activeMs?elapsed-backgroundJob.activeMs:0;
    } else if(backgroundJob.createdEpoch && now>=backgroundJob.createdEpoch) {
        uint64_t elapsed=uint64_t(now-backgroundJob.createdEpoch)*1000;
        backgroundJob.waitMs=uint32_t(std::min(uint64_t(UINT32_MAX-1),elapsed>backgroundJob.activeMs?elapsed-backgroundJob.activeMs:0));
    } else backgroundJob.waitMs=UINT32_MAX; // No wall clock across reboot: report unknown, not invented time.
    if(!photoJobs.store(backgroundBase,backgroundJob)) {uploadFile.close();backgroundHeld=true;message("Queue checkpoint failed",true);return;}
    photoBase=backgroundBase;photoStarted=backgroundAt;photoProgress={};photoTransferMs=0;sdWriteUs=0;sdBuffered=0;
    uploadFed=received=expected=0;imageCRC=0xffffffffu;receivedStart=streamingImage=photoTransferActive=false;
    requestPending=savePhoto=wantEffect=needsEffect=originalSaved=backgroundActive=true;lastPacket=millis();++requestId;
    imagePath=backgroundBase+"_FX.jpg.part";SD.remove(imagePath);
    if(!camera.startEffect(requestId,backgroundJob.style,backgroundJob.zoom,backgroundJob.mask,backgroundJob.config,backgroundJob.sourceBytes,backgroundJob.sourceCRC)) {
        abortImage("Cannot start background FX");return;
    }
    message("Uploading original for FX...");
}
