$ErrorActionPreference='Stop'
Set-Location -LiteralPath (Split-Path $PSScriptRoot -Parent)
$env:ZIG_GLOBAL_CACHE_DIR=Join-Path $PWD '.cache/zig-host'
New-Item -ItemType Directory -Force .cache,docs/previews | Out-Null
& ./.tools/ziglang/zig.exe c++ -w -std=c++11 -Ishared tests/render_camera_gui.cpp -o .cache/render_camera_gui.exe
if ($LASTEXITCODE -ne 0) { throw 'Camera GUI renderer compilation failed' }
& ./.cache/render_camera_gui.exe docs/previews
if ($LASTEXITCODE -ne 0) { throw 'Camera GUI preview rendering failed' }
python tools/render_camera_gui.py
if ($LASTEXITCODE -ne 0) { throw 'Camera GUI PNG rendering failed' }
