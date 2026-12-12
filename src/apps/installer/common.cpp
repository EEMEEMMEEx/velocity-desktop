#include "apps/installer/common.h"
#include "sphere/theme.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <sstream>

namespace inst {

using sphere::fg;
using sphere::kAccent;

static size_t cpLen(unsigned char c) { return c < 0x80 ? 1 : c < 0xE0 ? 2 : c < 0xF0 ? 3 : 4; }
static uint32_t cpAt(const std::string& s, size_t i) {
    unsigned char c = s[i];
    size_t n = cpLen(c);
    if (n == 1 || i + n > s.size()) return c;
    uint32_t v = c & (0xFF >> (n + 1));
    for (size_t k = 1; k < n; k++) v = (v << 6) | (s[i + k] & 0x3F);
    return v;
}
// Thai marks above and below, and the general combining marks: they stay with the letter before them
static bool combining(uint32_t c) {
    return c == 0x0E31 || (c >= 0x0E34 && c <= 0x0E3A) || (c >= 0x0E47 && c <= 0x0E4E) || (c >= 0x0300 && c <= 0x036F);
}

std::vector<std::string> wrap(text::TextSystem& ts, text::Font f, float size, const std::string& s, float maxW) {
    std::vector<std::string> out;
    std::string line;
    auto fits = [&](const std::string& t) { return ts.measure(f, size, t) <= maxW; };
    size_t i = 0;
    while (i <= s.size()) {
        size_t sp = s.find_first_of(" \n", i);
        std::string word = s.substr(i, sp == std::string::npos ? std::string::npos : sp - i);
        std::string trial = line.empty() ? word : line + " " + word;
        if (fits(trial)) {
            line = trial;
        } else {
            if (!line.empty()) out.push_back(line);
            line.clear();
            if (fits(word)) {
                line = word;
            } else {   // by characters
                size_t j = 0;
                while (j < word.size()) {
                    size_t k = j + cpLen(word[j]);
                    while (k < word.size() && combining(cpAt(word, k))) k += cpLen(word[k]);
                    std::string next = line + word.substr(j, k - j);
                    if (!line.empty() && !fits(next)) {
                        out.push_back(line);
                        line = word.substr(j, k - j);
                    } else {
                        line = next;
                    }
                    j = k;
                }
            }
        }
        if (sp == std::string::npos) break;
        if (s[sp] == '\n') {
            out.push_back(line);
            line.clear();
        }
        i = sp + 1;
    }
    if (!line.empty()) out.push_back(line);
    return out;
}

float paragraph(gfx::Renderer& r, text::TextSystem& ts, text::Font f, float size, float x, float y, float maxW,
                const std::string& s, Color c, float lh) {
    if (lh <= 0) lh = std::round(size * 1.38f);
    auto lines = wrap(ts, f, size, s, maxW);
    for (size_t i = 0; i < lines.size(); i++) ts.draw(r, f, size, x, y + i * lh, lines[i], c);
    return lines.size() * lh;
}

void radio(gfx::Renderer& r, const Rect& f, bool on, bool enabled) {
    float a = enabled ? 1.f : 0.4f;
    if (on) {
        r.rect(f, f.h / 2, kAccent.alpha(a));
        float d = f.h * 0.38f;
        r.rect({f.cx() - d / 2, f.cy() - d / 2, d, d}, d / 2, Color::white(a));
    } else {
        r.rect(f, f.h / 2, sphere::isDark() ? Color::white(0.08f * a) : Color::white(a));
        r.rectBorder(f, f.h / 2, Color::black(0), 1, fg(0.28f * a));
    }
}

void checkbox(gfx::Renderer& r, const Rect& f, bool on, bool enabled) {
    float a = enabled ? 1.f : 0.4f;
    if (on) {
        r.rect(f, 4, kAccent.alpha(a));
        // the tick: two strokes
        float x = f.x, y = f.y, s = f.w;
        auto seg = [&](float x0, float y0, float x1, float y1) {
            float len = std::hypot(x1 - x0, y1 - y0), steps = std::ceil(len * 2);
            for (int i = 0; i <= steps; i++) {
                float t = i / steps, px = x0 + (x1 - x0) * t, py = y0 + (y1 - y0) * t;
                r.rect({px - 1.1f, py - 1.1f, 2.2f, 2.2f}, 1.1f, Color::white(a));
            }
        };
        seg(x + s * 0.24f, y + s * 0.52f, x + s * 0.42f, y + s * 0.70f);
        seg(x + s * 0.42f, y + s * 0.70f, x + s * 0.76f, y + s * 0.30f);
    } else {
        r.rect(f, 4, sphere::isDark() ? Color::white(0.08f * a) : Color::white(a));
        r.rectBorder(f, 4, Color::black(0), 1, fg(0.28f * a));
    }
}

// ---------------------------------------------------------------- time zones
static float coord(const std::string& s, size_t& i, int degDigits) {
    // ±DDMM[SS] / ±DDDMM[SS]
    int sign = s[i] == '-' ? -1 : 1;
    i++;
    size_t j = i;
    while (j < s.size() && isdigit((unsigned char)s[j])) j++;
    std::string d = s.substr(i, j - i);
    i = j;
    if ((int)d.size() < degDigits + 2) return 0;
    float deg = std::atof(d.substr(0, degDigits).c_str());
    float min = std::atof(d.substr(degDigits, 2).c_str());
    float sec = d.size() >= (size_t)degDigits + 4 ? std::atof(d.substr(degDigits + 2, 2).c_str()) : 0;
    return sign * (deg + min / 60 + sec / 3600);
}

const std::vector<Zone>& zones() {
    static std::vector<Zone> z = [] {
        std::vector<Zone> out;
        const char* dir = getenv("TZDIR");
        std::string base = dir && *dir ? dir : "/usr/share/zoneinfo";
        std::ifstream f(base + "/zone1970.tab");
        if (!f) f.open(base + "/zone.tab");
        std::string line;
        while (std::getline(f, line)) {
            if (line.empty() || line[0] == '#') continue;
            std::istringstream ss(line);
            std::string cc, co, id;
            if (!std::getline(ss, cc, '\t') || !std::getline(ss, co, '\t') || !std::getline(ss, id, '\t')) continue;
            Zone zn;
            zn.id = id;
            zn.cc = cc.substr(0, 2);
            size_t i = 0;
            zn.lat = coord(co, i, 2);
            zn.lon = coord(co, i, 3);
            std::string city = id.substr(id.rfind('/') + 1);
            std::replace(city.begin(), city.end(), '_', ' ');
            zn.city = city;
            out.push_back(zn);
        }
        std::sort(out.begin(), out.end(), [](const Zone& a, const Zone& b) { return a.city < b.city; });
        return out;
    }();
    return z;
}

const Zone* findZone(const std::string& id) {
    for (auto& z : zones())
        if (z.id == id) return &z;
    return nullptr;
}

const Zone* nearestZone(float lat, float lon) {
    const Zone* best = nullptr;
    float bd = 1e9f;
    for (auto& z : zones()) {
        float dl = std::fabs(z.lon - lon);
        if (dl > 180) dl = 360 - dl;
        float d = (z.lat - lat) * (z.lat - lat) + dl * dl * std::pow(std::cos(lat * 3.14159f / 180), 2.f);
        if (d < bd) bd = d, best = &z;
    }
    return best;
}

std::string currentZone() {
    std::error_code ec;
    std::string t = std::filesystem::read_symlink("/etc/localtime", ec).string();
    size_t p = t.find("zoneinfo/");
    if (p == std::string::npos) return "";
    std::string id = t.substr(p + 9);
    return findZone(id) ? id : "";
}

std::string timeIn(const std::string& zone) {
    const char* old = getenv("TZ");
    std::string keep = old ? old : "";
    setenv("TZ", zone.c_str(), 1);
    tzset();
    time_t now = time(nullptr);
    std::tm tm{};
    localtime_r(&now, &tm);
    if (old) setenv("TZ", keep.c_str(), 1);
    else unsetenv("TZ");
    tzset();
    char buf[16];
    strftime(buf, sizeof buf, "%H:%M", &tm);
    return buf;
}

constexpr float kLatTop = 80, kLatBottom = -58;

void mapPoint(const Rect& f, float lat, float lon, float& x, float& y) {
    lat = std::clamp(lat, kLatBottom + 3, kLatTop - 3);   // Antarctica's stations sit on the bottom edge
    x = f.x + (lon + 180) / 360 * f.w;
    y = f.y + (kLatTop - lat) / (kLatTop - kLatBottom) * f.h;
}

void mapLatLon(const Rect& f, float x, float y, float& lat, float& lon) {
    lon = (x - f.x) / f.w * 360 - 180;
    lat = kLatTop - (y - f.y) / f.h * (kLatTop - kLatBottom);
}

void zoneMap(gfx::Renderer& r, const Rect& f, const std::string& sel, double t, Color dots) {
    // the equator and the tropics, faint
    for (float lat : {23.44f, 0.f, -23.44f}) {
        float x, y;
        mapPoint(f, lat, 0, x, y);
        r.rect({f.x, y, f.w, 1}, 0, dots.alpha(dots.a * (lat == 0 ? 0.35f : 0.18f)));
    }
    // land, roughly: a soft glow round every zone's city (they crowd where people live), then the dots
    for (auto& z : zones()) {
        float x, y;
        mapPoint(f, z.lat, z.lon, x, y);
        float rr = f.w * 0.018f;
        r.rect({x - rr, y - rr, 2 * rr, 2 * rr}, rr, dots.alpha(dots.a * 0.16f));
    }
    const Zone* s = nullptr;
    for (auto& z : zones()) {
        float x, y;
        mapPoint(f, z.lat, z.lon, x, y);
        if (z.id == sel) s = &z;
        r.rect({x - 1.6f, y - 1.6f, 3.2f, 3.2f}, 1.6f, dots);
    }
    if (s) {
        float x, y;
        mapPoint(f, s->lat, s->lon, x, y);
        float k = (float)std::fmod(t, 1.6) / 1.6f;
        float rr = 4 + 14 * k;
        r.rect({x - rr, y - rr, 2 * rr, 2 * rr}, rr, kAccent.alpha(0.35f * (1 - k)));
        r.rect({x - 5, y - 5, 10, 10}, 5, Color::white());
        r.rect({x - 3.5f, y - 3.5f, 7, 7}, 3.5f, kAccent);
        // the meridian through it
        r.rect({x - 0.5f, f.y, 1, f.h}, 0, kAccent.alpha(0.35f));
    }
}

} // namespace inst
