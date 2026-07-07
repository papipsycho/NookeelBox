# Installs NookeelBox Arduino hooks into the ESP32 core (one-time setup).
$snippetPath = Join-Path $PSScriptRoot "platform.local.snippet"
$arduinoRoot = Join-Path $env:LOCALAPPDATA "Arduino15\packages\esp32\hardware\esp32"

if (-not (Test-Path $arduinoRoot)) {
    Write-Error "ESP32 core not found. Install 'esp32 by Espressif Systems' in Arduino IDE first."
    exit 1
}

$versionDir = Get-ChildItem $arduinoRoot -Directory | Sort-Object Name -Descending | Select-Object -First 1
if (-not $versionDir) {
    Write-Error "No ESP32 core version folder found under $arduinoRoot"
    exit 1
}

$targetFile = Join-Path $versionDir.FullName "platform.local.txt"
$snippet = Get-Content $snippetPath -Raw
$marker = "arduino_prebuild.py"

if ((Test-Path $targetFile) -and (Select-String -Path $targetFile -Pattern $marker -Quiet)) {
    Write-Host "NookeelBox pre-build hook already installed in $targetFile"
    exit 0
}

if (-not (Test-Path $targetFile)) {
    Set-Content -Path $targetFile -Value $snippet
} else {
    Add-Content -Path $targetFile -Value "`n$snippet"
}

Write-Host "Installed NookeelBox hooks in:"
Write-Host "  $targetFile"
Write-Host ""
Write-Host "Arduino IDE Upload will now embed the logo before compile."
Write-Host "After upload, run: python tools\push_to_box.py"
