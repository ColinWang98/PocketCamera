# V2.8.4 preview capacity and PaHub fix

Observed runtime errors rejected 50–75 KB native preview frames against the 48 KB buffer. The buffer now holds 96 KB and is allocated before the network worker. The 2 MB photo streaming limit is unchanged. This is a bounded buffer, not a guarantee for every possible JPEG size. Extra 48 KB RAM can cause the existing conservative local-LUT allocation check to fall back to camera-side processing. FPS improvement is not claimed.

User wiring: ADV Grove -> PaHub v2.1 at 0x70 -> labelled channel 3 -> Unit Scroll at 0x40. Production readScroll now selects mask 0x08 before reading encoder/button, and retains direct connection support when no hub responds. Selection errors stop the transaction and fail the read. No automatic selection of other hub ports.

Tests: preview_capacity_test.py reproduces rejection of 74597 bytes before the change and passes after; scroll_pahub_test.py reproduces inaccessible channel then passes channel selection/direct/failure cases; scroll_integration_test.py passes existing UI controls. ADV build passes, image fits original 0x130000 slot. Installed app SHA is in dist/diagnostics-v284/adv-pahub3.json. esptool verify_flash matched device digest. Camera unchanged.

Runtime evidence: .cache/v284-diagnostic-runtime.log, .cache/v284-capacity-runtime.log, .cache/v284-pahub-runtime.log. Capacity fix yielded continuous successful frames without image-limit events in the observed interval. PaHub fix changed register reads from ok=0 to ok=1. Captured delta=1 rotation events; user confirmed the requested menu/camera rotation and click exercise succeeded.

Diagnostic USB command PCDIAG? reports RAM/capacity and scans external I2C addresses. Serial logging remains enabled. Existing V2.8.4 release directory is preserved; corrected app is dist/diagnostics-v284/adv-pahub3.bin. It is app-only; do not write to 0x0.
