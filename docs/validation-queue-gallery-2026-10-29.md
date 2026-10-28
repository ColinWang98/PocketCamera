# Queue/gallery candidate validation — 2026-10-29

Candidate: V2.10.0-rc1, based on 26a5db6.

- 70 host regression executables/scripts passed. See [full list](validation/queue-gallery-host-2026-10-29.txt).
- Both PlatformIO environments build with pinned ESP32 platform 6.12.0.
- ADV has no PSRAM; gallery and CRC scratch reuse the existing JPEG allocation.
- MCU decoder output matches the pinned original for all four scales, grayscale/color, subsampling, restart markers, odd edges and 5MP.
- LUT equivalence includes all 16,777,216 RGB inputs for each of 12 LUTs; fixed row dispatch is also compared with the original film functions.
- Fault injection covers 39 completion commit cuts and 59 deletion cuts, metadata/removal errors, immediate pause, restart, imported JPG isolation and bounded queue overflow recovery.
- Independent review identified buffer overlap, early pause, queue overflow, recovery starvation, recording playback, identity/deduplication and partial-flush bugs; these were corrected before candidate packaging.

## Initial candidate artifacts (superseded below)

- `PocketCamera-V2.10.0-rc1-ADV-app.bin`: 1244144 bytes; SHA-256 `620f13964dbca22ebcd9f02f5f3a0cbf73491c0761fb5d6f989dabc5a0e32e62`.
- `cams3-5mp-v2.10.0-rc1-app.bin`: 1006160 bytes; SHA-256 `cb5a2bcc23b6eff345bc5355c7af472d63f8b239fa5783c490e128b2f25f2a8f`.

## Hardware acceptance

App-only installation uses backups and verification of the partition/NVS/OTA header region. Both app-only installers completed readback verification. ADV backup: `backups/installed-before-v291-adv-20261029-001650`; camera backup: `backups/installed-before-cams3-5mp-v2.10.0-rc1-app-20261029-001348` in the original checkout. Partition/NVS/OTA header bytes matched before and after writing.

Five-run same-JPEG before/after comparisons, compact-LUT internal-RAM measurements, 30-photo endurance, physical SD faults and measured key-response P95 remain pending. The production build retains the existing expanded LUT. Host timings are not ESP32 performance figures. No fixed capture-time or P95 claim is made.

Initial hardware check: Wi-Fi association succeeded, but camera returned `Resolution warm-up failed` (approximately 4 seconds per attempt). The user subsequently reported that disconnecting all camera power did not clear the HTTP error; a warm-reset-only explanation is not established. No hardware speedup is claimed.

Further device check: the Home footer reported `FX 1 Camera transfer interrupted`; a retry was reported stuck at 4%. Only camera COM8 enumerates on the PC; ADV COM5 is absent, including USB PnP inventory. Camera-only capture showed framebuffer borrow/return without a processing-completion record. Root cause is unconfirmed. A diagnostic camera build adds upload byte/CRC/rejection and socket-send failure logs; host upload and all-29-style stream tests pass. Hardware acceptance remains incomplete.

Diagnostic camera app installed with readback verification: `cams3-5mp-v2.10.0-rc1-fx-diag-app.bin`, 1006672 bytes, SHA-256 `2f5c2348b8091b8e58b9e9e0be58fe331ecfdfa1800232da7baaa0aa9bdcbb70`. Backup: `backups/installed-before-cams3-5mp-v2.10.0-rc1-fx-diag-app-20261029-003639`. Two post-software-reset requests (IDs 4 and 5, style 18, source 170722 bytes) rejected with HTTP 503 `Camera upload buffer unavailable` after approximately 4 seconds, before reading the upload. This establishes a framebuffer acquisition failure in those attempts, not the cause of the earlier transfer interruption. Cold-start diagnostic capture is pending.

Cold-power diagnostic capture (`.cache/device-v210/COM8-fx-cold.log`) then established two upload timeouts: ID 6 received 0/170722 bytes, idle 8001 ms; ID 7 received 13724/170722 bytes, idle 8001 ms, HTTP 408. The camera borrowed its buffer successfully in both cold-start attempts. User reported upload progress stuck at 4% then 13%. This separates the software-reset framebuffer issue from the upload stall. After swapping USB cables, both ADV COM5 and camera COM8 enumerate; simultaneous logging is active for the next retry.

ADV memory experiment: the synchronized trace shows a responsive main loop during an upload that stopped after 1024/170722 bytes, with only 22220 bytes free before Wi-Fi scan. The background/idle JPEG workspace now shrinks to 40960 bytes, restoring 98304 before photo/video entry; allocation failure leaves the old allocation intact and blocks preview requests at the smaller size. This releases 57344 bytes without changing photo resolution or LUT precision. Installed app: `PocketCamera-V2.10.0-rc1-memory-ADV-app.bin`, 1244320 bytes, SHA-256 `d3a719acf595219ec9300169bf3b6ee7ef72631bc836f13ffd48c5b540ba76a0`; backup `backups/installed-before-v291-adv-20261029-005309`. Host suite: 69 passed plus the UI-allocation fixture passed on rerun after correcting its extraction boundary (70 total). Upload improvement remains a hypothesis pending the next device retry. Startup also recorded individual SD recovery steps of 60–390 ms; these exceed the target and remain to be addressed.

The first memory-build retries were rejected by the camera before upload with HTTP 503 `Camera upload buffer unavailable`; ADV reported a peer reset. This does not validate or refute the ADV upload-memory hypothesis. Camera upload now first allocates independent compressed-source PSRAM when at least 512 KiB remains for processing; larger/allocation-failed requests retain the checked-out-frame fallback. This removes the fresh-frame dependency for the failing 170722-byte saved JPEG. Added host failures reproduce the old behavior when sensor acquisition is unavailable; the new owned-buffer tests, fault cleanup, fallback and 29-style streaming all pass. Camera artifact: `cams3-5mp-v2.10.0-rc1-owned-app.bin`, 1006768 bytes, SHA-256 `b39e580df7ca10ea0df4691261d17c58cbae570d33be971107257c05e022fb14`. Live preview recovery and full hardware acceptance remain unverified.

First successful hardware retry with both changes: IMG_000116, style 18, zoom 0, mask 2. Upload 170722/170722 bytes, CRC valid, 536 ms at camera (556 ms ADV upload/response). Camera FX output 455686 bytes, success=1; decode 3577 ms, filter 6395 ms, encode CPU 4352 ms, writer 515 ms, processing wall 17303 ms. ADV validated and renamed the FX, recording attempt 19494 ms and SD data writes 274 ms; remaining heap 93956 bytes. Its final progress packet reports decode 3475 ms due to the existing progress throttle; camera completion log is the more complete CPU timing. Commit/metadata steps still stalled the UI about 0.74–0.83 s. One successful attempt establishes recovery, not five-run performance or 30-photo reliability. Return-to-camera and final cleanup inspection are pending.

Return-to-Camera report: user said Camera did not react. Logs showed unfinished gallery enumeration continuing in Home, with 0.3–0.4 s directory operations; later PCDIAG showed 148676 bytes free and largest block 131060, so allocation failure was not established. Maintenance now pauses ordinary directory scans outside Gallery/Music/Recorder and resumes them on return; page entry closes irrelevant scans before allocation, and Home displays error status. A production-scheduler regression fails with the old condition and passes with the new one. `photo_response_test` extraction was updated for the changed comment and passed. ADV artifact `PocketCamera-V2.10.0-rc1-home-ADV-app.bin`, 1244496 bytes, SHA-256 `f70474e9db5c2637c076abc684df4ced2c510190587aafbfe6dbf3d7bb243559`. Live preview remains pending.

Final read-only device inspection: IMG_000116 PCJ2 state Done, retention 2, FX CRC 1580418967; original read reports missing. Full USB download of FX (455686 bytes) matches CRC and decodes at 2592x1728. IMG_000117 Original (197027 bytes) matches CRC 3375964182 and decodes at 2592x1944. User confirmed preview works; ADV logs show subsequent live frames and capture. A proposed 10 MHz experiment was compiled but never installed; source restored to 20 MHz and camera build hash matches the installed owned-buffer app. Intermittent software-reset frame warm-up remains unresolved rather than claimed fixed. Independent review of new memory paths found and closed missing-scratch cleanup and hidden-Home-error edges; fault regression and reviewer confirmation completed.

## Final installed candidate

Final host suite: 70 PASS, no failures (`.cache/validation-guard-final.log`); both targets built successfully. ADV final guard build was installed with full app readback verification. Backup: `backups/installed-before-v291-adv-20261029-012020`; partition/NVS/OTA header bytes are unchanged. Camera remains the verified owned-buffer build, backup `backups/installed-before-cams3-5mp-v2.10.0-rc1-owned-app-20261029-005903`.

| Target | Bytes | SHA-256 |
| --- | ---: | --- |
| ADV | 1244976 | `80d57c9749c2e945f9693f6c7b8fb5d5d4490505082310b4f7ace2e4be3435c1` |
| CamS3 | 1006768 | `b39e580df7ca10ea0df4691261d17c58cbae570d33be971107257c05e022fb14` |

ADV fits the existing 1245184-byte application slot with 208 bytes spare; future changes must recheck this limit. Release directory: `dist/queue-gallery-v2.10.0-rc1-verified`. This is a candidate with the single-photo hardware checks above, not completion of the full hardware acceptance plan.
