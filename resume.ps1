<#
resume.ps1

Small PowerShell helper to reconfigure and build the HID_relay project.
Run this from the project folder. It will invoke CMake and build Release.
#>

$root = Split-Path -Parent $MyInvocation.MyCommand.Definition
Set-Location $root

Write-Host "Configuring CMake..."
cmake -S . -B build `
  -DUSB_RELAY_INCLUDE_PATH="d:/Source/C++/HID_relay/Header" `
  -DUSB_RELAY_LIB_PATH="d:/Source/C++/HID_relay/Library/usb_relay_device.lib" `
  -DUSB_RELAY_DLL_PATH="d:/Source/C++/HID_relay/dll/USB_RELAY_DEVICE.dll" `
  -G "Visual Studio 17 2022" -A x64

if ($LASTEXITCODE -ne 0) {
    Write-Error "cmake configure failed with exit code $LASTEXITCODE"
    exit $LASTEXITCODE
}

Write-Host "Building Release..."
cmake --build build --config Release
if ($LASTEXITCODE -ne 0) {
    Write-Error "Build failed with exit code $LASTEXITCODE"
    exit $LASTEXITCODE
}

Write-Host "Build complete. To test (run as Administrator):"
Write-Host "  .\build\Release\dll_probe.exe"
Write-Host "  .\build\Release\HID_relay.exe"
