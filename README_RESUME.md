# HID_relay — How to resume

This file contains minimal instructions to pick up development of the `HID_relay` workspace later.

Repository roots & vendor files
- Project root: `D:\Source\C++\HID_relay`
- Vendor header dir: `D:\Source\C++\HID_relay\Header`
- Vendor import lib: `D:\Source\C++\HID_relay\Library\usb_relay_device.lib`
- Vendor DLL: `D:\Source\C++\HID_relay\dll\USB_RELAY_DEVICE.dll`

Quick build & test (PowerShell — run as Administrator for probe/run)
```powershell
cd 'D:\Source\C++\HID_relay'
cmake -S . -B build `
  -DUSB_RELAY_INCLUDE_PATH="d:/Source/C++/HID_relay/Header" `
  -DUSB_RELAY_LIB_PATH="d:/Source/C++/HID_relay/Library/usb_relay_device.lib" `
  -DUSB_RELAY_DLL_PATH="d:/Source/C++/HID_relay/dll/USB_RELAY_DEVICE.dll" `
  -G "Visual Studio 17 2022" -A x64

cmake --build build --config Release

# Run diagnostic probe (shows DLL symbols + enumeration) and main program
.\build\Release\dll_probe.exe
.\build\Release\HID_relay.exe
```

If the device is not found
- The vendor library usually expects the device to be bound to `WinUSB`. If the device is currently using a serial driver (CH340/CH341), rebind with Zadig:
  1. Run `Zadig.exe` as Administrator.
  2. Enable `Options` → check `List All Devices`.
  3. Select the entry matching `VID_1A86&PID_7523` or `USB-SERIAL CH340`.
  4. Select driver `WinUSB` and click `Install Driver`.
  5. Re-run `dll_probe.exe` and `HID_relay.exe`.

To restore the COM port later
- Re-run Zadig and reinstall the original `CH341SER` driver, or reinstall the CH340 driver from the vendor.

If enumeration still returns NULL
- Try a different USB port and replug the device.
- Capture USB traffic with `USBPcap` + `Wireshark` while running `dll_probe.exe` and attach the pcap for deeper debugging.

Optional: create a Git repo and push to GitHub for a permanent link (recommended)
```powershell
git init
git add -A
git commit -m "Save workspace + resume instructions"
# add remote and push (replace with your repo URL)
git remote add origin https://github.com/youruser/yourrepo.git
git branch -M main
git push -u origin main
```

Contact
- When you've re-run the probe and have new output (or a pcap), paste results here and I'll continue.
