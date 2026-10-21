# Buffered preview, dimming and live status

Scope: ADV only; existing camera V2.3.0 supports all styles. Allocate a 152x99 RGB565 M5Canvas (~30KB) on camera entry and free on exit. Decode JPEG and draw composition/timer offscreen, then push once. Failed allocation/decode does not push or clear the LCD. Keep saved-media byte streams unchanged.

Idle: 30 seconds without human input dims backlight from120 to25. Keyboard/encoder activity wakes normally without consuming the action. Capture, self timer, review, recording, playback and file server inhibit dimming and restart idle time. No sleep, radio configuration changes or NVS writes.

Status: measure successful displayed frames, expose actual FPS, Wi-Fi scan/join/retry/live/stalled states and RSSI. Cache TF free space, refresh at most every5 seconds away from recording/capture/download. Show free space in camera/home/settings and buffer/heap diagnostics in Settings. Periodic home updates repaint chrome only, preserving icon tiles. Use bounded stale detection and wrap-safe millisecond timers.

Verification: real renderer template with recording sprite asserts exactly one push after successful complete draw and none after decode failure; idle/FPS/stale wrap and boundary tests; camera/home drawing bounds and chrome-only preservation tests; existing audio/media/transport/photo tests; ADV build and image/component hash checks. Hardware smoothness, memory margin and power savings require physical acceptance.
