param(
    [ValidateSet('adv','camera','all')][string]$Target='all',
    [switch]$InstallTools
)
$ErrorActionPreference='Stop'
Set-Location -LiteralPath $PSScriptRoot
if ($InstallTools) {
    python -m pip install --target .tools --cache-dir .cache/pip platformio==6.2.0 intelhex cryptography ecdsa bitstring reedsolo
    if ($LASTEXITCODE -ne 0) { throw 'PlatformIO installation failed' }
}
$env:PYTHONPATH=Join-Path $PSScriptRoot '.tools'
$env:PLATFORMIO_CORE_DIR=Join-Path $PSScriptRoot '.platformio'
$targets=if ($Target -eq 'all') { @('adv','camera') } else { @($Target) }
New-Item -ItemType Directory -Force dist | Out-Null
foreach ($item in $targets) {
    python -m platformio run -e $item
    if ($LASTEXITCODE -ne 0) { throw "Build failed: $item" }
    if ($item -eq 'adv' -and (Get-Item -LiteralPath '.pio/build/adv/firmware.bin').Length -gt 0x130000) { throw 'ADV exceeds the existing 0x130000-byte application slot' }
    if ($item -eq 'adv') { Copy-Item -LiteralPath '.pio/build/adv/firmware.bin' -Destination 'dist/PocketCamera-V2.10.0-rc2-ADV-app.bin' -Force }
    if ($item -eq 'camera') { Copy-Item -LiteralPath '.pio/build/camera/firmware.bin' -Destination 'dist/cams3-5mp-v2.10.0-rc1-app.bin' -Force }
    $out=if ($item -eq 'adv') { 'cardputer-adv-v2.10.0-rc2.bin' } else { 'cams3-5mp-v2.10.0-rc1.bin' }
    $size=if ($item -eq 'adv') { '8MB' } else { '16MB' }
    $env:PYTHONPATH=(Join-Path $PSScriptRoot '.tools')+[IO.Path]::PathSeparator+(Join-Path $PSScriptRoot '.platformio/packages/tool-esptoolpy')
    python -m esptool --chip esp32s3 merge_bin --flash_mode dio --flash_freq 80m --flash_size $size -o "dist/$out" `
        0x0 ".pio/build/$item/bootloader.bin" `
        0x8000 ".pio/build/$item/partitions.bin" `
        0xe000 '.platformio/packages/framework-arduinoespressif32/tools/partitions/boot_app0.bin' `
        0x10000 ".pio/build/$item/firmware.bin"
    if ($LASTEXITCODE -ne 0) { throw "Merge failed: $item" }
}
Get-FileHash -Algorithm SHA256 dist/*.bin | Format-Table
