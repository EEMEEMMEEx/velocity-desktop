#pragma once
// The person's fonts (System Settings > Appearance > Advanced > Fonts), kept in settings.conf:
//   font.ui     International: Latin, Greek, Cyrillic and most scripts ("" = Velocity OS's: Inter)
//   font.thai   Thai ("" = Google Sans, Noto Sans Thai)
//   font.cjk    Chinese, Japanese, Korean ("" = Noto Sans CJK)
//   font.mono   monospaced ("" = JetBrains Mono)
//   font.size   other apps' text size, points (GTK, Qt; Velocity OS's own apps keep their sizes)
//   font.others the choice goes to other apps too (fontconfig, GTK 3/4, Qt): 1
// Velocity OS's apps and the shell use them at once (text::setFontChoice + reloadFonts on "settings");
// applyFonts() hands them to everything else.
#include "sphere/settings.h"
#include <string>
#include <vector>

namespace sphere::fonts {

struct Prefs {
    std::string ui, thai, cjk, mono;
    int size = 11;
    bool others = true;
};
Prefs load(const Settings& s);
void save(Settings& s, const Prefs& p);

// installed families (fontconfig, Velocity OS's own included), sorted, each once.
// lang: only those that cover it ("th", "zh", "ja", "ko"; "" = all); mono: monospaced only
std::vector<std::string> families(const std::string& lang = "", bool mono = false);

// the text system (this process): true if the fonts changed (then reload the TextSystem)
bool useHere(const Prefs& p);

// everything else, as chosen:
//  * fontconfig: ~/.config/fontconfig/conf.d/50-velocityos-fonts.conf - sans-serif / system-ui /
//    monospace prefer them, Thai text the Thai font, Chinese / Japanese / Korean the CJK font (browsers,
//    Electron, Qt, GTK, X11 apps all ask fontconfig); Velocity OS's own fonts' folder is added, so others
//    can use Inter and Google Sans too
//  * GTK 3 / 4, libadwaita: org.gnome.desktop.interface font-name, document-font-name,
//    monospace-font-name; gtk-font-name in ~/.config/gtk-3.0 and gtk-4.0 settings.ini
//  * Qt: kdeglobals [General] font / fixed (KDE's platform theme, KDE apps), and qt5ct / qt6ct's
//    [Fonts] if those are set up
// With nothing chosen (or others off) Velocity OS's fontconfig file goes and GTK's keys go back to their
// defaults; Qt's files are left as they are (they may hold the person's own).
void apply(const Prefs& p);

} // namespace sphere::fonts
