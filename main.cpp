#include <iostream>
#include <cstdlib>
#include <cstring>
#include "usb_relay_device.h"

int main()
{
    if (usb_relay_init() != 0) {
        std::cerr << "usb_relay_init() failed" << std::endl;
        return 1;
    }

    pusb_relay_device_info_t list = usb_relay_device_enumerate();
    if (!list) {
        std::cout << "No USB relay devices found." << std::endl;
        usb_relay_exit();
        return 0;
    }

    std::cout << "Enumerated devices:" << std::endl;
    pusb_relay_device_info_t it = list;
    while (it) {
        std::cout << " - serial: " << (it->serial_number ? it->serial_number : "(null)")
                  << "  type: " << it->type << std::endl;
        it = it->next;
    }

    // Try to open the first device
    intptr_t handle = 0;
    if (list->serial_number) {
        handle = usb_relay_device_open_with_serial_number(list->serial_number, (unsigned)std::strlen(list->serial_number));
    }
    if (!handle) {
        // Fallback: open with the info struct
        handle = usb_relay_device_open(list);
    }

    if (!handle) {
        std::cerr << "Failed to open any device." << std::endl;
        usb_relay_device_free_enumerate(list);
        usb_relay_exit();
        return 2;
    }

    std::cout << "Device opened (handle=" << handle << "). Turning on all channels..." << std::endl;
    int rc = usb_relay_device_open_all_relay_channel(handle);
    usb_relay_device_close(handle);

    usb_relay_device_free_enumerate(list);
    usb_relay_exit();

    std::cout << "Done." << std::endl;
    return 0;
}
