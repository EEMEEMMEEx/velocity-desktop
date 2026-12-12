#pragma once
// The release: its number (CMake's project VERSION, from 0.1.0) and its name. Each minor version is
// named after a city of Japan, in this order; the patch releases of one keep its name (0.1.0 and
// 0.1.3 are both Kyoto). A version past the table has a number only.
#include <cstdio>
#include <string>

#ifndef VELOCITY_VERSION
#define VELOCITY_VERSION "0.1.0"
#endif

namespace sphere::version {

inline const char* number() { return VELOCITY_VERSION; }

// "Kyoto" for 0.1.x; "" when the table has none for it
inline const char* name() {
    static const char* const kCities[] = {
        "",          // 0.0: before the first release
        "Kyoto",     // 0.1
        "Nara",      // 0.2
        "Osaka",     // 0.3
        "Kobe",      // 0.4
        "Nagoya",    // 0.5
        "Kanazawa",  // 0.6
        "Sendai",    // 0.7
        "Sapporo",   // 0.8
        "Hiroshima", // 0.9
        "Tokyo",     // 1.0
        "Yokohama",  // 1.1
        "Fukuoka",   // 1.2
        "Nagasaki",  // 1.3
        "Hakodate",  // 1.4
        "Kamakura",  // 1.5
    };
    int major = 0, minor = 0;
    if (std::sscanf(VELOCITY_VERSION, "%d.%d", &major, &minor) != 2 || minor > 9) return "";
    int i = major * 10 + minor;
    return i >= 0 && i < (int)(sizeof kCities / sizeof *kCities) ? kCities[i] : "";
}

// "Kyoto 0.1.0", or the number alone
inline std::string full() {
    std::string n = name();
    return n.empty() ? number() : n + " " + number();
}

} // namespace sphere::version
