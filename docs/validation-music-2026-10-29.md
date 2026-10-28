# Retro Music validation — 2026-10-29

ADV V2.10.0-rc2 based on queue/gallery commit cbf2587. Camera source/binary unchanged from V2.10.0-rc1.

- Full host regression: 76 PASS, zero FAIL (validation/music-host-2026-10-29.txt). Final additional WAV truncated-header/read-failure guard and actual audioTick controls were retested and passed after that full run.
- Separate SpeakerOutput test passed: EOF tail preservation, abort, PCM8 conversion, bounded output failure and buffer reclamation.
- Actual pinned WAV decoder tests cover mono/stereo 8/16-bit, aligned seeking, buffered reads, trailing chunks, seek failure, truncated headers and midstream read failures.
- Actual pinned libmad tests use generated CBR mono/stereo and VBR fixtures. Decoding after approximate seeks at 0/5/50/95% passes; host O3 and Os PCM outputs match. A VBR near-EOF failure was reproduced before adding bounded reservoir priming and passed afterward. Host compiler results do not measure ESP32 playback load or sample equivalence on every possible MP3.
- Independent review found fatal MP3 EOF classification and an empty-library basename bug; both fixed and reviewed again. Tests additionally distinguish no-PCM / partially decoded fatal streams from natural EOF.
- UI tests cover both views, all four modes, long titles, empty/error states and 240x135 bounds. Previews call the production drawing function; their host font is approximate, not a hardware screenshot.
- Final ADV binary: 1242016 bytes, SHA-256 `f75231dd8f60a5eb60c0798912672a11dc06cc68f5b49a9b42ed1ba15552727a`. Fits the unchanged 0x130000-byte slot with 3168 bytes spare. Build log: `.cache/build-music-final-guard.log`.
- Baseline firmware/source package: `backups/before-retro-music-20261029`. App-only installer verifies the expected old app, backs up the whole application slot and protected headers, writes and verifies the app, and compares partition/NVS/OTA header bytes.

## Physical acceptance

Final app installed and readback-verified. Backup in the original checkout: `backups/installed-before-v291-adv-20261029-015948`; protected partition/NVS/OTA header bytes are identical before/after. The previous baseline also remains in `backups/before-retro-music-20261029` in this worktree.

User confirmed "界面与播放正常" after the request to check Music playback, L/M keys and Scroll volume/pause. This is a successful functional smoke test. Measured MP3 CPU headroom, underrun counts and long playback remain unmeasured; no exhaustive stability claim is made.
