# One-step workflow: embed logo, upload in Arduino IDE, then push MP3s over USB.
param(
    [string]$Port = $env:NOOKEELBOX_PORT
)

$projectRoot = Split-Path $PSScriptRoot -Parent
Set-Location $projectRoot

python tools\arduino_prebuild.py
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }

Write-Host ""
Write-Host "1. Click Upload in Arduino IDE."
Write-Host "2. Then run: python tools\push_to_box.py"
if ($Port) {
    Write-Host "   (or: python tools\push_to_box.py --port $Port)"
}
