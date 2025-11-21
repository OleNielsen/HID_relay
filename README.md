# HID_relay — build instructions

This workspace contains a minimal example to build a tiny executable that calls
the `usb_relay_*` API. The example will compile even if you don't have the
vendor header/library by using a small mock implementation.

Quick build (MSVC via CMake, from PowerShell):

```powershell
# Create an out-of-source build and generate MSVC solution (adjust generator/version)
cmake -S . -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Release
```

If you have the vendor include and library, pass them to CMake:

```powershell
cmake -S . -B build -DUSB_RELAY_INCLUDE="D:/source/C++/HID_relay" -DUSB_RELAY_LIB="D:/source/C++/HID_relay/usb_relay_device.lib" -G "Visual Studio 17 2022" -A x64
cmake --build build --config Release
```

If your import library lives in a different folder (for example
`d:/source/c++/HID_relay/Library`), pass the explicit library path using
`USB_RELAY_LIB_PATH`:

```powershell
cmake -S . -B build -DUSB_RELAY_LIB_PATH="d:/source/c++/HID_relay/Library/usb_relay_device.lib" -DUSB_RELAY_DLL_PATH="d:/source/c++/HID_relay/dll/USB_RELAY_DEVICE.dll" -G "Visual Studio 17 2022" -A x64
cmake --build build --config Release
```

This tells CMake exactly which `.lib` to link and which `.dll` to copy into
the output directory for runtime.

If your header file lives in a separate folder (for example
`d:/source/c++/HID_relay/Header`), pass the explicit include path using
`USB_RELAY_INCLUDE_PATH`:

```powershell
cmake -S . -B build -DUSB_RELAY_INCLUDE_PATH="d:/source/c++/HID_relay/Header" -DUSB_RELAY_LIB_PATH="d:/source/c++/HID_relay/Library/usb_relay_device.lib" -DUSB_RELAY_DLL_PATH="d:/source/c++/HID_relay/dll/USB_RELAY_DEVICE.dll" -G "Visual Studio 17 2022" -A x64
cmake --build build --config Release
```

This tells CMake exactly which header directory to use, which `.lib` to link,
and which `.dll` to copy into the build output directory for runtime.

MinGW example (GCC) using CMake:

```powershell
cmake -S . -B build -G "MinGW Makefiles"
cmake --build build --config Release
```

Notes:
- If you only have `usb_relay_device.dll` and not an import library, either
  place the DLL next to the executable and use `LoadLibrary` in code, or create
  an import library for your toolchain.
- Build architecture (x86 vs x64) must match the vendor library.

If you want, I can also:
- Add a `main` into the existing `HID_relay.cpp` instead of `main.cpp`.
- Create a Visual Studio solution or scripts for creating an import library from a DLL.

Vendor files in this repository
-------------------------------
This repository is now arranged to prefer vendor-supplied files that live in
the project root. If `usb_relay_device.h` and `usb_relay_device.lib` (or
`usb_relay_device.dll`) are present in the repo root they will be used by
CMake automatically. You can also supply explicit paths at configure time:

```powershell
# Example: point to a different include/lib location
cmake -S . -B build -DUSB_RELAY_INCLUDE="C:/path/to/include" -DUSB_RELAY_LIB="C:/path/to/usb_relay_device.lib" -G "Visual Studio 17 2022" -A x64
cmake --build build --config Release
```

If a DLL is present it will be copied next to the produced executable so the
runtime can find it; if only a DLL is present (no import library) you may
still need an import `.lib` to link at build time depending on your toolchain.

If you placed a vendor DLL outside the repo (for example in `d:/source/c++/HID_relay/dll`),
you can instruct CMake to copy it into the build output by passing the
`USB_RELAY_DLL_PATH` variable at configure time. Example (PowerShell):

```powershell
cmake -S . -B build -DUSB_RELAY_DLL_PATH="d:/source/c++/HID_relay/dll/USB_RELAY_DEVICE.dll" -G "Visual Studio 17 2022" -A x64
cmake --build build --config Release
```

This will copy the specified DLL into the final executable directory so the
program can load it at runtime. If you also have an import library (`.lib`),
point CMake to it with `-DUSB_RELAY_LIB="path/to/usb_relay_device.lib"` so
the build links against it.
 
Repository note
---------------
Build artifacts (the `build/` directory and generated binaries) are not tracked
in this repository. Recreate build outputs using the CMake steps shown above.
This keeps the source tree clean and avoids committing machine-specific files.

If you need to produce release binaries, create a release branch or tag and
attach build artifacts separately rather than committing them to the main
source tree.

