# Fullscreen viewfinder with edge HUD

ADV-only display change. V cycles Panel / Full fit / Full crop when no capture, timer, review or recording is active. Default remains Panel. Full fit retains whole source aspect; Full crop fills240x135 via centered view-only crop, never stretches or changes saved JPEG/AVI. Both full layouts need a240x135 RGB565 sprite (64,800 pixel bytes), versus30,096 panel bytes. Allocate only one sprite; mode switch deletes old, attempts target, and restores old layout on allocation failure. No Flash settings writes.

Edge HUD: style/zoom, battery, framing/grid/timer or recording time at top; actual FPS/link/RSSI/card/sound at bottom. Temporary busy/error messages occupy a second edge line only while needed. Render HUD into offscreen canvas with frame before push, and update edge-only status between frames without touching center. Countdown centered according to selected viewport. Post-shot review uses whole saved photo within current viewport plus HUD.

Verify geometry for4:3 and8:7 fit/crop, preview-only crop, sprite bounds, failed resize fallback and allocation release. Preserve all former buffer/photo/timer/audio/power tests, render synthetic full previews from real HUD functions, build ADV and validate install image/hash. No camera flash required for this feature; GB colors still require cameraV2.3.0.
