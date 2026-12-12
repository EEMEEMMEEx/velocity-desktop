#pragma once
// Small things the installer (velocity-installer) and the Setup Assistant (velocity-setup) share: wrapped
// text, radio buttons and checkboxes in the Velocity OS style, and the time zone table with its dot map.
#include "gfx/renderer.h"
#include "text/text.h"

#include <string>
#include <vector>

namespace inst {

// lines of at most maxW: at spaces, and inside a word wider than a line by characters (Thai and CJK
// have no spaces between words; a combining mark stays with its letter)
std::vector<std::string> wrap(text::TextSystem& ts, text::Font f, float size, const std::string& s, float maxW);
// draws them from (x, y) (the first line's top), lh apart; returns the height used
float paragraph(gfx::Renderer& r, text::TextSystem& ts, text::Font f, float size, float x, float y, float maxW,
                const std::string& s, Color c, float lh = 0);

void radio(gfx::Renderer& r, const Rect& f, bool on, bool enabled = true);
void checkbox(gfx::Renderer& r, const Rect& f, bool on, bool enabled = true);

// ---------------------------------------------------------------- time zones
struct Zone {
    std::string id;     // "Asia/Bangkok"
    std::string city;   // "Bangkok"
    std::string cc;     // "TH" (the first country of zone1970.tab's list)
    float lat = 0, lon = 0;
};
// tzdata's zone1970.tab (else zone.tab), by city; empty if neither is there
const std::vector<Zone>& zones();
const Zone* findZone(const std::string& id);
// the zone nearest to a point of the map
const Zone* nearestZone(float lat, float lon);
// the machine's zone (/etc/localtime's target), "" if it isn't one of zones()
std::string currentZone();
// local time there: "14:32"
std::string timeIn(const std::string& zone);
// the dot map of the zones (equirectangular, latitudes 80 N to 58 S) in f; `sel` pulses in the accent
// colour at phase t (seconds). mapPoint / mapLatLon convert between it and the box.
void zoneMap(gfx::Renderer& r, const Rect& f, const std::string& sel, double t, Color dots);
void mapPoint(const Rect& f, float lat, float lon, float& x, float& y);
void mapLatLon(const Rect& f, float x, float y, float& lat, float& lon);

} // namespace inst
