$ErrorActionPreference='Stop'
Set-Location -LiteralPath (Split-Path $PSScriptRoot -Parent)
$env:ZIG_GLOBAL_CACHE_DIR=Join-Path $PWD '.cache/zig-host'
New-Item -ItemType Directory -Force .cache | Out-Null
& ./.tools/ziglang/zig.exe c++ -w -std=c++11 -Ishared tests/camera_gui_test.cpp -o .cache/camera_gui_test.exe
if ($LASTEXITCODE -ne 0) { throw 'Camera GUI test compilation failed' }
& ./.cache/camera_gui_test.exe
if ($LASTEXITCODE -ne 0) { throw 'Camera GUI tests failed' }
