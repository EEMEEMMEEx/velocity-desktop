#include "greeter/users.h"
#include <algorithm>
#include <cstdlib>
#include <fstream>
#include <pwd.h>
#include <sstream>
#include <unistd.h>

namespace greeter {

namespace {

void uidRange(unsigned& lo, unsigned& hi) {
    lo = 1000, hi = 60000;
    std::ifstream f("/etc/login.defs");
    std::string line;
    while (std::getline(f, line)) {
        std::istringstream is(line);
        std::string k;
        unsigned long v;
        if (!(is >> k >> v)) continue;
        if (k == "UID_MIN") lo = (unsigned)v;
        else if (k == "UID_MAX") hi = (unsigned)v;
    }
}

bool realShell(const char* sh) {
    if (!sh || !*sh) return true;   // empty = /bin/sh
    std::string s = sh;
    return s.find("nologin") == std::string::npos && s != "/bin/false" && s != "/usr/bin/false" && s != "/bin/sync";
}

bool readable(const std::string& p) { return !p.empty() && access(p.c_str(), R_OK) == 0; }

// AccountsService's picture (what GNOME's Settings and most distributions' installers set), else ~/.face
std::string avatarFor(const passwd* pw) {
    for (std::string p : {std::string("/var/lib/AccountsService/icons/") + pw->pw_name,
                          std::string(pw->pw_dir ? pw->pw_dir : "") + "/.face"})
        if (readable(p)) return p;
    return "";
}

} // namespace

std::vector<User> loadUsers(const std::set<std::string>& hidden) {
    unsigned lo, hi;
    uidRange(lo, hi);
    std::vector<User> out;
    setpwent();
    while (passwd* pw = getpwent()) {
        if (pw->pw_uid < lo || pw->pw_uid > hi || !realShell(pw->pw_shell)) continue;
        if (hidden.count(pw->pw_name)) continue;
        User u;
        u.name = pw->pw_name;
        u.uid = pw->pw_uid;
        std::string gecos = pw->pw_gecos ? pw->pw_gecos : "";
        u.real = gecos.substr(0, gecos.find(','));
        if (u.real.empty()) u.real = u.name;
        u.avatar = avatarFor(pw);
        if (std::none_of(out.begin(), out.end(), [&](const User& o) { return o.name == u.name; })) out.push_back(u);
    }
    endpwent();
    std::sort(out.begin(), out.end(), [](const User& a, const User& b) { return a.real < b.real; });
    return out;
}

std::string initials(const std::string& name) {
    std::string out;
    bool start = true;
    int count = 0;
    for (size_t i = 0; i < name.size() && count < 2;) {
        unsigned char c = name[i];
        size_t n = c < 0x80 ? 1 : c < 0xE0 ? 2 : c < 0xF0 ? 3 : 4;
        if (c == ' ' || c == '-' || c == '.' || c == '_') { start = true; i++; continue; }
        if (start) {
            std::string ch = name.substr(i, n);
            if (n == 1) ch[0] = (char)toupper(c);
            out += ch;
            start = false;
            count++;
        }
        i += n;
    }
    return out;
}

} // namespace greeter
