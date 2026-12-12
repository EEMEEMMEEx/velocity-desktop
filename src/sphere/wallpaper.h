#pragma once
// Which picture the desktop shows. Wayland itself has no wallpaper protocol,
// so this reads the desktop configuration, first match wins:
//   1. ~/.config/velocityos/settings.conf   wallpaper = /path/photo.jpg
//      ("procedural" forces the built-in scene)
//   2. GNOME (GSettings org.gnome.desktop.background), when someone set it (not the distribution's
//      default): picture-uri, or picture-uri-dark when the colour scheme prefers dark; GNOME's
//      slideshow .xml files give their first picture
//   3. KDE Plasma (plasma-org.kde.plasma.desktop-appletsrc, Image=)
//   4. Velocity OS's default picture (defaultWallpaper(): Resonance Glass, data/wallpapers)
// An empty path means the procedural scene (only when asked for, or when no picture can be read).
// Each screen can have a picture of its own: "wallpaper.HDMI-A-1 = /path" (or "procedural"), keyed by
// the connector; a screen without one shows the desktop's. How pictures fill their screens:
// "wallpaper-fit = fill | fit | stretch | center | tile | span", else GNOME's picture-options.
#include "gfx/types.h"
#include "sphere/settings.h"
#include <string>

namespace sphere {

struct Wallpaper {
    std::string path;     // image file, "" = procedural
    std::string source;   // "velocityos", "gnome", "kde", "default" (for logs)
    bool operator==(const Wallpaper& o) const { return path == o.path; }
};

// Velocity OS's own default picture, installed (share/velocityos/wallpapers) or next to the build
// (data/wallpapers); "" if neither is there
std::string defaultWallpaper();
// screen: a connector name ("" = the desktop's picture)
Wallpaper resolveWallpaper(const Settings& s, const std::string& screen = "");
inline std::string wallpaperKey(const std::string& screen) { return "wallpaper." + screen; }

WallFit wallpaperFit(const Settings& s);
const char* wallFitName(WallFit f);       // "fill", "fit"... (settings value)
WallFit wallFitFromName(const std::string& n, WallFit dflt = WallFit::Fill);

} // namespace sphere
