# PocketCamera V2.10.0-rc1

**Music update:** cassette UI, sequential/repeat-one/repeat-all/shuffle playback, independent playlist browsing and seek. See the [Music guide](docs/music-v2.10.en.md).


**V2.10 candidate:** resumable gallery decoding, thumbnail caching, persistent cross-page batch deletion and final-only photo retention. Home/gallery navigation no longer cancels FX jobs. Host verification and device acceptance are tracked separately; see the [new usage and validation notes](docs/queue-gallery-v2.10.en.md).
[简体中文](README.md) | **English**

Wi-Fi camera and multimedia firmware for **M5Stack Cardputer ADV + Unit CamS3-5MP (U174-B / PY260)**. Photos, music, and video are stored on the ADV's FAT32 microSD card; the camera needs no card. Optional Unit Scroll support includes PaHub channel 3.

## Current status

Both firmware targets have been built, installed, and verified. Saving originals, deferred filter processing, and returning to the viewfinder were confirmed on hardware with V2.9.0. Sustained stability and performance of V2.9.1 are still being evaluated.

Updates on 2026-10-22: the browser gallery and complete photo downloads were confirmed by the user on hardware. The download hotspot password is generated once and persisted. Four additional street presets are included in the candidate source and application binaries, installed and flash-verified on both devices; their appearance still needs photographic validation: `F-Sup400`, `F-Acros`, `G-Pos2`, and `G-Neg2`. The first two come from a public film simulation collection; the latter two are original GR-inspired recipes. They add no controls. See the [street preset notes (Chinese)](docs/plans/2026-10-22-street-presets.md) and [LUT attribution](third_party/film_luts/ATTRIBUTION.md).

**Known issue:** after a camera software reset, sensor initialization succeeded but preview returned HTTP 500 with `Resolution warm-up failed` in the serial log. Disconnecting all camera power for about five seconds restored preview, as confirmed by the user. The cause remains unknown; this is not considered fixed, and a software reset does not guarantee recovery. The new buffer strategy still needs repeated capture, background processing, and viewfinder-return testing.

## Features

- 5MP originals with Standard / High / Space-saving photo quality; preview quality is independent.
- Save the original and resume the viewfinder first. Process the persistent SD filter queue one photo at a time while idle in the main menu or gallery, with up to 32 pending jobs. Returning to the viewfinder cancels the current attempt and retains the job.
- Kodak-reference LUTs, other approximate film looks, and four Game Boy palettes. Game Boy uses a 128×112 composition with side cropping preserved.
- Zoom, white balance, exposure compensation, aspect-ratio cropping, rule-of-thirds grid, self-timer, full-screen viewfinder, and shutter sound.
- Full-screen mode cards opened with Q; use the scroll wheel to select and confirm. The gallery shows eight thumbnails per page, supports whole-page scrolling, and confirms deletion of a capture's original, processed image, and job records.
- Music playback, audio recording, video recording, Wi-Fi settings, browser photo downloads, and read-only file access over USB serial.

Exposure compensation uses sensor steps, not reliable shutter times or aperture modes. Filter jobs are not guaranteed to run alongside live preview. Decoding 5MP thumbnails remains synchronous, so the gallery may briefly pause.

See [V2.9.1 controls and limitations](docs/mode-gallery-v2.9.1.en.md) and the [background processing design (Chinese)](docs/background-v2.9.0.md). V2.9.1's borrowed frame-buffer strategy supersedes that design's camera deinitialization/reinitialization approach.

## Controls

| Context | Controls |
| --- | --- |
| Camera | Enter: capture; V: viewfinder layout; F: style; `-` / `=`: zoom |
| Mode cards | Q: open; wheel or arrow keys: select; Enter / wheel press: edit and confirm |
| Settings and composition | S: settings; G: grid; M: aspect ratio; T: 2 s / 10 s self-timer |
| Gallery | Wheel: turn pages; keyboard: select individual photos; Enter: view; D / Backspace: deletion prompt |
| Deletion prompt | Enter: confirm; Q or backtick: cancel; deletes the capture's original, processed image, parameters, and job |
| Files | Enter: toggle download hotspot; USB read-only service is available with the hotspot off |
| Back | Top-left backtick key |

## File transfer

Open Files and enable the hotspot. Connect your phone or computer to the `PocketCamera` Wi-Fi shown on screen, then open `http://192.168.4.1` in a browser. The website needs no additional username or password; joining Wi-Fi still requires its password. Capture and background filter processing pause while the file hotspot is active.

For USB access, leave the ADV on Files with the hotspot off. Install Python and `pyserial`, and replace `COMx` with the actual serial port:

```powershell
python tools/usb_files.py --port COMx list /DCIM
python tools/usb_files.py --port COMx get /DCIM/PHOTO_FX.jpg ./PHOTO_FX.jpg
```

USB mode does not mount a drive in File Explorer and cannot write to the card or delete files.

The camera and ADV connection defaults are in `shared/wifi_config.h` and must match. The camera AP password `PocketCam-2026` and API key are public firmware defaults, not unique per-device secrets. The photo download hotspot generates and stores its password once, reuses it across hotspot toggles and reboots, and displays it on Files.

## Build (Windows / PowerShell)

Install Git and Python, then run from the project root:

```powershell
.\build.ps1 -InstallTools -Target all
```

PlatformIO, platform, and dependency versions are specified in the script and `platformio.ini`. Downloaded tools live in `.tools`, `.platformio`, and `.pio`, excluded from Git. Source code and required original third-party LUT resources are included in the repository.

Outputs:

| File | Purpose |
| --- | --- |
| `dist/PocketCamera-V2.9.1-ADV-app.bin` | ADV application for Launcher installation or an upgrade after verifying the partition layout |
| `dist/cams3-5mp-v2.9.1-app.bin` | Camera application; verify the device partition table first |
| `dist/cardputer-adv-v2.9.1.bin` / `dist/cams3-5mp-v2.9.1.bin` | Full images including boot and partition data, for compatible first-time installations |

Use application binaries for routine upgrades. Do not write a full image over an ADV with an existing Launcher or overwrite camera NVS with a full image. The ADV application address depends on its Launcher partition layout; never copy another device's address. This project's camera partition configuration starts the application at `0x10000`. Back up the device and verify the target partition and capacity before installation.

## Tests and packaging

After building, install host-test dependencies and run the existing tests:

```powershell
python -m pip install --target .tools ziglang==0.16.0 Pillow pyserial
$env:PYTHONPATH="$PWD/.tools"
$env:PYTHONUTF8='1'
New-Item -ItemType Directory -Force .cache | Out-Null
.\tests\run_tests.ps1
Get-ChildItem tests/*test.py | ForEach-Object {
    python $_.FullName
    if ($LASTEXITCODE -ne 0) { throw "Test failed: $($_.Name)" }
}
python tools/package_release.py
```

Host tests cover the protocol, file commit, queue, gallery interactions, filters, and memory boundaries. They do not replace hardware capture or FPS measurements. The 38 Python tests each passed after the recent changes, and both targets built successfully. A 30-photo hardware run and five same-condition performance comparisons have not yet been completed.

Git tracks source, tests, documentation, and required resources. Build outputs in `dist/` are suitable for separate GitHub Release attachments. Local tools, device backups, logs, and flashing scripts tied to development devices are excluded.

## License

Application and shared code use GPL-3.0-or-later. Vendor drivers and LUTs retain their own licenses and attribution. See [LICENSE](LICENSE), [THIRD_PARTY.md](THIRD_PARTY.md), and [LUT attribution](third_party/film_luts/ATTRIBUTION.md). Film names describe reference styles and do not imply manufacturer algorithms or brand endorsement.
