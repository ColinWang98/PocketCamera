# Flashing PocketCamera

[简体中文](flashing.md) · [Overview](../README.en.md) · [Download v2.10.0-rc2](https://github.com/ColinWang98/PocketCamera/releases/tag/v2.10.0-rc2)

Photography requires two devices running separate firmware. Flash the camera first, then the ADV. Connect only one device to the computer at a time. Skip the camera update if it already runs the matching rc1.

## 1. Choose one asset per device

| Target | File |
| --- | --- |
| Cardputer ADV, standalone installation | `cardputer-adv-v2.10.0-rc2.bin` |
| Cardputer ADV, keep Launcher | `PocketCamera-V2.10.0-rc2-ADV-app.bin` |
| Unit CamS3 5MP (U174-B / PY260), first install | `cams3-5mp-v2.10.0-rc1.bin` |
| Camera with the existing project layout, app upgrade only | `cams3-5mp-v2.10.0-rc1-app.bin` |

**Back up first.** Full images start at `0x0` and overwrite the bootloader, partition table and configuration area. A full ADV flash replaces Launcher and its multi-app layout. To keep Launcher and other apps such as EMBER, use section 4 for the ADV. The camera image replaces the factory firmware. The 2MP camera is unsupported.

Download `SHA256SUMS.txt` from the same release. Compare each file with its entry using `Get-FileHash .\filename.bin -Algorithm SHA256` in PowerShell. GitHub's source archives are for building.

## 2. Put the camera into download mode

1. Verify the **Unit CamS3 5MP** model. If the installed firmware supports automatic download mode, try the supplied Grove2USB-C adapter and a USB data cable first.
2. For manual entry or a first flash, disconnect all power. Follow the [official pin diagram](https://docs.m5stack.com/en/unit/Unit_CamS3-5MP) and bridge **G0 and GND** on the separate headers. Leave the single four-pin Grove port for the adapter. Stop if you cannot identify the pins. Never bridge the Grove connector.
3. With the jumper in place, power up via the adapter and identify the new port. Close serial monitors using it. Flash the camera in section 3.
4. After success, disconnect power, remove the jumper and power up normally. Look for `AP ready` and `PY260 ready` at 115200 baud.

## 3. Full installation with M5Burner or a local BIN

**M5Burner** — If the matching PocketCamera entry is available, check its device and version, select Download → Burn, choose the USB port and press Start. Wait for confirmation before cycling power. GitHub releases and the M5Burner catalog are separate. If no matching entry exists, use the local BIN method.

**Local BIN** — Open PowerShell in the download folder. Replace COM8 or COM5 with the actual port, which may change in download mode. Verify ESP32-S3 and flash capacity with `flash_id` before writing. Expect 16 MB for the camera and 8 MB for the ADV. To back up flash before writing, use `python -m esptool --chip esp32s3 --port COM8 read_flash 0 all camera-backup.bin`. Change both the port and backup name for the ADV. Keep backups private.

```powershell
python -m pip install esptool==4.9.0
python -m esptool --chip esp32s3 --port COM8 flash_id
```

For a first camera installation, run the following command. Only if you have verified [the camera partition layout](../camera_partitions.csv) and active app address, an app-only upgrade can replace the final address and filename together with `0x10000 cams3-5mp-v2.10.0-rc1-app.bin`. Never guess the offset.

```powershell
python -m esptool --chip esp32s3 --port COM8 write_flash 0x0 cams3-5mp-v2.10.0-rc1.bin
```

**Standalone ADV only.** Disconnect the camera. Switch the ADV OFF, hold G0 while connecting the USB data cable and release G0 after power-up. See the [official download mode guide](https://docs.m5stack.com/en/guide/cardputer_adv/restore_factory). Check the port and capacity before running the write command. Wait for verification, unplug and switch ON.

```powershell
python -m esptool --chip esp32s3 --port COM5 flash_id
python -m esptool --chip esp32s3 --port COM5 write_flash 0x0 cardputer-adv-v2.10.0-rc2.bin
```

## 4. Keep Launcher on the ADV

1. Copy `PocketCamera-V2.10.0-rc2-ADV-app.bin` to a FAT32 microSD card, eject it safely and insert it in the ADV.
2. Open the [Launcher](https://github.com/bmorcelli/Launcher/wiki) SD menu and select that file. Verify that the target is the existing PocketCamera slot or a sufficiently large unused slot. This binary is 1,242,016 bytes.
3. Cancel if prompted to repartition or format, if space is insufficient, if the image is rejected or if the destination is unclear. App image support varies by Launcher version. Do not fall back to a full flash to bypass a warning.
4. Launch PocketCamera after installation. Never flash the app-only file at `0x0` or reuse an ADV offset from another device.

## 5. Verify and troubleshoot

- Put the card in the ADV and power the camera. Open Camera and wait for automatic connection to `PocketCam-xxxxxx`. The computer stays on its usual Wi-Fi. Files uses a separate `PocketCamera` hotspot for downloads.
- Press Enter to shoot, then return to Home or Gallery for processing. Press L in Music to check the new playlist. The ADV rc2 splash screen still shows rc1.
- If no port appears, check the data cable, adapter and download mode. If preview fails, check the jumper is removed. For HTTP 500, disconnect all camera power for five seconds and reconnect. Check the serial log if it persists.
- Both apps were verified on development hardware. Full images passed static checks. First installation on blank hardware and flashing through M5Burner remain untested. Finish jobs or back up the card before rolling back. Older firmware cannot read the new queue format.
