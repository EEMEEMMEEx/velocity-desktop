// System Settings ▸ General ▸ Boot Manager: GRUB's settings and menu, the kernels installed, and the
// kernel's modules (loaded now, kept from loading, loaded at every start, their options).
// Reading: session/velocity-boot-status (through pkexec, without a password, for the menu's entries: only
// root can read grub.cfg); the rest from /proc, /boot and /etc. Changing: session/velocity-boot through
// pkexec (an administrator). VELOCITY_FAKE_BOOT=DIR: a pretend system in DIR, the helpers run without pkexec
// and change only files there (headless tests).
#pragma once

#include <ctime>
#include <functional>
#include <map>
#include <string>
#include <vector>

namespace boot {

struct Entry {
    std::string id, title;   // id: GRUB's menu entry id ("" if it has none)
    std::string value;       // what GRUB_DEFAULT takes for it: "id", "submenu-id>id"
    bool submenu = false;    // a heading: its entries follow, inside=true
    bool inside = false;
    std::string kernel, initrd, params;   // what it starts (a Linux entry), for a copy to edit
};

// a boot item of your own (/etc/velocityos/boot-entries; session/velocity-grub-entries puts it in the menu)
struct Item {
    std::string id;          // "velocityos-1a2b3c4d": GRUB's menu entry id
    std::string kind;        // linux, efi, firmware, reboot, halt
    std::string title;
    std::string a, b;        // linux: the kernel, the initramfs; efi: the program
    std::string params;      // linux: what the kernel is told
};

struct Grub {
    bool present = false;          // /etc/default/grub
    std::string version;           // "2.14"
    std::string writes;            // the file Velocity OS's choices go to
    std::map<std::string, std::string> keys;   // GRUB_TIMEOUT -> "5", as grub-mkconfig will see them
    std::vector<Entry> entries;
    bool entriesKnown = false;     // grub.cfg was read
    std::string get(const std::string& k, const std::string& def = "") const {
        auto it = keys.find(k);
        return it == keys.end() ? def : it->second;
    }
};

struct Kernel {
    std::string version;   // "7.0.0-48-generic"
    bool running = false;
    time_t installed = 0;
    long long size = 0;    // the kernel image and its initramfs
};

struct Module {
    std::string name;
    long long size = 0;
    std::vector<std::string> usedBy;
    int users = 0;
    bool builtIn = false;  // part of the kernel (modules.builtin): can't be unloaded
};

struct State {
    Grub grub;
    std::vector<Kernel> kernels;      // newest first
    std::vector<Module> loaded;       // by name
    std::vector<std::string> blocked; // ours (velocityos-blacklist.conf)
    std::vector<std::string> autoload;                   // ours (modules-load.d/velocityos.conf)
    std::map<std::string, std::string> options;          // ours (velocityos-options.conf)
    std::vector<Item> items;          // in the menu's order
    bool itemsFirst = false;          // before the system's entries (else after)
    bool read = false;
};

const State& state();
bool fake();
// reads it all again; the menu's entries in the background (done then). interactive: may ask for the
// password if polkit wants one
void refresh(std::function<void()> done = {});
void refreshQuick();   // /proc/modules and the lists in /etc only (cheap: every few seconds)

// what is being done right now ("" = nothing): shown with a spinner
const std::string& busy();
using Done = std::function<void(bool ok, const std::string& error)>;
// one velocity-boot call (asks for an administrator); `doing`: what to show meanwhile (English, tr'd)
void change(std::vector<std::string> args, const char* doing, Done done);

// velocity-boot's arguments that make the boot items these
std::vector<std::string> itemsArgs(const std::vector<Item>& items, bool first);
std::string newItemId();
// the kernels in /boot a Linux item can start (full paths), and the initramfs that goes with one ("" none)
std::vector<std::string> kernelFiles();
std::string initrdFor(const std::string& kernel);
// what keeps a boot item from being saved ("" = nothing), English (tr it)
std::string itemProblem(const Item& it);
// a boot item of your own that starts what a menu entry starts (a Linux entry; id and title still to set)
Item copyOf(const Entry& e);

// a module's description and parameters (modinfo)
struct ModInfo {
    std::string description, file, license, version;
    std::vector<std::pair<std::string, std::string>> params;   // name, what it is
};
ModInfo info(const std::string& module);

} // namespace boot
