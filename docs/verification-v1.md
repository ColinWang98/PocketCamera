# V1 verification — 2026-10-18

Hardware: no physical ADV/camera/Scroll execution has been performed. Bluetooth serial ports visible on the host are not evidence of attached hardware. No device was flashed.

## Completed checks

- PlatformIO espressif32 6.12.0, Arduino ESP32 2.0.17: ADV and camera compile and link successfully.
- Pinned ADV libraries: M5Cardputer1.1.1, M5Unified0.2.26, M5GFX0.2.33, ESP8266Audio2.0.0.
- CamS3-5MP uses M5Stack's vendor camera fork, with MEGA_CCM/PY260 enabled and OPI PSRAM linked. Not a substituted OV2640 driver.
- Native C++ assertions: CRC32 known vector, valid packet parse, corrupt packet rejection, oversize rejection, stream recovery, zoom bounds and crop geometry, unchanged Original pixels, monochrome equality, six additional colour styles, WAV/AVI header fields.
- Red/green evidence: core test first failed with missing core implementation; style expansion test failed on unchanged output for new profile7 before presets7–12 were implemented; subsequent test runs pass.
- Synthetic320×240 JPEG wrapped in5-frame MJPEG AVI using production header code; FFmpeg decoded it without errors. PCM WAV has one channel,16-bit samples,16kHz and16000 frames according to Python's standard wave reader.
- Read-only independent code review, followed by fixes and second review. Corrected five runtime findings: sensor quality enum, camera cancel handling, zoom preview scaling, failed AVI frame writes, and video preview inheriting photo settings. Reviewer found no additional important retained-frame ownership or overflow issue for2592×1944 input.
- Photo effect generation retains and downscales the same captured5MP JPEG; it does not take a second exposure for the effect copy.
- GB-Cam addition: native assertions pass for four gray levels before JPEG encoding, a repeating4×4 dither matrix, centered8:7 cropping and output-buffer sentinels. Independent read-only review found no defects in BGR conversion, all four zoom geometries for320×240/324×243 inputs, or allocation/free paths. The feature is a visual approximation, not a sensor emulator; JPEG can introduce intermediate gray levels.

## Not verified

All actual I/O, timing and performance: power/current, PY260 startup and resolution changes, USB/UART transitions, JPEG peak size, SD throughput, audio DMA, physical button/Scroll direction, actual preview/recording FPS, sensor colours, low-light behaviour and battery life. Compile size reports do not measure peak runtime heap.

V1 does not implement full-resolution film processing, grain controls, microphone audio in video, video playback, file upload or photo deletion. See README for the release feature matrix; see hardware-checklist.md for physical acceptance.
