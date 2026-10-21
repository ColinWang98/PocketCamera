param([switch]$InstallTools)
$ErrorActionPreference='Stop'
Set-Location -LiteralPath (Split-Path $PSScriptRoot -Parent)
if ($InstallTools) {
    python -m pip install --target .tools --cache-dir .cache/pip pillow imageio-ffmpeg ziglang==0.16.0
    if ($LASTEXITCODE -ne 0) { throw 'Test dependency installation failed' }
}
$env:PYTHONPATH=Join-Path $PWD '.tools'
$env:ZIG_GLOBAL_CACHE_DIR=Join-Path $PWD '.cache/zig-host'
New-Item -ItemType Directory -Force .cache | Out-Null
& ./.tools/ziglang/zig.exe c++ -w -std=c++17 -Ishared tests/media_fixture.cpp -o .cache/media_fixture.exe
if ($LASTEXITCODE -ne 0) { throw 'Fixture compilation failed' }
python tests/verify_media.py
if ($LASTEXITCODE -ne 0) { throw 'Media verification failed' }
