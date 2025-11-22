#include <iostream>
#include <cstdlib>
#include <cstring>
#include <cctype>
#include <vector>
#include <thread>
#include <chrono>
#include <string>
#include <filesystem>
#ifdef _WIN32
#include <windows.h>
// Link with Version.lib for GetFileVersionInfo* and VerQueryValue
#ifdef _MSC_VER
#pragma comment(lib, "Version.lib")
#endif
#endif
#include "usb_relay_device.h"

static std::string format_duration(int total_seconds) {
    if (total_seconds <= 0) return std::string("0s");
    // If less than 60 seconds, display verbose singular/plural seconds (e.g. "1 second", "18 seconds")
    if (total_seconds < 60) {
        return std::to_string(total_seconds) + (total_seconds == 1 ? " second" : " seconds");
    }

    int days = total_seconds / 86400;
    int rem = total_seconds % 86400;
    int hours = rem / 3600;
    rem = rem % 3600;
    int minutes = rem / 60;
    int seconds = rem % 60;

    std::vector<std::string> parts;
    if (days > 0) parts.push_back(std::to_string(days) + "d");
    if (hours > 0) parts.push_back(std::to_string(hours) + "h");
    if (minutes > 0) parts.push_back(std::to_string(minutes) + "m");
    if (seconds > 0) parts.push_back(std::to_string(seconds) + "s");

    if (parts.empty()) return std::string("0s");
    // join with single space
    std::string out;
    for (size_t i = 0; i < parts.size(); ++i) {
        if (i) out += ' ';
        out += parts[i];
    }
    return out;
}

// Version string for the program
static const int HID_RELAY_VER_MAJOR = 0;
static const int HID_RELAY_VER_MINOR = 1;
static const int HID_RELAY_VER_PATCH = 0;
static const std::string HID_RELAY_VERSION = std::to_string(HID_RELAY_VER_MAJOR) + "." + std::to_string(HID_RELAY_VER_MINOR) + "." + std::to_string(HID_RELAY_VER_PATCH);
// Author credit for the USB relay DLL vendor
static const std::string USB_RELAY_DLL_AUTHOR = "pavel-a";
static const std::string USB_RELAY_DLL_AUTHOR_REPO = "https://github.com/pavel-a";

// Try to find the vendor DLL next to the executable or in ../dll and read a suitable
// author/company string from its version resource. Returns empty string when not found.
#ifdef _WIN32
static std::string get_dll_author()
{
    // Candidate paths: exe dir + "\\USB_RELAY_DEVICE.dll", exe dir + "\\..\\dll\\USB_RELAY_DEVICE.dll"
    char modpath[MAX_PATH];
    if (!GetModuleFileNameA(NULL, modpath, MAX_PATH)) return std::string();
    std::string exePath(modpath);
    std::filesystem::path p(exePath);
    std::string candidate1 = (p.parent_path() / "USB_RELAY_DEVICE.dll").string();
    std::string candidate2 = (p.parent_path() / ".." / "dll" / "USB_RELAY_DEVICE.dll").string();

    std::string dllPath;
    if (std::filesystem::exists(candidate1)) dllPath = candidate1;
    else if (std::filesystem::exists(candidate2)) dllPath = candidate2;
    else return std::string();

    DWORD verSize = GetFileVersionInfoSizeA(dllPath.c_str(), NULL);
    if (!verSize) return std::string();
    std::vector<char> verBuf(verSize);
    if (!GetFileVersionInfoA(dllPath.c_str(), 0, verSize, verBuf.data())) return std::string();

    void *trans = nullptr; UINT transLen = 0;
    if (!VerQueryValueA(verBuf.data(), "\\VarFileInfo\\Translation", &trans, &transLen)) return std::string();
    if (transLen < 4) return std::string();
    unsigned short lang = ((unsigned short*)trans)[0];
    unsigned short codepage = ((unsigned short*)trans)[1];
    char key[128];
    std::string author;
    // Try a few common fields
    const char* candidates[] = {"CompanyName", "FileDescription", "ProductName", "LegalCopyright"};
    for (const char* f : candidates) {
        snprintf(key, sizeof(key), "\\StringFileInfo\\%04x%04x\\%s", lang, codepage, f);
        void *val = nullptr; UINT valLen = 0;
        if (VerQueryValueA(verBuf.data(), key, &val, &valLen) && val && valLen) {
            author = std::string((char*)val);
            if (!author.empty()) break;
        }
    }
    return author;
}
#endif

static void print_help(const char *progname)
{
    // Version must be the first line in help text per user request
    std::cout << "Version: " << HID_RELAY_VERSION << std::endl;
    // Explicit author credit for the USB relay DLL vendor
    std::cout << "USB relay DLL author: " << USB_RELAY_DLL_AUTHOR << " - " << USB_RELAY_DLL_AUTHOR_REPO << std::endl;
    std::cout << std::endl;
    std::cout << "HID_relay was coded exclusively by Visual Studio Code AI, - supervised by O. Nielsen." << std::endl;
    std::cout << std::endl;

    std::cout << "Usage: " << progname << " [options]\n";
    std::cout << "Positional: " << progname << " <device> <channel> <ON|OFF|seconds>\n\n";

    std::cout << "The third token may be the words 'ON' or 'OFF' to explicitly set state." << std::endl;
    std::cout << "Note: this tool requires an explicit action." << std::endl;
    std::cout << "No-arg or missing-action invocations will display this help text and exit." << std::endl;
    std::cout << "\n";

    // Try to show DLL author/vendor when available
#ifdef _WIN32
    std::string dll_author;
    try {
        dll_author = get_dll_author();
    } catch (...) { dll_author = std::string(); }
    if (!dll_author.empty()) std::cout << "USB relay DLL: " << dll_author << std::endl;
#endif

    (void)0; // device enumeration moved to lower in help output

    std::cout << "Options:\n";
    std::cout << "  -h, --help, /?    Show this help text and exit\n";
    // -c/--channel removed; use positional args instead
    std::cout << "  --list            List enumerated devices with indexes and exit\n";
    std::cout << "  --dry-run         Print actions without toggling hardware\n";
    std::cout << "  --background      Spawn detached child to perform timed actions and exit immediately\n";
    std::cout << "\n";
    
    // Enumerate devices live for the help output so the user can see indexes/serials.
    if (usb_relay_init() == 0) {
        pusb_relay_device_info_t list = usb_relay_device_enumerate();
        std::cout << "Detected devices:" << std::endl;
        if (!list) {
            std::cout << " (none)\n\n";
        } else {
            int idx = 1;
            for (pusb_relay_device_info_t it = list; it; it = it->next, ++idx) {
                std::cout << " - indexed device: [" << idx << "] , aka - serial ID: [" << (it->serial_number?it->serial_number:"(null)") << "]" << std::endl;
            }
            std::cout << std::endl;
            usb_relay_device_free_enumerate(list);
            // Inform users that we cannot reliably detect how many relays are present on a board.
            std::cout << "Note: This tool cannot determine the number of relay channels present on a device." << std::endl;
            std::cout << "Please ensure you do not address a channel that does not exist on your hardware." << std::endl;
            std::cout << std::endl;
        }
        usb_relay_exit();
    } else {
        std::cout << "Enumerated devices: (unavailable)\n\n";
    }

    std::cout << "Examples:\n";
    std::cout << "  " << progname << "\n";
    std::cout << "  " << progname << " --help\n";
    std::cout << "  " << progname << " 1 2 5            # device index 1, channel 2, 5 seconds\n";
    std::cout << "  " << progname << " QAAMZ 3 ON        # device serial QAAMZ, channel 3, turn ON\n";
    std::cout << "  " << progname << " --background 1 2 10  # run device 1, channel 2 for 10s in background (detached)\n";
}

int main(int argc, char** argv)
{
    struct DeviceAction { int dev_index; std::string serial; int channel; int seconds; int mode; /*0=timed,1=on,2=off*/ };
    std::vector<DeviceAction> actions;

    // Helper to create a named event string for renew semantics
#ifdef _WIN32
    auto make_event_name = [&](const DeviceAction &a)->std::string {
        std::string base = "HID_relay_";
        if (a.dev_index > 0) base += std::string("IDX") + std::to_string(a.dev_index);
        else {
            base += "SER_";
            for (char c : a.serial) base += (isalnum((unsigned char)c) ? c : '_');
        }
        base += std::string("_CH") + std::to_string(a.channel);
        return base;
    };
    auto make_map_name = [&](const DeviceAction &a)->std::string {
        std::string base = "HID_relay_map_";
        if (a.dev_index > 0) base += std::string("IDX") + std::to_string(a.dev_index);
        else {
            base += "SER_";
            for (char c : a.serial) base += (isalnum((unsigned char)c) ? c : '_');
        }
        base += std::string("_CH") + std::to_string(a.channel);
        return base;
    };
#endif

    // selected_channel removed — use positional args instead
    bool has_action = false; // whether a concrete action was requested (-c, -a, or --device)

    bool dry_run = false;
    bool list_only = false;
    bool background = false;
    bool child_mode = false;

    std::vector<std::string> posArgs;
    for (int i = 1; i < argc; ++i) {
        const char *a = argv[i];
        if (std::strcmp(a, "-h") == 0 || std::strcmp(a, "--help") == 0 || std::strcmp(a, "/?") == 0) {
            print_help(argv[0]);
            return 0;
        }
        if (std::strcmp(a, "--dry-run") == 0 || std::strcmp(a, "--dryrun") == 0) {
            dry_run = true; continue;
        }
        if (std::strcmp(a, "--background") == 0) { background = true; continue; }
        if (std::strcmp(a, "--child") == 0) { child_mode = true; continue; }
        if (std::strcmp(a, "--list") == 0) { list_only = true; continue; }
        
        // -c/--channel removed; use positional args instead

        // (no --device flag; positional arguments are used instead)

        // Not a flag - treat as a positional token (device/channel/action)
        if (a[0] != '-') { posArgs.emplace_back(a); continue; }
        // unknown flag: warn and continue
        std::cerr << "Warning: unknown argument: " << a << "\n";
    }
    // Parse positional groups if present: groups of 3 args: <device> <channel> <action>
    if (!posArgs.empty()) {
        size_t i = 0;
        while (i + 2 < posArgs.size()) {
            const std::string devstr = posArgs[i++];
            const std::string chstr = posArgs[i++];
            const std::string actstr = posArgs[i++];

            int dev = 0;
            std::string serial_arg;
            bool dev_is_index = true;
            // detect numeric index
            bool all_digits = true;
            for (char c : devstr) if (!(c >= '0' && c <= '9')) { all_digits = false; break; }
            if (all_digits) dev = std::atoi(devstr.c_str()); else { dev_is_index = false; serial_arg = devstr; }

            int ch = std::atoi(chstr.c_str());
            int mode = 0; int sec = 0;
            if (_stricmp(actstr.c_str(), "on") == 0) { mode = 1; sec = 0; }
            else if (_stricmp(actstr.c_str(), "off") == 0) { mode = 2; sec = 0; }
            else {
                sec = std::atoi(actstr.c_str());
                if (sec < 1 || sec > 604800) { std::cerr << "Invalid seconds: " << actstr << "\n"; return 1; }
                mode = 0;
            }

            DeviceAction a;
            a.dev_index = dev_is_index ? dev : 0;
            a.serial = serial_arg;
            a.channel = ch;
            a.seconds = sec;
            a.mode = mode;
            actions.push_back(a);
            has_action = true;
        }
        if (i != posArgs.size()) {
            std::cerr << "Invalid positional arguments: expected groups of 3 (device channel action)\n";
            print_help(argv[0]);
            return 1;
        }
    }

    // If no parameters or no actionable parameter supplied, show help instead of performing default actions.
    if (argc <= 1 || (!has_action && !list_only)) {
        print_help(argv[0]);
        return 0;
    }

#ifdef _WIN32
    auto spawn_detached_child = [&](std::vector<std::string> args)->bool {
        // Build command line: quote args with spaces, append --child
        std::string cmdline;
        // program path
        cmdline += '"'; cmdline += argv[0]; cmdline += '"';
        for (auto &s : args) {
            cmdline += ' ';
            bool needq = s.find(' ') != std::string::npos;
            if (needq) cmdline += '"';
            cmdline += s;
            if (needq) cmdline += '"';
        }
        cmdline += " --child";

        STARTUPINFOA si; PROCESS_INFORMATION pi;
        ZeroMemory(&si, sizeof(si)); si.cb = sizeof(si);
        ZeroMemory(&pi, sizeof(pi));

        // CreateProcess requires writable buffer
        std::vector<char> buf(cmdline.begin(), cmdline.end()); buf.push_back('\0');
        BOOL ok = CreateProcessA(NULL, buf.data(), NULL, NULL, FALSE, CREATE_NO_WINDOW, NULL, NULL, &si, &pi);
        if (!ok) {
            DWORD err = GetLastError();
            std::cerr << "Failed to spawn background child (CreateProcess error " << err << ")\n";
            return false;
        }
        // Close handles and let child run independently
        CloseHandle(pi.hThread);
        CloseHandle(pi.hProcess);
        std::cout << "Background action started (pid=" << (int)pi.dwProcessId << ")\n";
        return true;
    };
#endif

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

    (void)list; // do not print detected devices during normal execution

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
        // If the user didn't request background mode, and there are timed actions,
        // print a short tip suggesting `--background` so they know the command will stay running.
        bool has_timed = false;
        for (const auto &a : actions) if (a.mode == 0 && a.seconds > 0) { has_timed = true; break; }
        if (has_timed && !background && !child_mode) {
            std::cout << "Tip: use --background to run timed actions in a detached child process and return immediately." << std::endl;
        }
#ifdef _WIN32
        // If background requested and we're not the child and not a dry-run, consider spawning detached child and exit
        if (background && !child_mode && !dry_run) {
            // Only spawn a detached child if there's at least one timed action.
            bool has_timed_action = false;
            for (const auto &a : actions) if (a.mode == 0 && a.seconds > 0) { has_timed_action = true; break; }
            if (!has_timed_action) {
                // No timed actions: background is unnecessary — inform the user and run in-process.
                std::cout << "Note: --background ignored for ON/OFF-only actions (no timers); running in-process." << std::endl;
            } else {
            // Validate that all referenced devices (by index or serial) exist
            int device_count = 0;
            for (pusb_relay_device_info_t it = list; it; it = it->next) ++device_count;
            std::vector<std::string> errors;
            for (const auto &act : actions) {
                if (act.dev_index > 0) {
                    if (act.dev_index > device_count) {
                        errors.push_back(std::string("Invalid device index: ") + std::to_string(act.dev_index) + " (only " + std::to_string(device_count) + " devices found)");
                    }
                } else if (!act.serial.empty()) {
                    bool found = false;
                    for (pusb_relay_device_info_t it = list; it; it = it->next) {
                        if (it->serial_number && _stricmp(it->serial_number, act.serial.c_str()) == 0) { found = true; break; }
                    }
                    if (!found) {
                        errors.push_back(std::string("No device with serial '") + act.serial + "' found.");
                    }
                } else {
                    errors.push_back(std::string("Invalid action: no device specified."));
                }
            }
            if (!errors.empty()) {
                std::cerr << "Invalid target(s) detected:\n";
                for (const auto &e : errors) std::cerr << " - " << e << std::endl;
                std::cerr << "\nDetected devices:" << std::endl;
                int _idx_tmp = 1;
                for (pusb_relay_device_info_t it = list; it; it = it->next, ++_idx_tmp) {
                    std::cerr << "  [" << _idx_tmp << "] serial=" << (it->serial_number?it->serial_number:"(null)") << std::endl;
                }
                std::cerr << "\nUse --list to enumerate available devices and try again." << std::endl;
                usb_relay_device_free_enumerate(list);
                usb_relay_exit();
                return 1;
            }

            std::vector<std::string> childArgs;
#ifdef _WIN32
            // Try to renew any existing background timers instead of spawning a new child.
            bool renewed = false;
            std::vector<std::string> renewed_msgs;
            for (const auto &act : actions) {
                if (act.mode == 0 && act.seconds > 0) {
                    std::string mapName = make_map_name(act);
                    HANDLE hMap = OpenFileMappingA(FILE_MAP_WRITE, FALSE, mapName.c_str());
                    if (hMap) {
                        LPVOID pv = MapViewOfFile(hMap, FILE_MAP_WRITE, 0, 0, sizeof(DWORD));
                        if (pv) {
                            DWORD newSec = (DWORD)act.seconds;
                            memcpy(pv, &newSec, sizeof(DWORD));
                            UnmapViewOfFile(pv);
                        }
                        CloseHandle(hMap);
                    }

                    std::string evt = make_event_name(act);
                    HANDLE hEvt = OpenEventA(EVENT_MODIFY_STATE, FALSE, evt.c_str());
                    if (hEvt) {
                        SetEvent(hEvt);
                        CloseHandle(hEvt);
                        renewed = true;
                        // prepare a human-readable description for logging
                        std::string id;
                        if (act.dev_index > 0) id = std::string("index ") + std::to_string(act.dev_index);
                        else id = std::string("serial '") + act.serial + "'";
                        std::string msg = id + std::string(" channel ") + std::to_string(act.channel) + std::string(" -> ") + format_duration(act.seconds);
                        renewed_msgs.push_back(msg);
                    }
                }
            }
            if (renewed) {
                std::cout << "Renewed existing background timer(s):" << std::endl;
                for (const auto &m : renewed_msgs) std::cout << " - " << m << std::endl;
                usb_relay_device_free_enumerate(list);
                usb_relay_exit();
                return 0;
            }
#endif
            for (const auto &act : actions) {
                if (act.dev_index > 0) childArgs.push_back(std::to_string(act.dev_index));
                else childArgs.push_back(act.serial);
                childArgs.push_back(std::to_string(act.channel));
                if (act.mode == 1) childArgs.push_back(std::string("ON"));
                else if (act.mode == 2) childArgs.push_back(std::string("OFF"));
                else childArgs.push_back(std::to_string(act.seconds));
            }
            // no serial flag support; positional args used instead
            // compute the longest timed action to report expected child lifetime
            int max_timeout = 0;
            for (const auto &a : actions) if (a.mode == 0 && a.seconds > max_timeout) max_timeout = a.seconds;
            if (max_timeout > 0) {
                std::string t = format_duration(max_timeout);
                std::cout << "Detached child process will time out in " << t << std::endl;
            }

            if (!spawn_detached_child(childArgs)) {
                std::cerr << "Failed to start background child.\n";
                usb_relay_device_free_enumerate(list);
                usb_relay_exit();
                return 1;
            }
            usb_relay_device_free_enumerate(list);
            usb_relay_exit();
            return 0;
            }
        }
#else
        if (background && !child_mode && !dry_run) {
            std::cerr << "--background not supported on this platform." << std::endl;
            usb_relay_device_free_enumerate(list);
            usb_relay_exit();
            return 1;
        }
#endif

        for (const auto &act : actions) {
            // Find the requested device: by 1-based index if provided, otherwise by serial if provided
            pusb_relay_device_info_t cur = list;
            int idx = 1;
            bool found = false;
            if (act.dev_index > 0) {
                while (cur && idx < act.dev_index) { cur = cur->next; ++idx; }
                if (!cur) {
                    std::cerr << "Device index not found: " << act.dev_index << std::endl;
                    continue;
                }
                found = true;
            } else if (!act.serial.empty()) {
                pusb_relay_device_info_t c2 = list; int i2 = 1;
                while (c2) {
                    if (c2->serial_number && _stricmp(c2->serial_number, act.serial.c_str()) == 0) {
                        cur = c2; idx = i2; found = true; break;
                    }
                    c2 = c2->next; ++i2;
                }
                if (!found) {
                    std::cerr << "No device with serial '" << act.serial << "' found." << std::endl;
                    continue;
                }
            } else {
                std::cerr << "Invalid action: no device specified." << std::endl;
                continue;
            }

            int num_relays = usb_relay_device_get_num_relays((intptr_t)cur);
            if (num_relays > 0 && (act.channel < 1 || act.channel > num_relays)) {
                std::cerr << "channel [" << act.channel << "] not found on the device" << std::endl;
                continue;
            }

            std::cout << "Opening device " << idx << " (serial=" << (cur->serial_number?cur->serial_number:"(null)") << ")..." << std::endl;
            intptr_t h = 0;
            if (!dry_run) {
                h = usb_relay_device_open(cur);
                if (!h) {
                    std::cerr << "Failed to open device " << idx << std::endl;
                    continue;
                }
            }

            if (act.mode == 1) {
                std::cout << "Setting ON: device " << idx << " channel " << act.channel << "\n";
                if (!dry_run) {
                    int rc = usb_relay_device_open_one_relay_channel(h, act.channel);
                    if (rc != 0) std::cerr << "usb_relay_device_open_one_relay_channel returned: " << rc << std::endl;
                }
            } else if (act.mode == 2) {
                std::cout << "Setting OFF: device " << idx << " channel " << act.channel << "\n";
                if (!dry_run) {
                    int rc = usb_relay_device_close_one_relay_channel(h, act.channel);
                    if (rc != 0) std::cerr << "usb_relay_device_close_one_relay_channel returned: " << rc << std::endl;
                }
            } else {
                std::string dur = format_duration(act.seconds);
                std::cout << "Activating device " << idx << ", channel " << act.channel << ", for " << dur << "." << std::endl;
                if (!dry_run) {
                    int rc = usb_relay_device_open_one_relay_channel(h, act.channel);
                    if (rc != 0) std::cerr << "usb_relay_device_open_one_relay_channel returned: " << rc << std::endl;
                    if (act.seconds > 0) {
#ifdef _WIN32
                        // Create/open a named event and a mapping so other invocations can 'renew' this timer
                        std::string evt = make_event_name(act);
                        std::string mapName = make_map_name(act);
                        HANDLE hMap = CreateFileMappingA(INVALID_HANDLE_VALUE, NULL, PAGE_READWRITE, 0, sizeof(DWORD), mapName.c_str());
                        if (hMap) {
                            LPVOID pv = MapViewOfFile(hMap, FILE_MAP_ALL_ACCESS, 0, 0, sizeof(DWORD));
                            if (pv) {
                                DWORD init = (DWORD)act.seconds;
                                memcpy(pv, &init, sizeof(DWORD));
                                UnmapViewOfFile(pv);
                            }
                        }

                        HANDLE hEvt = CreateEventA(NULL, FALSE, FALSE, evt.c_str());
                        if (!hEvt) {
                            // fallback to sleep
                            std::this_thread::sleep_for(std::chrono::seconds(act.seconds));
                        } else {
                            int remaining = act.seconds * 1000;
                            while (remaining > 0) {
                                DWORD w = WaitForSingleObject(hEvt, remaining);
                                if (w == WAIT_OBJECT_0) {
                                    // signaled: read mapping to get the new timeout (if present) and apply it
                                    HANDLE hMapR = OpenFileMappingA(FILE_MAP_READ, FALSE, mapName.c_str());
                                    if (hMapR) {
                                        LPVOID pv2 = MapViewOfFile(hMapR, FILE_MAP_READ, 0, 0, sizeof(DWORD));
                                        if (pv2) {
                                                DWORD newSec = 0;
                                                memcpy(&newSec, pv2, sizeof(DWORD));
                                                if (newSec > 0) remaining = (int)newSec * 1000;
                                                // log the renewal with a friendly identifier
                                                std::string id;
                                                if (act.dev_index > 0) id = std::string("index ") + std::to_string(act.dev_index);
                                                else id = std::string("serial '") + act.serial + "'";
                                                std::cout << "Timer renewed for device " << id << " channel " << act.channel << " to " << format_duration((int)newSec) << std::endl;
                                                UnmapViewOfFile(pv2);
                                            }
                                        CloseHandle(hMapR);
                                    } else {
                                        // No mapping; reset to original duration
                                        remaining = act.seconds * 1000;
                                    }
                                    continue;
                                } else if (w == WAIT_TIMEOUT) {
                                    break; // timer expired
                                } else {
                                    // error, bail out of wait
                                    break;
                                }
                            }
                            CloseHandle(hEvt);
                        }
                        if (hMap) CloseHandle(hMap);
#else
                        std::this_thread::sleep_for(std::chrono::seconds(act.seconds));
#endif
                    }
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

    // Open the first enumerated device (positional args select devices explicitly when used)
    intptr_t handle = 0;
    pusb_relay_device_info_t target_info = list;
    handle = usb_relay_device_open(target_info);
    if (!handle) {
        std::cerr << "Failed to open any device." << std::endl;
        usb_relay_device_free_enumerate(list);
        usb_relay_exit();
        return 2;
    }

    std::cout << "Device opened (handle=" << handle << ")." << std::endl;

    // No implicit -c/--channel support; use positional actions instead.
    std::cout << "Turning on all channels..." << std::endl;
    int rc = usb_relay_device_open_all_relay_channel(handle);
    (void)rc;
    usb_relay_device_close(handle);

    usb_relay_device_free_enumerate(list);
    usb_relay_exit();

    std::cout << "Done." << std::endl;
    return 0;
}
