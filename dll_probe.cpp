#include <windows.h>
#include <iostream>
#include <cstdint>

struct usb_relay_device_info {
    char *serial_number;
    char *device_path;
    intptr_t type;
    usb_relay_device_info* next;
};

typedef int (__cdecl *fn_init)(void);
typedef int (__cdecl *fn_exit)(void);
typedef usb_relay_device_info* (__cdecl *fn_enumerate)(void);
typedef void (__cdecl *fn_free_enumerate)(usb_relay_device_info*);
typedef intptr_t (__cdecl *fn_open_with_serial)(const char*, unsigned);
typedef intptr_t (__cdecl *fn_open)(usb_relay_device_info*);
typedef void (__cdecl *fn_close)(intptr_t);
typedef int (__cdecl *fn_open_all)(intptr_t);
typedef int (__cdecl *fn_get_status_bitmap)(intptr_t);
typedef int (__cdecl *fn_lib_version)(void);
typedef intptr_t (__cdecl *fn_next_dev)(intptr_t);
typedef int (__cdecl *fn_get_num_relays)(intptr_t);
typedef intptr_t (__cdecl *fn_get_id_string)(intptr_t);

int main(int argc, char** argv)
{
    const char* dllPath = nullptr;
    if (argc > 1) dllPath = argv[1];
    if (!dllPath) dllPath = "USB_RELAY_DEVICE.dll"; // fallback to repo-root name

    HMODULE h = LoadLibraryA(dllPath);
    if (!h) {
        std::cerr << "LoadLibrary failed for: " << dllPath << " (GetLastError=" << GetLastError() << ")\n";
        return 2;
    }

    auto init = (fn_init)GetProcAddress(h, "usb_relay_init");
    auto exitf = (fn_exit)GetProcAddress(h, "usb_relay_exit");
    auto enumerate = (fn_enumerate)GetProcAddress(h, "usb_relay_device_enumerate");
    auto free_enum = (fn_free_enumerate)GetProcAddress(h, "usb_relay_device_free_enumerate");
    auto open_with_serial = (fn_open_with_serial)GetProcAddress(h, "usb_relay_device_open_with_serial_number");
    auto open_dev = (fn_open)GetProcAddress(h, "usb_relay_device_open");
    auto close_dev = (fn_close)GetProcAddress(h, "usb_relay_device_close");
    auto open_all = (fn_open_all)GetProcAddress(h, "usb_relay_device_open_all_relay_channel");
    auto get_status_bitmap = (fn_get_status_bitmap)GetProcAddress(h, "usb_relay_device_get_status_bitmap");
    auto lib_version = (fn_lib_version)GetProcAddress(h, "usb_relay_device_lib_version");
    auto next_dev = (fn_next_dev)GetProcAddress(h, "usb_relay_device_next_dev");
    auto get_num_relays = (fn_get_num_relays)GetProcAddress(h, "usb_relay_device_get_num_relays");
    auto get_id_string = (fn_get_id_string)GetProcAddress(h, "usb_relay_device_get_id_string");

    std::cout << "Symbols present:\n";
    std::cout << " usb_relay_init: " << (init ? "yes" : "no") << "\n";
    std::cout << " usb_relay_exit: " << (exitf ? "yes" : "no") << "\n";
    std::cout << " usb_relay_device_enumerate: " << (enumerate ? "yes" : "no") << "\n";
    std::cout << " usb_relay_device_free_enumerate: " << (free_enum ? "yes" : "no") << "\n";
    std::cout << " usb_relay_device_open_with_serial_number: " << (open_with_serial ? "yes" : "no") << "\n";
    std::cout << " usb_relay_device_open: " << (open_dev ? "yes" : "no") << "\n";
    std::cout << " usb_relay_device_close: " << (close_dev ? "yes" : "no") << "\n";
    std::cout << " usb_relay_device_open_all_relay_channel: " << (open_all ? "yes" : "no") << "\n";
    std::cout << " usb_relay_device_get_status_bitmap: " << (get_status_bitmap ? "yes" : "no") << "\n";
    std::cout << " usb_relay_device_lib_version: " << (lib_version ? "yes" : "no") << "\n";
    std::cout << " usb_relay_device_next_dev: " << (next_dev ? "yes" : "no") << "\n";
    std::cout << " usb_relay_device_get_num_relays: " << (get_num_relays ? "yes" : "no") << "\n";
    std::cout << " usb_relay_device_get_id_string: " << (get_id_string ? "yes" : "no") << "\n";

    if (!init || !enumerate) {
        std::cerr << "Required symbols missing; aborting." << std::endl;
        FreeLibrary(h);
        return 3;
    }

    int r = init();
    std::cout << "usb_relay_init() returned: " << r << std::endl;

    if (lib_version) {
        int v = lib_version();
        std::cout << "Library version (raw): 0x" << std::hex << v << std::dec << "\n";
    }

    usb_relay_device_info* list = enumerate();
    if (!list) {
        std::cout << "Enumerate returned NULL (no devices)." << std::endl;
        // Try next_dev as a fallback if available
        if (next_dev) {
            intptr_t p = next_dev(0);
            std::cout << "next_dev(0) returned: " << p << std::endl;
        }
    } else {
        std::cout << "Enumerated devices via DLL:" << std::endl;
        for (usb_relay_device_info* it = list; it; it = it->next) {
            std::cout << "  serial='" << (it->serial_number ? it->serial_number : "(null)") << "' type=" << it->type << std::endl;
            if (get_num_relays) {
                int num = get_num_relays((intptr_t)it);
                std::cout << "    reported num relays: " << num << std::endl;
            }
            if (get_id_string) {
                intptr_t s = get_id_string((intptr_t)it);
                if (s) std::cout << "    id_string ptr: " << (const char*)s << std::endl;
            }
        }
        if (free_enum) free_enum(list);
    }

    if (exitf) exitf();

    // If a device can be opened, try to get status bitmap
    if (get_status_bitmap) {
        // We don't have a handle because enumeration was empty; try calling with 0
        int st = get_status_bitmap(0);
        std::cout << "get_status_bitmap(0) returned: " << st << std::endl;
    }

    FreeLibrary(h);
    return 0;
}
