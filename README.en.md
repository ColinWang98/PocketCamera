# PocketCamera V2.10.0-rc2

[简体中文](README.md) | **English**

Use an **M5Stack Cardputer ADV** as a pocket camera with a keyboard and optional scroll wheel. Connect to a **Unit CamS3-5MP (U174-B / PY260)** over Wi-Fi to frame shots, take photos and browse the gallery. The ADV also plays music and records audio and video.

![Cassette player](docs/previews/music-tape.png) ![Playlist](docs/previews/music-list.png)

*Host-rendered player previews. The device font differs slightly.*

**Firmware pairing** — Use `V2.10.0-rc2` on the ADV and `V2.10.0-rc1` on the CamS3. The rc2 update adds Music features on the ADV only. The ADV splash screen still says rc1. Press L in Music to check for the new playlist.

## From capture to finished photo

1. Insert a FAT32 microSD card into the ADV and power the camera. The camera needs no card. Connect an optional Unit Scroll directly or through PaHub channel 3.
2. Open **Camera** and wait for live view. Press **Q** to choose a filter, JPEG quality, exposure compensation, white balance or aspect ratio. Confirm with **Enter**. Back in live view, press **Enter** to shoot.
3. Live view resumes once the source image is saved. Return to **Home** or **Gallery** to process up to 32 queued photos one at a time using their capture settings. Browsing the gallery keeps the job running. Reopening Camera stops the attempt and retains the job for retry.
4. For new jobs, the ADV verifies length and CRC, saves the finished image and completion record, then removes the temporary original. Failed jobs retain the source. Shots without filters, crop or zoom keep the original JPEG without recompression.

**Camera controls** — Shoot at 5MP with Standard, High or Space-saving quality. Preview quality is independent. Full-screen live view, a grid, a self-timer and shutter sound are available. Exposure compensation adjusts sensor steps. Manual shutter times and aperture settings are unavailable.

**Looks** — Try Kodak-inspired LUTs, Fuji-style `F-Sup400` and `F-Acros`, or GR-inspired `G-Pos2` and `G-Neg2`. Game Boy palettes crop both sides to a 128×112 composition before enlargement. [Preset sources](third_party/film_luts/ATTRIBUTION.md)

## Quick controls

| Screen | Keys and wheel |
| --- | --- |
| Camera | F changes style, V changes layout, `-` / `=` zoom, S opens settings |
| Composition | G toggles the grid, M changes aspect ratio, T cycles the 2 s / 10 s timer |
| Gallery | 8 photos per page, up to 200 items. Turn the wheel to page, use arrows to select and Enter to view |
| Select across pages | B enters or exits selection. Space, Enter or wheel press toggles a photo. A toggles the current page |
| Delete | D / Backspace shows the count. Enter confirms, Q cancels. During deletion, Q pauses remaining work and R resumes |
| Clean up old originals | C previews the count and space savings. Enter removes eligible originals after checking completion records and finished images |
| Music | L switches between tape and playlist. M cycles sequential, repeat one, repeat all and shuffle |
| Playback | Enter, Space or wheel press plays or pauses. Turn for volume, N / P for next or previous, `[` / `]` to seek about 5%, X to stop |
| Back | Top-left backtick key. Leaving Music stops playback |

**Check the count before confirming.** Deleting a capture removes its original, processed photo, settings and job. Deleted files cannot be restored. Confirmed deletions resume after reboot. The gallery decodes images incrementally and caches thumbnails. [Gallery and queue guide](docs/queue-gallery-v2.10.en.md)

Put MP3 or PCM WAV files in `/Music` on the card. The playlist loads up to 200 tracks. Browse without interrupting playback and press Enter to switch tracks. Chinese filenames may display incompletely. MP3 seeking is approximate. [Music guide](docs/music-v2.10.en.md)

## File transfer

Open Files and press Enter to enable the hotspot. Connect your phone or computer to the `PocketCamera` Wi-Fi shown on screen, then open `http://192.168.4.1` in a browser. The website needs no additional username or password. Joining Wi-Fi still requires its password. Capture and background filter processing pause while the file hotspot is active.

For USB access, leave the ADV on Files with the hotspot off. Install Python and `pyserial`, and replace `COMx` with the actual serial port.

```powershell
python tools/usb_files.py --port COMx list /DCIM
python tools/usb_files.py --port COMx get /DCIM/PHOTO_FX.jpg ./PHOTO_FX.jpg
```

USB mode does not mount a drive in File Explorer and cannot write to the card or delete files.

The camera and ADV connection defaults are in `shared/wifi_config.h` and must match. The camera AP password `PocketCam-2026` and API key are public firmware defaults, not unique per-device secrets. The photo download hotspot generates and stores its password once, reuses it across hotspot toggles and reboots, and displays it on Files.

## Build (Windows / PowerShell)

Install Git and Python, then run the following command from the project root.

```powershell
.\build.ps1 -InstallTools -Target all
```

PlatformIO, platform, and dependency versions are specified in the script and `platformio.ini`. Downloaded tools live in `.tools`, `.platformio`, and `.pio`, excluded from Git. Source code and required original third-party LUT resources are included in the repository.

| File | Purpose |
| --- | --- |
| `dist/PocketCamera-V2.10.0-rc2-ADV-app.bin` | ADV application for Launcher installation or an upgrade after verifying the partition layout |
| `dist/cams3-5mp-v2.10.0-rc1-app.bin` | Camera application. Verify the device partition table first |
| `dist/cardputer-adv-v2.10.0-rc2.bin` / `dist/cams3-5mp-v2.10.0-rc1.bin` | Full images including boot and partition data, for compatible first-time installations |

Use application binaries for routine upgrades. Do not write a full image over an ADV with an existing Launcher or overwrite camera NVS with a full image. The ADV application address depends on its Launcher partition layout. Never copy another device's address. This project's camera partition configuration starts the application at `0x10000`. Back up the device and verify the target partition and capacity before installation.

## Verification and known issues

Both applications were installed and verified. A K-P400 3:2 capture produced a verified 2592×1728 JPEG and the temporary original was removed. Music playback and controls were confirmed on the ADV. Occasional clicks during playback remain unexplained.

SD writes can still stall the interface. If preview returns HTTP 500 after a camera reset with `Resolution warm-up failed`, disconnect all camera power for five seconds and reconnect. This helped in one test. Recovery is not guaranteed. The 30-shot endurance run and five-run performance comparison remain pending.

After building both targets, run the Windows host checks from the repository root.

```powershell
python -m pip install --target .tools ziglang==0.16.0 Pillow pyserial imageio-ffmpeg
$env:PYTHONPATH="$PWD/.tools"
$env:PYTHONUTF8='1'
python tools/verify_queue_gallery.py
```

[Gallery validation](docs/validation-queue-gallery-2026-10-29.md) · [Music validation](docs/validation-music-2026-10-29.md)

## License

Application and shared code use **GPL-3.0-or-later**. The ten Kodak and Fuji reference LUTs use **CC BY-SA 4.0**. Vendor drivers retain their own licenses. Preset names describe independent approximations without manufacturer endorsement. See [LICENSE](LICENSE), [third-party notices](THIRD_PARTY.md) and [LUT attribution](third_party/film_luts/ATTRIBUTION.md).
