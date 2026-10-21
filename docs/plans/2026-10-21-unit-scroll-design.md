# Unit Scroll control — V2.8.2

User confirmed that frame-size adjustment means digital zoom. Keep the four existing
zoom levels (1, 1.25, 1.5, 2), composition masks and keyboard shutter unchanged.

## Controls

- Camera: rotation changes zoom; press toggles zoom / exposure compensation.
- Panel and fullscreen HUD: amber highlights the active parameter; both values remain visible.
- EC uses seven PY260 sensor steps (-3 through +3), not calibrated photographic EV.
- Camera input is locked during countdown, queued/saving photographs and post-shot review.
- Home: rotate selection and press to enter. Gallery: rotate photo and press to open/close grid.
- Existing music volume / pause behavior remains. Keyboard zoom remains independent of the wheel mode.

## Camera protocol

The local capture options gain a fifth byte carrying the vendor exposure enum:
0 neutral, 1 +1, 2 -1, 3 +2, 4 -2, 5 +3, 6 -3.
HTTP `ec` is an optional integer 0..6; omitted requests use neutral, so old ADV clients
can use the new camera firmware. New ADV always sends `ec`, including zero, and therefore
requires the new camera firmware. Install camera first.

The source of this mapping is `lib/PY260Camera/sensors/mega_ccm.c:set_exposure_ctrl`,
which writes `EXP_COMPENSATE_REG`. The sensor is updated only when the value changes;
two frames are discarded before delivering a changed exposure. Actual settling time
must be checked on hardware. Retained-photo processing never changes the exposure.
Shutter snapshots include exposure, and the sidecar JSON records `exposure_step`.

## Verification and installation constraints

Host tests exercise the real input handler, snapshot-to-worker packet path, HTTP
handler, sensor preparation with I2C failures, and both HUD layouts. Both PlatformIO
targets must build. This does not establish hardware rotary direction, button behavior,
exposure calibration or successful physical installation.

ADV app must fit the previously observed 0x130000-byte slot. Do not repartition or
write a merged image. Recheck live partition layout before any USB flash because the
user has installed other applications since the previous inspection. Preserve camera
NVS and both devices' Launcher/data. No computer Wi-Fi changes.
