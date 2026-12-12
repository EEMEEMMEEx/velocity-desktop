#pragma once
// Keyboard layouts and regions: what System Settings offers and how it applies them.
//   Layouts: xkeyboard-config's catalogue (rules/evdev.xml): every layout and variant, with the languages
//   it is for. The user's list is GNOME's (org.gnome.desktop.input-sources sources / xkb-options), read
//   by velocityos-session at login; apply() also hands it to the running velocity-compositor (its control
//   fifo: "keymap"), so a new layout types at once.
//   Regions: glibc's locales (i18n/SUPPORTED, UTF-8 ones), named through iso-codes (in Thai, through its
//   own translations), for org.gnome.system.locale region: the formats (dates, numbers, money, units)
//   the session exports as LC_TIME, LC_NUMERIC... at login.
#include <functional>
#include <string>
#include <vector>

namespace sphere::kbd {

// ----------------------------------------------------------------- layouts
struct Layout {
    std::string id;             // "th", "th+pat" (GNOME's form: layout+variant)
    std::string name;           // "Thai (Pattachote)"
    std::string shortName;      // "th": the menu bar's badge
    std::vector<std::string> languages;   // ISO 639-3 ("tha"); a variant without its own: the layout's
    std::vector<std::string> countries;   // ISO 3166 ("TH")
};
const std::vector<Layout>& layouts();
const Layout* findLayout(const std::string& id);
std::string layoutName(const std::string& id);   // its description, else the id

// the languages that have layouts, by display name (in the interface language), sorted
struct Language { std::string code, name; };   // ISO 639-3
std::vector<Language> layoutLanguages();
std::vector<const Layout*> layoutsFor(const std::string& lang639);

// The user's input sources: ("xkb", "th+pat"), ("ibus", "anthy")...
using Source = std::pair<std::string, std::string>;
std::vector<Source> sources();   // none set: ("xkb", "us")
void setSources(const std::vector<Source>& s);
// the shortcut that switches between the layouts (an xkb grp: option, "" = the default, Super+Space)
std::string switchOption();
void setSwitchOption(const std::string& grp);
struct SwitchChoice { const char* option; const char* label; };   // label: English, show through tr()
const std::vector<SwitchChoice>& switchChoices();
// hands the current sources and options to the running compositor (false: not velocity-compositor)
bool apply();

// ----------------------------------------------------------------- names (iso-codes)
std::string languageName(const std::string& code);   // ISO 639-1 / 639-3, in the interface language
std::string countryName(const std::string& code);    // ISO 3166 alpha-2

// ----------------------------------------------------------------- regions
struct Region {
    std::string locale;          // "th_TH.UTF-8"
    std::string lang, country;   // "th", "TH"
    std::string name;            // "Thailand (Thai)", in the interface language
    bool installed = false;      // generated on this computer (locale -a)
};
const std::vector<Region>& regions();
std::string region();                    // org.gnome.system.locale region; "" = the language's
void setRegion(const std::string& locale);
bool localeInstalled(const std::string& locale);
std::string regionName(const std::string& locale);
// examples in that locale's formats (empty when it isn't installed)
struct Formats {
    bool ok = false;
    std::string date, longDate, time, number, currency;
    bool metric = true;
    int firstDay = 0;   // 0 Sunday, 1 Monday ... 6 Saturday
};
Formats formats(const std::string& locale);
// generates the locale (pkexec: locale-gen), so that apps can use its formats
void installLocale(const std::string& locale, std::function<void(bool ok)> done);

} // namespace sphere::kbd
