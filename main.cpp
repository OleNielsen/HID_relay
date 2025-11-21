#include <iostream>
#include <cstdlib>
#include <cstring>
#include <vector>
#include <thread>
#include <chrono>
#include "usb_relay_device.h"

static void print_help(const char *progname)
{
    std::cout << "Usage: " << progname << " [options]\n\n";
    std::cout << "Options:\n";
    std::cout << "  -h, --help, /?    Show this help text and exit\n";
    std::cout << "  -c, --channel N   Activate only relay channel N (1-based) on the first device\n";
    std::cout << "  -a, --all         Activate all relay channels on the first device (default)\n";
    std::cout << "  --device D C S    Operate device number D: activate channel C for S seconds (1..604800)\n";
    std::cout << "                    (Device numbers are 1-based in the enumeration list)\n";
    std::cout << "  --list            List enumerated devices with indexes and exit\n";
    std::cout << "  --serial ID       Use device with matching serial ID for single-device options\n";
    std::cout << "  --dry-run         Print actions without toggling hardware\n";
    std::cout << "\n";
    std::cout << "The seconds token may be the words 'on' or 'off' to explicitly set state.\n";
    std::cout << "Default behavior: initialize the USB relay library, enumerate devices,\n";
    std::cout << "open the first device (by serial if available), turn on all channels,\n";
    std::cout << "then close and exit.\n";
    std::cout << "\n";
    std::cout << "Examples:\n";
    std::cout << "  " << progname << "\n";
    std::cout << "  " << progname << " --help\n";
    std::cout << "  " << progname << " --device 1 2 5    # activate channel 2 on device 1 for 5s\n";
}

int main(int argc, char** argv)
{
    struct DeviceAction { int dev_index; int channel; int seconds; int mode; /*0=timed,1=on,2=off*/ };
    std::vector<DeviceAction> actions;

    int selected_channel = 0; // backward-compat: 0 == all on first device

    bool dry_run = false;
    const char *serial_target = nullptr;
    bool list_only = false;

    for (int i = 1; i < argc; ++i) {
        const char *a = argv[i];
        if (std::strcmp(a, "-h") == 0 || std::strcmp(a, "--help") == 0 || std::strcmp(a, "/?") == 0) {
            print_help(argv[0]);
            return 0;
        }
        if (std::strcmp(a, "--dry-run") == 0 || std::strcmp(a, "--dryrun") == 0) {
            dry_run = true; continue;
        }
        if (std::strcmp(a, "--list") == 0) { list_only = true; continue; }
        if (std::strcmp(a, "--serial") == 0) {
            if (i + 1 >= argc) { std::cerr << "Missing serial id argument for --serial\n"; return 1; }
            serial_target = argv[++i];
            continue;
        }
        if (std::strcmp(a, "-a") == 0 || std::strcmp(a, "--all") == 0) {
            selected_channel = 0;
            continue;
        }
        if (std::strcmp(a, "-c") == 0 || std::strncmp(a, "--channel", 9) == 0) {
            const char *val = nullptr;
            if (std::strcmp(a, "-c") == 0) {
                if (i + 1 >= argc) { std::cerr << "Missing argument for -c\n"; print_help(argv[0]); return 1; }
                val = argv[++i];
            } else if (a[9] == '=') {
                val = a + 10; // --channel=...
            } else {
                if (i + 1 >= argc) { std::cerr << "Missing argument for --channel\n"; print_help(argv[0]); return 1; }
                val = argv[++i];
            }
            selected_channel = std::atoi(val);
            continue;
        }

        // --device handling: forms: --device D C S  OR  --device=D (then C S follow)
        const char *devpref = "--device";
        size_t devplen = std::strlen(devpref);
        if (std::strncmp(a, devpref, devplen) == 0) {
            int dev = 0, ch = 0, sec = 0;
            if (a[devplen] == '=') {
                // --device=D
                dev = std::atoi(a + devplen + 1);
                // next args should be channel and seconds
                if (i + 2 >= argc) { std::cerr << "Missing channel/seconds for --device\n"; print_help(argv[0]); return 1; }
                ch = std::atoi(argv[++i]);
                sec = std::atoi(argv[++i]);
            } else if (std::strcmp(a, "--device") == 0) {
                if (i + 3 >= argc) { std::cerr << "Missing arguments for --device D C S\n"; print_help(argv[0]); return 1; }
                dev = std::atoi(argv[++i]);
                ch = std::atoi(argv[++i]);
                sec = std::atoi(argv[++i]);
            } else {
                // unknown / similar flag; skip
                continue;
            }
            // allow 'on'/'off' instead of seconds
            int mode = 0; // timed
            if (argv[i][0] != '\0') {
                // ch and sec already parsed
            }
            // sec currently parsed as integer; however the token we consumed may be non-numeric
            {
                const char *secstr = argv[i];
                // if secstr equals "on" or "off" (case-insensitive), treat specially
                bool isnumeric = true;
                for (const char *p = secstr; *p; ++p) { if (!((*p>='0'&&*p<='9')||(*p=='+'||*p=='-'))) { isnumeric = false; break; } }
                if (!isnumeric) {
                    if (_stricmp(secstr, "on") == 0) {
                        mode = 1; // on
                        // seconds default to 0
                        sec = 0;
                    } else if (_stricmp(secstr, "off") == 0) {
                        mode = 2; // off
                        sec = 0;
                    } else {
                        std::cerr << "Invalid seconds argument: " << secstr << "\n";
                        return 1;
                    }
                } else {
                    mode = 0;
                    // sec already parsed as integer above
                    if (sec < 1 || sec > 604800) {
                        std::cerr << "Invalid --device arguments: seconds must be in range 1..604800\n";
                        return 1;
                    }
                }
            }
            actions.push_back(DeviceAction{dev, ch, sec, mode});
            continue;
        }

        // unknown arg: warn and continue
        std::cerr << "Warning: unknown argument: " << a << "\n";
    }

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
        std::cout << " - serial: " << (it->serial_number ? it->serial_number : "(null)") << std::endl;
        it = it->next;
    }

    if (list_only) {
        // show indexed list with num relays
        std::cout << "\nIndexed devices:\n";
        pusb_relay_device_info_t cur = list;
        int idx = 1;
        while (cur) {
            std::cout << "[" << idx << "] serial=" << (cur->serial_number?cur->serial_number:"(null)") << "\n";
            cur = cur->next; ++idx;
        }
        usb_relay_device_free_enumerate(list);
        usb_relay_exit();
        return 0;
    }

    // If explicit per-device actions were supplied, perform them and exit.
    if (!actions.empty()) {
        for (const auto &act : actions) {
            // Find the requested device (1-based index)
            pusb_relay_device_info_t cur = list;
            int idx = 1;
            while (cur && idx < act.dev_index) { cur = cur->next; ++idx; }
            if (!cur) {
                std::cerr << "Device index not found: " << act.dev_index << std::endl;
                continue;
            }

            int num_relays = usb_relay_device_get_num_relays((intptr_t)cur);
            if (num_relays > 0 && (act.channel < 1 || act.channel > num_relays)) {
                std::cerr << "Invalid channel " << act.channel << " for device " << act.dev_index << " (has " << num_relays << ")" << std::endl;
                continue;
            }

            std::cout << "Opening device " << act.dev_index << " (serial=" << (cur->serial_number?cur->serial_number:"(null)") << ")..." << std::endl;
            intptr_t h = 0;
            if (!dry_run) {
                h = usb_relay_device_open(cur);
                if (!h) {
                    std::cerr << "Failed to open device " << act.dev_index << std::endl;
                    continue;
                }
            }

            if (act.mode == 1) {
                std::cout << "Setting ON: device " << act.dev_index << " channel " << act.channel << "\n";
                if (!dry_run) {
                    int rc = usb_relay_device_open_one_relay_channel(h, act.channel);
                    if (rc != 0) std::cerr << "usb_relay_device_open_one_relay_channel returned: " << rc << std::endl;
                }
            } else if (act.mode == 2) {
                std::cout << "Setting OFF: device " << act.dev_index << " channel " << act.channel << "\n";
                if (!dry_run) {
                    int rc = usb_relay_device_close_one_relay_channel(h, act.channel);
                    if (rc != 0) std::cerr << "usb_relay_device_close_one_relay_channel returned: " << rc << std::endl;
                }
            } else {
                std::cout << "Activating device " << act.dev_index << " channel " << act.channel << " for " << act.seconds << "s..." << std::endl;
                if (!dry_run) {
                    int rc = usb_relay_device_open_one_relay_channel(h, act.channel);
                    if (rc != 0) std::cerr << "usb_relay_device_open_one_relay_channel returned: " << rc << std::endl;
                    if (act.seconds > 0) std::this_thread::sleep_for(std::chrono::seconds(act.seconds));
                    rc = usb_relay_device_close_one_relay_channel(h, act.channel);
                    if (rc != 0) std::cerr << "usb_relay_device_close_one_relay_channel returned: " << rc << std::endl;
                }
            }

            if (!dry_run) usb_relay_device_close(h);
        }

        usb_relay_device_free_enumerate(list);
        usb_relay_exit();
        std::cout << "Done." << std::endl;
        return 0;
    }

    // Try to open the target device: either the serial-target (case-insensitive exact),
    // or the first enumerated device.
    intptr_t handle = 0;
    pusb_relay_device_info_t target_info = list;
    if (serial_target) {
        pusb_relay_device_info_t cur = list;
        bool found = false;
        while (cur) {
            if (cur->serial_number && _stricmp(cur->serial_number, serial_target) == 0) {
                target_info = cur;
                found = true;
                break;
            }
            cur = cur->next;
        }
        if (!found) {
            std::cerr << "No device with serial '" << serial_target << "' found." << std::endl;
            usb_relay_device_free_enumerate(list);
            usb_relay_exit();
            return 4;
        }
    }

    if (target_info->serial_number) {
        handle = usb_relay_device_open_with_serial_number(target_info->serial_number, (unsigned)std::strlen(target_info->serial_number));
    }
    if (!handle) {
        // Fallback: open with the info struct
        handle = usb_relay_device_open(target_info);
    }

    if (!handle) {
        std::cerr << "Failed to open any device." << std::endl;
        usb_relay_device_free_enumerate(list);
        usb_relay_exit();
        return 2;
    }

    std::cout << "Device opened (handle=" << handle << ")." << std::endl;

    if (selected_channel > 0) {
        // Validate channel number if possible
        int num_relays = usb_relay_device_get_num_relays((intptr_t)list);
        if (num_relays > 0 && (selected_channel < 1 || selected_channel > num_relays)) {
            std::cerr << "Invalid channel: " << selected_channel << " (device has " << num_relays << " channels)" << std::endl;
            usb_relay_device_close(handle);
            usb_relay_device_free_enumerate(list);
            usb_relay_exit();
            return 3;
        }

        std::cout << "Activating channel " << selected_channel << "..." << std::endl;
        int rc = usb_relay_device_open_one_relay_channel(handle, selected_channel);
        if (rc != 0) std::cerr << "usb_relay_device_open_one_relay_channel returned: " << rc << std::endl;
    } else {
        std::cout << "Turning on all channels..." << std::endl;
        int rc = usb_relay_device_open_all_relay_channel(handle);
        (void)rc;
    }
    usb_relay_device_close(handle);

    usb_relay_device_free_enumerate(list);
    usb_relay_exit();

    std::cout << "Done." << std::endl;
    return 0;
}
