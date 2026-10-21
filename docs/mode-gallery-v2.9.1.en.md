# ADV V2.9.1: mode cards and gallery

[简体中文](mode-gallery-v2.9.1.md) | **English**

Both devices are updated to V2.9.1. The background protocol and capture-parameter records remain compatible with 2.9.0.

## Controls

- In Camera, press **Q** to open full-screen cards and pause preview requests. Turn the wheel to select filter, photo quality, exposure compensation, white balance, or aspect ratio. Press to edit, then press again to confirm and resume preview. Arrow keys and Enter also work.
- While editing, Q or backtick discards the draft and returns to category selection; Q at category selection closes the panel. S still opens the original settings menu. In the viewfinder, the wheel retains its zoom control and press-to-switch exposure compensation interaction.
- Exposure is shown as sensor compensation steps, not calibrated EV or shutter seconds. No unverified slow-shutter or aperture modes were added.
- The thumbnail gallery shows eight items per page. The wheel turns whole pages; the keyboard selects individual items. In single-photo view, the wheel switches photos one at a time.
- **D / Backspace** opens deletion confirmation; **Enter** deletes; **Q / backtick** cancels. Deleting a captured photo also deletes its original, filtered output, parameters, and pending job. An ordinary imported JPG is deleted on its own.
- Background processing pauses during deletion confirmation. The job is persisted as completed before removing images to prevent regeneration after power loss or a partial deletion failure. On failure, a retry prompt remains and surviving files are retained.

## Performance changes

The gallery reuses its file list while valid, draws the layout first, and loads thumbnails one at a time afterward. Background-progress redraws no longer repeatedly decode a single-photo view. Free-space reporting no longer scans the FAT every five seconds: it runs once when the main menu first becomes idle, and at most once per minute while Settings is idle. Displayed free space is therefore cached.

Hardware logs showed that opening primary, temporary, and backup job records for old photos without `.fxjob` files generated many errors, taking about 50 ms per attempt. The firmware now enumerates existing records and checks existence before reading. A host regression test with 100 old photos makes zero job-file opens, while recovered records are still counted only once.

5MP JPEG thumbnails still require decoding, which is not yet interruptible; completely pause-free page turns are not promised.

Kodak LUTs reuse the last 14,739 bytes of the 96 KiB preview buffer instead of allocating additional heap. A locally filtered preview larger than 83,565 bytes is stopped before writing and falls back to camera-side processing; other large frames invalidate the LUT cache. SD photo writes use only the first 8 KiB and do not overwrite the LUT. Color precision is unchanged. Zoom above 1× still needs camera-side processing; actual FPS must be measured for each case.

After three consecutive preview HTTP connection failures, the ADV reconnects to the hotspot to avoid remaining on a stale connection after a camera reboot. This reconnect path does not run while saving a photo.

## Camera recovery after background processing

Hardware logs confirmed `frame buffer malloc failed` during camera reinitialization in the old background flow, followed by `camera sensor not ready`. V2.9.1 instead borrows the driver's already-allocated, sole JPEG frame buffer to receive a job's original image, returning it after completion, cancellation, or error. The driver does not start DMA in that buffer while it is checked out. Each job therefore no longer tears down and rebuilds the camera.

PY260 buffer capacity is fixed at 5 MiB; the interface still checks upload length, CRC, and JPEG validity. Allocation rules for other sensors are unchanged. This supersedes the V2.9.0 design that released the camera and separately allocated upload memory.

## Installation verification

The first V2.9.0 installation on 2026-10-21 wrote and verified the application at `0x640000`, matching the partition table at that time, but a captured photo log still contained 2.8.0. A subsequent read found a changed partition table: `pocket` mapped to `0x250000` with capacity `0x130000`. Reading the current slot's application header and verifying the whole application confirmed that V2.9.0 was also present at the new location. The old log therefore cannot establish the current runtime version or validate the new queue; fresh runtime logs are required.

The V2.9.1 installation tool strictly checks the current layout, backs up the entire current application slot, and writes only that slot. It checks the partition table, NVS, and OTA selection records before and after writing. Long USB reads previously timed out or returned corrupted data; those failures did not trigger writes. The complete backup was ultimately assembled by verifying the local V2.9.0 image against the device's whole-image digest and reading the remaining slot tail. If the layout changes again, the tool stops rather than repartitioning.

## Validation

New tests cover mode-card screen bounds, draft cancellation/confirmation, independent quality settings, and error state during deliberate preview pauses; gallery pagination, caching, deletion confirmation/failure, and power-loss points; and prohibiting FAT space scans in gallery and viewfinder. Installed runtime version, background behavior, and actual frame rate need separate hardware logs.

Additional tests cover driver frame borrowing/return, upload capacity and error cleanup, LUT buffer boundaries, and HTTP reconnection. Thirty host borrow/return cycles do not constitute a 30-photo hardware acceptance test. Five performance comparisons, 30 consecutive hardware captures, and actual FPS measurements remain outstanding.

After installation, `Resolution warm-up failed` occurred once, with `Camera HTTP response error` on the ADV. Memory allocation and sensor initialization succeeded after a software reset, but frame acquisition still timed out. Disconnecting all camera power for about five seconds restored preview, as confirmed by the user. Its cause remains unknown; recovery by a cold start is recorded as a known issue, not a firmware fix.
