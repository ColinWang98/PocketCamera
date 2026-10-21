param([switch]$InstallTools)
$ErrorActionPreference='Stop'
Set-Location -LiteralPath (Split-Path $PSScriptRoot -Parent)
if ($InstallTools) {
    python -m pip install --target .tools --cache-dir .cache/pip ziglang==0.16.0
    if ($LASTEXITCODE -ne 0) { throw 'Test compiler installation failed' }
}
New-Item -ItemType Directory -Force .cache | Out-Null
$env:ZIG_GLOBAL_CACHE_DIR=Join-Path $PWD '.cache/zig-host'
& ./.tools/ziglang/zig.exe c++ -w -std=c++17 -Ishared tests/core_test.cpp -o .cache/core_test.exe
if ($LASTEXITCODE -ne 0) { throw 'Test compilation failed' }
& ./.cache/core_test.exe
if ($LASTEXITCODE -ne 0) { throw 'Core tests failed' }
foreach ($test in @('photo_feedback_test','mic_ring_test','camera_scan_test','camera_gui_test','menu_gui_test','gameboy_palette_test','photo_ui_test','runtime_status_test','buffered_preview_test','fullscreen_gui_test','film_presets_test','http_error_test')) {
    & ./.tools/ziglang/zig.exe c++ -w -std=c++17 -Ishared "tests/$test.cpp" -o ".cache/$test.exe"
    if ($LASTEXITCODE -ne 0) { throw "Test compilation failed: $test" }
    & "./.cache/$test.exe"
    if ($LASTEXITCODE -ne 0) { throw "Test failed: $test" }
}

& ./.tools/ziglang/zig.exe c++ -w -std=c++17 -Itests/stubs tests/wifi_scan_fix_test.cpp firmware/adv/WifiScanFix.cpp -o .cache/wifi_scan_fix_test.exe
if ($LASTEXITCODE -ne 0) { throw 'Wi-Fi wrapper compilation failed' }
& ./.cache/wifi_scan_fix_test.exe
if ($LASTEXITCODE -ne 0) { throw 'Wi-Fi wrapper test failed' }
& ./.tools/ziglang/zig.exe c++ -w -std=c++17 -Itests/speaker_stubs -Ifirmware/adv -I.pio/libdeps/adv/ESP8266Audio/src tests/speaker_output_test.cpp -o .cache/speaker_output_test.exe
if ($LASTEXITCODE -ne 0) { throw 'Speaker test compilation failed' }
& ./.cache/speaker_output_test.exe
if ($LASTEXITCODE -ne 0) { throw 'Speaker test failed' }
python tests/wifi_contract_test.py
if ($LASTEXITCODE -ne 0) { throw 'Wi-Fi contract test failed' }
python tests/camera_error_paths_test.py
if ($LASTEXITCODE -ne 0) { throw 'Camera error paths test failed' }

python tests/preview_refresh_test.py
if ($LASTEXITCODE -ne 0) { throw 'Preview refresh test failed' }

python tests/photo_request_gate_test.py
if ($LASTEXITCODE -ne 0) { throw 'Photo review request gate test failed' }

python tests/runtime_integration_test.py
if ($LASTEXITCODE -ne 0) { throw 'Runtime integration test failed' }

python tests/preview_mode_test.py
if ($LASTEXITCODE -ne 0) { throw 'Preview mode resize test failed' }

python tests/ui_commit_test.py
if ($LASTEXITCODE -ne 0) { throw 'UI single commit test failed' }

python tests/ui_allocation_test.py
if ($LASTEXITCODE -ne 0) { throw 'UI allocation fallback test failed' }

python tests/film_lut_reference_test.py
if ($LASTEXITCODE -ne 0) { throw 'Film LUT reference test failed' }

python tests/camera_radio_test.py
if ($LASTEXITCODE -ne 0) { throw 'Camera radio lifecycle test failed' }

python tests/media_gallery_test.py
if ($LASTEXITCODE -ne 0) { throw 'Browser media gallery test failed' }
python tests/usb_files_test.py
if ($LASTEXITCODE -ne 0) { throw 'USB read-only service test failed' }
python tests/usb_files_client_test.py
if ($LASTEXITCODE -ne 0) { throw 'USB file client test failed' }

python tests/photo_display_test.py
if ($LASTEXITCODE -ne 0) { throw 'Saved photo display test failed' }
python tests/photo_transport_test.py
if ($LASTEXITCODE -ne 0) { throw 'Saved photo transport test failed' }

python tests/photo_stream_test.py
if ($LASTEXITCODE -ne 0) { throw 'Full-size photo stream test failed' }
python tests/photo_decode_test.py
if ($LASTEXITCODE -ne 0) { throw 'Full-size vendor JPEG decode test failed' }

python tests/photo_sound_test.py
if ($LASTEXITCODE -ne 0) { throw 'Shutter PCM dispatch test failed' }

foreach ($test in @('photo_progress_test','photo_worker_test','photo_response_test')) {
    python "tests/$test.py"
    if ($LASTEXITCODE -ne 0) { throw "Photo progress test failed: $test" }
}
& ./.tools/ziglang/zig.exe c++ -O2 -UNDEBUG -std=c++17 -Ishared tests/lut_speed_test.cpp -o .cache/lut_speed_test.exe
if ($LASTEXITCODE -ne 0) { throw 'LUT benchmark compilation failed' }
& ./.cache/lut_speed_test.exe
if ($LASTEXITCODE -ne 0) { throw 'LUT equivalence/benchmark failed' }
& ./.tools/ziglang/zig.exe c++ -O2 -UNDEBUG -std=c++17 -Ishared tests/expanded_lut_test.cpp -o .cache/expanded_lut_test.exe
if ($LASTEXITCODE -ne 0) { throw 'Expanded LUT compilation failed' }
& ./.cache/expanded_lut_test.exe
if ($LASTEXITCODE -ne 0) { throw 'Expanded LUT exact equivalence failed' }
