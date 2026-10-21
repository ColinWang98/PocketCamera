# Hardware diagnostic status — 2026-10-19

Preview is **not yet verified working**. Passing host tests and AP/sensor initialization messages do not establish a successful frame capture.

## Wireless authentication

- ADV failed WPA2 association with reason 15 (four-way handshake timeout); a phone also reported an incorrect password. Firmware readback confirmed that both ends used the expected SSID/password. Old ADV and old camera application controls also failed before the configuration repair.
- The camera merged image written at address 0 covered the NVS region. The original same-device backup contained an AP PMK entry matching the configured SSID/password; the failing NVS did not. Restoring only that camera's original NVS restored association and DHCP with the newer diagnostic applications: ADV received 192.168.4.2.
- This establishes that restoring the old NVS resolved authentication in this test. It does not isolate which individual NVS field caused the problem.
- Subsequent camera writes have targeted only application address 0x10000. Build/package scripts now include `cams3-5mp-v2.7.0-app.bin`, and README upgrade instructions preserve NVS. The complete address-0 image remains for first installation, with explicit configuration-loss warning.

## Remaining sensor/capture fault

- User confirmed that Wi-Fi connected but preview displayed HTTP errors. Disconnecting all camera power for five seconds did not restore preview.
- Temporary USB diagnostics found no first 5MP frame, and no QVGA frame. Driver VSYNC and DMA counters both remained zero. Later SCCB register transactions timed out. Register read values during these errors are not reliable sensor-state evidence.
- Restoring the original application extracted from `camera-before-v2.6-20261018-231943.bin` produced `ESP_ERR_NOT_FOUND` / `PY260 init FAILED` on a subsequent boot. A diagnostic build using the manufacturer's VGA startup size also failed sensor detection. These observations do not prove a hardware defect; USB supply, connections and sensor control still require investigation.
- Temporary self-test code and driver instrumentation were removed from deliverable source; diagnostic source/images/logs remain under `.cache` for comparison. The released V2.7 camera application was restored at 0x10000, with esptool hash verification.
- User was asked to try another USB data cable and a direct computer USB port, and reseat the external Grove adapter. No disassembly or shorting was requested. Awaiting this physical check and a successful preview/capture before claiming repair.

Computer Wi-Fi was never switched. Launcher partitions, photographs and music were not modified by these tests. Same-device backups and serial logs are retained locally under `.cache` and excluded from release archives.

## Formal application restore requested by user

After the user reported readiness and requested the latest application, both devices were checked again. Camera COM8 application at 0x10000 already matched the released V2.7.0 image byte-for-byte, so no redundant write was performed. ADV COM5 diagnostic application was backed up and replaced with released V2.7.0 only at the verified `pocket` partition, 0x640000 (capacity 0x130000). Independent post-write flash readback matched the complete application. Device MACs and on-device partition entries were checked before any write. Evidence: `.cache/release-restore-20261019-003637/result.json`. Real preview remains pending user confirmation; firmware restoration alone does not resolve or verify the preceding capture fault.
