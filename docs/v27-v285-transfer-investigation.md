# V2.7 vs V2.8.5 transfer investigation

Read-only source/archived measurements investigation; no firmware change or flash in this investigation.

Evidence:
- .cache/usb-photo-inspection-20261019-012448/results.json: IMG_000010 V2.7.0 native original 2592x1944, 240851 bytes; FX 506451 bytes. No per-stage timing stored in V2.7.
- Same archive: IMG_000011 original 184878 + FX 477388 bytes, transfer_sd 2417 ms; IMG_000012 original 165821 + FX 436566 bytes, transfer_sd 4231 ms. V2.8 progress-era transfer was not universally slow.
- .cache/camera-photo-limit-runtime.log: recent original 2572415 bytes, 2592x1944, requested quality=0, SOI/EOI present. Different scene from archive; markers do not by themselves prove full JPEG validity.
- .cache/v285-photo-runtime.log: subsequent successful V2.8.5 original transfer_sd 21286 ms, total 22356 ms. This subsequent successful file size was not logged, so do not claim measured throughput using the preceding failed image size.

Source differences:
1. V2.7 sensor sequence: set_framesize -> set_quality(high?0:2). Current sequence: WB/mirror/flip -> quality -> exposure -> framesize; settings caches are updated without sensor readback. Hypothesis: resolution/control writes may affect compression state; needs same-scene controlled order comparison/readback, not proven from driver implementation.
2. V2.7 ADV drains available stream without fixed byte budget; current cameraTick limits each pass to 4096 bytes. Each pass also runs keyboard/scroll/UI/etc. This adds scheduling overhead but quantity is unmeasured. delay(1) is 1 tick with CONFIG_FREERTOS_HZ=1000, so alone ~0.63 seconds minimum-pass overhead for a 2.57 MB image, not an explanation for an extra 11 seconds.
3. Current progress requests use HTTP without Content-Length. Worker parses/CRC-checks CAM1 packets to detect End; main parses/CRC-checks again. V2.7 worker forwards a known byte length. Current CRC itself is faster (nibble lookup vs bit-by-bit), so duplicate parsing alone is not proven net slowdown.
4. Current saving UI redraws every 250 ms; measured full LCD flush ~13 ms, nominal screen push duty ~5.2%, plus unmeasured drawing time. Not evidence by itself for doubled duration.
5. SD.begin remains 20 MHz; Data packets remain up to 1020 JPEG bytes per imageFile.write; queue remains four 768-byte chunks. No source evidence SD was configured slower.
6. Current PaHub does address probe/channel select twice per poll (encoder + button), every >=30 ms. V2.7 already had direct Scroll polling; newer integration adds hub bus transactions. Not measured as the dominant cause.

Conclusion: strong observed change in JPEG volume across samples; suspect sensor control order/state before treating reception overhead as primary. User's remembered ~10 sec V2.7 duration has no matched file/scene timing here. Restore quality-after-resolution ordering in a controlled test, inspect actual JPEG dimensions/quantization and file size, then separate SD-write time from queue starvation and UI/scroll time. Preserve 5 MiB transfer safety fix; do not reduce photo quality or broadly roll back as a substitute for the test.
