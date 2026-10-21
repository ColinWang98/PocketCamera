# Exact full-resolution LUT acceleration

Measured K-P400 3:2 photograph on V2.8: filter15.385s, total31.015s. Optimize only the camera's full-size LUT path. Preserve pixel output, 5MP/crop dimensions, JPEG quality90, previews and all other styles.

1. Expand the active17x17x17 RGB lattice along the red axis to256x17x17x3 bytes (221,952 bytes). Store the exactly rounded first-axis interpolation for every8-bit red value. Each output pixel then needs9 instead of21 scalar blends, retaining the original green/blue rounding order.
2. Allocate the optional table in PSRAM after essential photo buffers AND encoder initialization. If allocation fails, use the current exact algorithm. Release the table after each capture. Include table preparation in filter timing. Do not write this table to Flash or SD.
3. Verify exact output across all16,777,216 RGB colors for all8 presets; compare actual encoded JPEG bytes with and without the table; exercise allocation failure/cleanup and measure host throughput. Build camera only, verify image/partition size, back up and flash its app only if checks pass. Existing ADV2.8 and USB tools remain compatible.
4. Request a matching K-P400,1x,3:2 shot and read real timing via USB. Report measured result without promising a target duration or presenting host benchmarks as device speedups.
