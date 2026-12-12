#include "sphere/wallpaper.h"
#include "sphere/sysinfo.h"
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <gio/gio.h>
#include <unistd.h>

namespace sphere {

static bool readable(const std::string& p) { return !p.empty() && access(p.c_str(), R_OK) == 0; }

static std::string fromUri(const std::string& uri) {
    if (uri.rfind("file://", 0) != 0) return uri;   // plain path
    gchar* p = g_filename_from_uri(uri.c_str(), nullptr, nullptr);
    std::string r = p ? p : "";
    g_free(p);
    return r;
}

// GNOME slideshow / day-night .xml: the first <file> that is an image
static std::string firstXmlPicture(const std::string& xml) {
    std::ifstream f(xml);
    std::string t((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
    for (size_t p = 0; (p = t.find("<file", p)) != std::string::npos;) {
        size_t gt = t.find('>', p), end = t.find("</file>", p);
        if (gt == std::string::npos || end == std::string::npos) break;
        std::string v = t.substr(gt + 1, end - gt - 1);
        size_t a = v.find_first_not_of(" \t\r\n"), b = v.find_last_not_of(" \t\r\n");
        if (a != std::string::npos && v.find('<') == std::string::npos) {
            v = v.substr(a, b - a + 1);
            if (readable(v)) return v;
        }
        p = end + 7;
    }
    return "";
}

static GSettings* gsettings(const char* schema) {
    GSettingsSchemaSource* src = g_settings_schema_source_get_default();
    if (!src) return nullptr;
    GSettingsSchema* sc = g_settings_schema_source_lookup(src, schema, TRUE);
    if (!sc) return nullptr;   // not installed: g_settings_new() would abort
    g_settings_schema_unref(sc);
    return g_settings_new(schema);
}

static std::string gstr(GSettings* s, const char* key) {
    GSettingsSchema* sc = nullptr;
    g_object_get(s, "settings-schema", &sc, nullptr);
    bool has = sc && g_settings_schema_has_key(sc, key);
    if (sc) g_settings_schema_unref(sc);
    if (!has) return "";
    gchar* v = g_settings_get_string(s, key);
    std::string r = v ? v : "";
    g_free(v);
    return r;
}

// someone chose it (dconf has a value), rather than it being the schema's default
static bool userSet(GSettings* s, const char* key) {
    GSettingsSchema* sc = nullptr;
    g_object_get(s, "settings-schema", &sc, nullptr);
    bool has = sc && g_settings_schema_has_key(sc, key);
    if (sc) g_settings_schema_unref(sc);
    if (!has) return false;
    GVariant* v = g_settings_get_user_value(s, key);
    if (v) g_variant_unref(v);
    return v != nullptr;
}

static std::string gnomeWallpaper() {
    // kept for the life of the process: reads go through dconf, which notices
    // changes by itself, so polling this picks up a new wallpaper
    static GSettings* bg = gsettings("org.gnome.desktop.background");
    static GSettings* ui = gsettings("org.gnome.desktop.interface");
    if (!bg) return "";
    // the distribution's default picture gives way to Velocity OS's
    if (!userSet(bg, "picture-uri") && !userSet(bg, "picture-uri-dark")) return "";
    if (gstr(bg, "picture-options") == "none") return "";
    bool dark = ui && gstr(ui, "color-scheme") == "prefer-dark";
    std::string uri = dark ? gstr(bg, "picture-uri-dark") : "";
    if (uri.empty()) uri = gstr(bg, "picture-uri");
    std::string p = fromUri(uri);
    if (p.size() > 4 && p.compare(p.size() - 4, 4, ".xml") == 0) p = firstXmlPicture(p);
    return readable(p) ? p : "";
}

static std::string kdeWallpaper() {
    const char* x = getenv("XDG_CONFIG_HOME");
    std::string cfg = (x && *x ? std::string(x) : sysinfo::homeDir() + "/.config") +
                      "/plasma-org.kde.plasma.desktop-appletsrc";
    std::ifstream f(cfg);
    std::string line, found;
    while (std::getline(f, line))
        if (line.rfind("Image=", 0) == 0) found = fromUri(line.substr(6));
    if (!found.empty() && found.back() == '/') return "";   // a wallpaper package dir, not a file
    return readable(found) ? found : "";
}

static const char* kFits[] = {"fill", "fit", "stretch", "center", "tile", "span"};
const char* wallFitName(WallFit f) { return kFits[(int)f]; }
WallFit wallFitFromName(const std::string& n, WallFit dflt) {
    for (int i = 0; i < 6; i++)
        if (n == kFits[i]) return (WallFit)i;
    return dflt;
}

WallFit wallpaperFit(const Settings& s) {
    std::string own = s.str("wallpaper-fit");
    if (!own.empty()) return wallFitFromName(own);
    static GSettings* bg = gsettings("org.gnome.desktop.background");
    if (!bg) return WallFit::Fill;
    std::string g = gstr(bg, "picture-options");
    return g == "scaled" ? WallFit::Fit : g == "stretched" ? WallFit::Stretch : g == "centered" ? WallFit::Center
         : g == "wallpaper" ? WallFit::Tile : g == "spanned" ? WallFit::Span : WallFit::Fill;
}

Wallpaper resolveWallpaper(const Settings& s, const std::string& screen) {
    if (!screen.empty()) {   // this screen's own picture
        std::string mine = s.str(wallpaperKey(screen));
        if (mine == "procedural") return {"", "screen"};
        mine = fromUri(mine);
        if (readable(mine)) return {mine, "screen"};
    }
    std::string own = s.str("wallpaper");
    if (own == "procedural") return {"", "velocityos"};
    own = fromUri(own);
    if (readable(own)) return {own, "velocityos"};
    if (std::string g = gnomeWallpaper(); !g.empty()) return {g, "gnome"};
    if (std::string k = kdeWallpaper(); !k.empty()) return {k, "kde"};
    return {defaultWallpaper(), "default"};
}

std::string defaultWallpaper() {
    static const std::string found = [] {
        std::error_code ec;
        auto exeDir = std::filesystem::read_symlink("/proc/self/exe", ec).parent_path();
        for (auto dir : {exeDir / ".." / "share" / "velocityos" / "wallpapers", exeDir / ".." / "data" / "wallpapers",
                         std::filesystem::path("data/wallpapers")}) {
            auto f = dir / "resonance-glass.jpg";
            if (readable(f.string())) return std::filesystem::absolute(f, ec).lexically_normal().string();
        }
        return std::string();
    }();
    return found;
}

} // namespace sphere
