cmake_minimum_required(VERSION 3.15)
project(HID_relay LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

add_executable(HID_relay main.cpp)

# Diagnostic target: probe the DLL with LoadLibrary/GetProcAddress
add_executable(dll_probe dll_probe.cpp)

# Optionally provide the vendor include/lib paths when configuring CMake:
#  -DUSB_RELAY_INCLUDE="C:/path/to/include"
#  -DUSB_RELAY_LIB="C:/path/to/usb_relay_device.lib"
if(DEFINED USB_RELAY_INCLUDE_PATH)
  if(EXISTS "${USB_RELAY_INCLUDE_PATH}")
    target_include_directories(HID_relay PRIVATE "${USB_RELAY_INCLUDE_PATH}")
  else()
    message(WARNING "USB_RELAY_INCLUDE_PATH set but path does not exist: ${USB_RELAY_INCLUDE_PATH}")
  endif()
elseif(DEFINED USB_RELAY_INCLUDE)
  target_include_directories(HID_relay PRIVATE ${USB_RELAY_INCLUDE})
elseif(EXISTS "${CMAKE_SOURCE_DIR}/usb_relay_device.h")
  # Use the shipped header in the source tree
  target_include_directories(HID_relay PRIVATE ${CMAKE_SOURCE_DIR})
endif()

# Link order: prefer an explicitly passed import library, else the .lib sitting
# in the source tree. If only a DLL is present, we copy it next to the exe at
# post-build time so runtime can find it.
if(DEFINED USB_RELAY_LIB_PATH)
  if(EXISTS "${USB_RELAY_LIB_PATH}")
    target_link_libraries(HID_relay PRIVATE "${USB_RELAY_LIB_PATH}")
  else()
    message(WARNING "USB_RELAY_LIB_PATH set but file does not exist: ${USB_RELAY_LIB_PATH}")
  endif()
elseif(DEFINED USB_RELAY_LIB)
  target_link_libraries(HID_relay PRIVATE ${USB_RELAY_LIB})
elseif(EXISTS "${CMAKE_SOURCE_DIR}/usb_relay_device.lib")
  target_link_libraries(HID_relay PRIVATE "${CMAKE_SOURCE_DIR}/usb_relay_device.lib")
elseif(EXISTS "${CMAKE_SOURCE_DIR}/usb_relay_device.dll")
  message(STATUS "Found usb_relay_device.dll in source tree; ensure an import library is provided for linking if needed.")
endif()

# Copy any DLL found in the repo root to the target output directory after build
if(WIN32)
  # Priority: explicit USB_RELAY_DLL_PATH -> repo-root `USB_RELAY_DEVICE.dll` -> repo-root `usb_relay_device.dll`
  if(DEFINED USB_RELAY_DLL_PATH)
    if(EXISTS "${USB_RELAY_DLL_PATH}")
      add_custom_command(TARGET HID_relay POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
        "${USB_RELAY_DLL_PATH}" $<TARGET_FILE_DIR:HID_relay>
        COMMENT "Copying USB_RELAY DLL from ${USB_RELAY_DLL_PATH} to output dir")
    else()
      message(WARNING "USB_RELAY_DLL_PATH set but file does not exist: ${USB_RELAY_DLL_PATH}")
    endif()
  elseif(EXISTS "${CMAKE_SOURCE_DIR}/USB_RELAY_DEVICE.dll")
    add_custom_command(TARGET HID_relay POST_BUILD
      COMMAND ${CMAKE_COMMAND} -E copy_if_different
      "${CMAKE_SOURCE_DIR}/USB_RELAY_DEVICE.dll" $<TARGET_FILE_DIR:HID_relay>)
  elseif(EXISTS "${CMAKE_SOURCE_DIR}/usb_relay_device.dll")
    add_custom_command(TARGET HID_relay POST_BUILD
      COMMAND ${CMAKE_COMMAND} -E copy_if_different
      "${CMAKE_SOURCE_DIR}/usb_relay_device.dll" $<TARGET_FILE_DIR:HID_relay>)
  endif()
endif()

# Also copy the DLL for the probe target if present
if(WIN32)
  if(DEFINED USB_RELAY_DLL_PATH)
    add_custom_command(TARGET dll_probe POST_BUILD
      COMMAND ${CMAKE_COMMAND} -E copy_if_different
      "${USB_RELAY_DLL_PATH}" $<TARGET_FILE_DIR:dll_probe>
      COMMENT "Copying USB_RELAY DLL for probe target")
  elseif(EXISTS "${CMAKE_SOURCE_DIR}/USB_RELAY_DEVICE.dll")
    add_custom_command(TARGET dll_probe POST_BUILD
      COMMAND ${CMAKE_COMMAND} -E copy_if_different
      "${CMAKE_SOURCE_DIR}/USB_RELAY_DEVICE.dll" $<TARGET_FILE_DIR:dll_probe>)
  elseif(EXISTS "${CMAKE_SOURCE_DIR}/usb_relay_device.dll")
    add_custom_command(TARGET dll_probe POST_BUILD
      COMMAND ${CMAKE_COMMAND} -E copy_if_different
      "${CMAKE_SOURCE_DIR}/usb_relay_device.dll" $<TARGET_FILE_DIR:dll_probe>)
  endif()
endif()
