// Quick Look: the preview window Space opens in Files.
//   velocity-files --quicklook [--follow] PATH...
// Pictures fill the window. Source code is shown with line numbers and colours (syntax.h), plain text
// and Markdown as text. Music plays with its cover, title and artist; movies play in the window
// (media.h: FFmpeg). PDFs show their first page (pdftoppm, cached). Anything else: its big icon with
// name, kind, size and date.
// The title bar has the name and "Open with <App>". Space, Esc or ⌘W close it. With --follow it
// belongs to a Files window: "show PATH" lines on stdin change what it shows, arrow keys are sent
// back as "key up|down|left|right" lines on stdout, and it closes when that window does.
#include "common.h"
#include "media.h"
#include "ops.h"
#include "syntax.h"
#include "sphere/appindex.h"

#include <gdk-pixbuf/gdk-pixbuf.h>
#include <gio/gio.h>
#include <xkbcommon/xkbcommon-keysyms.h>

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstring>
#include <fcntl.h>
#include <filesystem>
#include <fstream>
#include <memory>
#include <mutex>
#include <sys/stat.h>
#include <thread>
#include <unistd.h>

namespace finder {

using namespace sphere;
using namespace text;

namespace {

const float kTitleH = 38;

// a picture of a document's first page / a movie frame, made once and cached
struct Render {
    std::atomic<bool> done{false};
    std::string png;   // "" = couldn't
};

std::string cacheFor(const std::string& path, long long mtime, const char* tag) {
    std::string key = path + "@" + std::to_string(mtime) + tag;
    gchar* md5 = g_compute_checksum_for_string(G_CHECKSUM_MD5, key.c_str(), -1);
    std::string dir = std::string(g_get_user_cache_dir()) + "/velocityos/quicklook";
    g_mkdir_with_parents(dir.c_str(), 0700);
    std::string out = dir + "/" + md5 + ".png";
    g_free(md5);
    return out;
}

bool run(const std::vector<std::string>& argv) {
    std::vector<char*> a;
    for (auto& s : argv) a.push_back(const_cast<char*>(s.c_str()));
    a.push_back(nullptr);
    gint status = 1;
    GError* e = nullptr;
    bool ok = g_spawn_sync(nullptr, a.data(), nullptr, (GSpawnFlags)(G_SPAWN_SEARCH_PATH | G_SPAWN_STDOUT_TO_DEV_NULL | G_SPAWN_STDERR_TO_DEV_NULL),
                           nullptr, nullptr, nullptr, nullptr, &status, &e);
    if (e) g_error_free(e);
    return ok && g_spawn_check_wait_status(status, nullptr);
}

std::shared_ptr<Render> renderAsync(const FileEntry& e, bool pdf) {
    auto r = std::make_shared<Render>();
    std::string out = cacheFor(e.path, e.mtime, pdf ? "pdf" : "video");
    if (access(out.c_str(), R_OK) == 0) {
        r->png = out;
        r->done = true;
        return r;
    }
    std::string path = e.path;
    std::thread([r, out, path, pdf] {
        std::string tmp = out + ".part";
        bool ok;
        if (pdf) {   // page 1, 1400 px wide; pdftoppm adds the extension itself
            ok = run({"pdftoppm", "-png", "-f", "1", "-l", "1", "-singlefile", "-scale-to-x", "1400", "-scale-to-y", "-1", path, tmp}) &&
                 rename((tmp + ".png").c_str(), out.c_str()) == 0;
        } else {      // a frame a little way in (the first is often black)
            ok = run({"ffmpeg", "-loglevel", "error", "-y", "-ss", "1", "-i", path, "-frames:v", "1", "-vf",
                      "scale='min(1600,iw)':-2", "-f", "image2", "-c:v", "png", tmp}) &&
                 rename(tmp.c_str(), out.c_str()) == 0;
            if (!ok)   // shorter than a second
                ok = run({"ffmpeg", "-loglevel", "error", "-y", "-i", path, "-frames:v", "1", "-f", "image2", "-c:v", "png", tmp}) &&
                     rename(tmp.c_str(), out.c_str()) == 0;
        }
        if (ok) r->png = out;
        r->done = true;
    }).detach();
    return r;
}

bool isPdf(const FileEntry& e) { return e.type == "application/pdf"; }
bool isVideo(const FileEntry& e) { return e.type.rfind("video/", 0) == 0; }
bool isAudio(const FileEntry& e) { return e.type.rfind("audio/", 0) == 0; }
bool isPicture(const FileEntry& e) { return e.type.rfind("image/", 0) == 0 && e.type != "image/svg+xml"; }

// Text to show as text: what Files calls text, and anything else small that reads as text (no NULs,
// valid UTF-8 at the start): Makefile, .gitignore, a .conf or source file with no known type
bool showsAsText(const FileEntry& e) {
    if (isText(e)) return true;
    if (e.dir || e.app >= 0 || e.size > 2 * 1024 * 1024 || isPicture(e) || isVideo(e) || isAudio(e) || isPdf(e)) return false;
    if (e.type.rfind("application/", 0) == 0 && e.type != "application/octet-stream" && e.type != "application/x-zerosize" &&
        !syntax::detect(e.path, "", e.type))
        return false;   // a known kind of document (zip, office...)
    std::ifstream in(e.path, std::ios::binary);
    char b[8192];
    in.read(b, sizeof b);
    std::streamsize n = in.gcount();
    if (n <= 0) return e.size == 0;
    if (memchr(b, 0, (size_t)n)) return false;
    const gchar* end = nullptr;
    g_utf8_validate(b, (gssize)n, &end);
    return end && end - b >= n - 4;   // (a character cut at the end of the sample)
}

// colours of the code view (syntax::Kind), light and dark
Color codeColor(syntax::Kind k) {
    bool d = isDark();
    switch (k) {
    case syntax::Comment: return d ? Color::rgb(127, 140, 152) : Color::rgb(108, 121, 134);
    case syntax::String: return d ? Color::rgb(252, 106, 93) : Color::rgb(196, 26, 22);
    case syntax::Number: return d ? Color::rgb(208, 191, 105) : Color::rgb(28, 0, 207);
    case syntax::Keyword: return d ? Color::rgb(252, 95, 163) : Color::rgb(155, 35, 147);
    case syntax::Type: return d ? Color::rgb(93, 216, 255) : Color::rgb(11, 79, 121);
    case syntax::Function: return d ? Color::rgb(103, 183, 164) : Color::rgb(50, 109, 116);
    case syntax::Preproc: return d ? Color::rgb(253, 143, 63) : Color::rgb(100, 56, 32);
    case syntax::Tag: return d ? Color::rgb(93, 216, 255) : Color::rgb(11, 79, 121);
    case syntax::Attr: return d ? Color::rgb(208, 168, 255) : Color::rgb(130, 70, 190);
    case syntax::Added: return d ? Color::rgb(103, 214, 116) : Color::rgb(30, 130, 50);
    case syntax::Removed: return d ? Color::rgb(252, 106, 93) : Color::rgb(196, 26, 22);
    case syntax::Heading: return d ? Color::rgb(160, 160, 165) : Color::rgb(110, 110, 115);
    default: return isDark() ? Color::white(0.88f) : Color::black(0.86f);
    }
}

// the width of a piece of the monospaced grid: Thai vowels above and below and tone marks take none
int cells(const std::string& s, size_t a, size_t b) {
    int n = 0;
    for (size_t i = a; i < b && i < s.size();) {
        unsigned char c = (unsigned char)s[i];
        size_t len = c < 0x80 ? 1 : c < 0xE0 ? 2 : c < 0xF0 ? 3 : 4;
        uint32_t cp = len == 3 && i + 2 < s.size() ? ((c & 0x0F) << 12) | (((unsigned char)s[i + 1] & 0x3F) << 6) | ((unsigned char)s[i + 2] & 0x3F) : 0;
        bool mark = cp == 0x0E31 || (cp >= 0x0E34 && cp <= 0x0E3A) || (cp >= 0x0E47 && cp <= 0x0E4E) || (cp >= 0x0300 && cp <= 0x036F);
        if (!mark) n++;
        i += len;
    }
    return n;
}

// a probe of a music or movie file, and its cover art, made off the UI thread
struct Probe {
    std::atomic<bool> done{false};
    media::Info info;
    std::string cover;   // png ("" = none)
};

class QuickLook : public FilesApp {
public:
    QuickLook(std::vector<std::string> paths, bool follow, int w, int h)
        : FilesApp(w, h), paths_(std::move(paths)), follow_(follow) {
        setMinSize(320, 220);
    }

protected:
    bool toolbarWindow() const override { return false; }
    float titleBarH() const override { return kTitleH; }
    void languageChanged() override {
        if (!cur_.path.empty()) setTitle(placeName(cur_.path));
    }

    void started(const std::vector<std::string>&) override {
        show(paths_.empty() ? "" : paths_[0]);
        if (follow_) {
            fcntl(0, F_SETFL, O_NONBLOCK);
            watchFd(0, [this] { readFiles(); });
        }
    }

    bool key(const platform::InputEvent& e) override {
        bool cmd = e.ctrl || e.super;
        if (player_) {   // Return plays or pauses, J / L ten seconds back or on
            if (e.keysym == XKB_KEY_Return || e.keysym == XKB_KEY_KP_Enter || e.keysym == XKB_KEY_k) {
                togglePlay();
                return true;
            }
            if (e.keysym == XKB_KEY_j || e.keysym == XKB_KEY_l) {
                player_->seek(player_->position() + (e.keysym == XKB_KEY_j ? -10 : 10));
                if (playWanted_) player_->play();
                redraw();
                return true;
            }
        }
        switch (e.keysym) {
        case XKB_KEY_space: case XKB_KEY_Escape: quit(); return true;
        case XKB_KEY_Up: step("up", -1); return true;
        case XKB_KEY_Down: step("down", 1); return true;
        case XKB_KEY_Left: step("left", -1); return true;
        case XKB_KEY_Right: step("right", 1); return true;
        case XKB_KEY_o: case XKB_KEY_O:
            if (cmd) openIt();
            return cmd;
        }
        return false;
    }

    void click(const std::string& part, bool) override {
        if (part == "open") openIt();
        else if (part == "media:play" || part == "media:video") togglePlay();
        else if (part == "media:bar" && player_ && player_->duration() > 0) {   // jump there; held: scrub
            scrubbing_ = true;
            scrubTo(mouseX());
        }
    }

    void drag(float x, float) override {
        if (scrubbing_) scrubTo(x);
    }

    void release() override {
        if (!scrubbing_) return;
        scrubbing_ = false;
        if (player_) {
            player_->seek(scrubT_);
            if (playWanted_) player_->play();
        }
        redraw();
    }

    void scroll(const std::string&, float dy) override {
        scroll_ = std::clamp(scroll_ + dy * 2.5f, 0.f, maxScroll_);
        redraw();
    }

    void tick() override {
        while (g_main_context_iteration(nullptr, FALSE)) {}
        if (r().takeDecoded()) redraw();
        if (probe_ && probe_->done && !player_ && (probe_->info.audio || probe_->info.video)) {   // ready: it plays
            // decoded at about the size shown (the window may not have its size yet, or be resizing to it)
            float sc = std::max(1.f, r().scale());
            int mw = std::clamp((int)(std::max(window().w, 960.f) * sc), 640, 1920);
            int mh = std::clamp((int)(std::max(window().h, 540.f) * sc), 360, 1200);
            player_ = std::make_unique<media::Player>(cur_.path, probe_->info, mw, mh);
            player_->play();
            playWanted_ = true;
            redraw();
        }
        if (probe_ && !probe_->done) animate();
        if (player_) {
            if (player_->playing() && player_->ended()) {   // at the end: stops there
                player_->pause();
                playWanted_ = false;
                redraw();
            }
            if (mouseX() != lastMx_ || mouseY() != lastMy_) {   // the controls show while the pointer moves
                lastMx_ = mouseX();
                lastMy_ = mouseY();
                movedAt_ = now();
                redraw();
            }
            if (player_->playing() || player_->waiting()) {
                animate();
                redraw();
            } else if (now() - movedAt_ < 3) {
                animate();
            }
        }
        if (render_ && render_->done && !renderShown_) {
            renderShown_ = true;
            redraw();
        }
        if (render_ && !render_->done) animate();   // keep ticking until the page / frame is ready
    }

    void build(ui::Node& root, bool focused) override;

private:
    void show(const std::string& path) {
        cur_ = entryFor(path);
        scroll_ = 0;
        lines_.clear();
        spans_.clear();
        rows_.clear();
        rowsW_ = -1;
        lang_ = nullptr;
        text_ = false;
        render_.reset();
        renderShown_ = false;
        player_.reset();
        probe_.reset();
        r().dropStream(frameTex_);
        scrubbing_ = false;
        if (showsAsText(cur_)) {
            text_ = true;
            loadText();
            lang_ = syntax::detect(cur_.path, lines_.empty() ? "" : lines_[0], cur_.type);
            if (!syntax::prose(lang_)) spans_ = syntax::highlight(lang_, lines_);
        } else if (isPdf(cur_)) {
            render_ = renderAsync(cur_, true);
        } else if (isVideo(cur_) || isAudio(cur_)) {
            if (isVideo(cur_)) render_ = renderAsync(cur_, false);   // a still to show until it plays
            auto p = std::make_shared<Probe>();
            probe_ = p;
            std::string path = cur_.path, cover = cacheFor(cur_.path, cur_.mtime, "cover");
            std::thread([p, path, cover] {
                p->info = media::probe(path);
                if (p->info.cover && (access(cover.c_str(), R_OK) == 0 || media::coverArt(path, cover))) p->cover = cover;
                p->done = true;
            }).detach();
        }
        opener_.clear();
        if (!cur_.dir) {
            auto o = files::openers(cur_.path);
            if (!o.empty()) opener_ = o[0].name;
        }
        setTitle(placeName(cur_.path));
        redraw();
    }

    void loadText() {
        std::ifstream in(cur_.path, std::ios::binary);
        std::string line;
        size_t bytes = 0;
        while (std::getline(in, line) && lines_.size() < 5000 && bytes < 512 * 1024) {
            bytes += line.size() + 1;
            if (!line.empty() && line.back() == '\r') line.pop_back();
            std::string out;   // tabs to 4 spaces, control characters dropped
            for (char c : line) {
                if (c == '\t') out.append(4 - out.size() % 4, ' ');
                else if ((unsigned char)c >= 0x20 || (unsigned char)c >= 0x80) out += c;
            }
            lines_.push_back(out);
        }
        for (auto& l : lines_)
            if (!g_utf8_validate(l.c_str(), (gssize)l.size(), nullptr)) {
                gchar* fixed = g_utf8_make_valid(l.c_str(), (gssize)l.size());
                l = fixed;
                g_free(fixed);
            }
    }

    void step(const char* dir, int delta) {
        if (follow_) {   // Files moves its selection and tells us what to show
            std::string line = std::string("key ") + dir + "\n";
            if (write(1, line.data(), line.size()) < 0) quit();
            return;
        }
        if (paths_.size() < 2) return;
        idx_ = (int)((idx_ + delta + (int)paths_.size()) % (int)paths_.size());
        show(paths_[idx_]);
    }

    void readFiles() {
        char b[1024];
        ssize_t k;
        bool eof = false;
        while ((k = read(0, b, sizeof b)) > 0) in_.append(b, k);
        if (k == 0) eof = true;
        for (size_t nl; (nl = in_.find('\n')) != std::string::npos;) {
            std::string line = in_.substr(0, nl);
            in_.erase(0, nl + 1);
            if (line.rfind("show ", 0) == 0) show(line.substr(5));
        }
        if (eof) quit();   // Files closed us (or went away)
    }

    void openIt() {
        if (cur_.dir) {
            openApp("files", cur_.path);
            return;
        }
        std::string p = cur_.path;
        withToken([p](std::string token) { files::open(p, token); });
    }

    void buildGeneric(ui::Node& area);
    void buildText(ui::Node& area, const Rect& W);
    void buildMusic(ui::Node& area);
    void buildVideo(ui::Node& root, ui::Node& area, const Rect& W);
    ui::Node& mediaControls(bool overVideo, float width);

    void togglePlay() {
        if (!player_) return;
        if (player_->playing()) player_->pause();
        else player_->play();
        playWanted_ = player_->playing();
        movedAt_ = now();
        redraw();
    }
    void scrubTo(float x) {
        if (!player_ || barRect_.w <= 0) return;
        scrubT_ = std::clamp((x - barRect_.x) / barRect_.w, 0.f, 1.f) * player_->duration();   // (seeks on release)
        redraw();
    }

    std::vector<std::string> paths_;
    bool follow_ = false;
    int idx_ = 0;
    FileEntry cur_;
    std::vector<std::string> lines_;
    bool text_ = false;
    const syntax::Lang* lang_ = nullptr;
    std::vector<std::vector<syntax::Span>> spans_;
    // the text as laid out for a width: code by the monospaced grid (a line's bytes from..to), prose wrapped
    struct Row { int line = 0, from = 0, to = 0; std::string text; text::Font font = Regular; float size = 13, lh = 20, y = 0; Color color{}; };
    void layoutRows(float width, bool code, float cw);
    std::vector<Row> rows_;
    float rowsW_ = -1;
    std::shared_ptr<Probe> probe_;
    std::unique_ptr<media::Player> player_;
    bool playWanted_ = false, scrubbing_ = false;
    double scrubT_ = 0;
    gfx::Texture frameTex_;
    std::vector<unsigned char> frame_;
    Rect barRect_;
    float lastMx_ = -1, lastMy_ = -1;
    double movedAt_ = 0;
    std::shared_ptr<Render> render_;
    bool renderShown_ = false;
    std::string opener_, in_;
    float scroll_ = 0, maxScroll_ = 0;
};

void QuickLook::build(ui::Node& root, bool focused) {
    auto& L = layout();
    auto& R = r();
    const Rect W = window();
    // no title bar. The content fills the window; the window lights, the name
    // and "Open with" float over it. Behind text and icons the window is glass (the compositor blurs
    // the desktop behind it), else a dark panel.
    bool see = seeThrough();
    root.onPaint([&R, see](const Rect& f) {
        if (see) {
            R.erase(f, kWinR);
            R.rect(f, kWinR, isDark() ? Color{0.105f, 0.105f, 0.115f, 0.62f} : Color{0.97f, 0.97f, 0.975f, 0.7f});
        } else {
            R.rect(f, kWinR, isDark() ? Color::rgb(30, 30, 31) : Color::rgb(246, 246, 247));
        }
    });

    // ---- the preview, the whole window
    std::string pic;
    if (isPicture(cur_)) pic = cur_.path;
    else if (render_ && render_->done && !render_->png.empty()) pic = render_->png;
    bool waiting = render_ && !render_->done;
    bool music = probe_ && (isAudio(cur_) || (probe_->done && probe_->info.ok && !probe_->info.video));
    bool movie = !music && player_ && player_->info().video;
    bool overPicture = (!pic.empty() && !isPdf(cur_)) || movie;
    // pictures, movies and the generic view move the window when dragged (there's no title bar to hold)
    ui::Node& area = L.box().grow().shrink(1).h(1).clip().hit(text_ ? "body" : "title");
    if (music) {
        if (!probe_->done) {
            area.center();
            area.add(L.label(tr("Loading…"), Regular, 13, fg(0.45f)));
        } else if (!probe_->info.ok) {
            buildGeneric(area);
        } else {
            buildMusic(area);
        }
    } else if (movie) {
        buildVideo(root, area, W);
    } else if (!pic.empty()) {
        bool video = isVideo(cur_), pdf = isPdf(cur_);
        area.onPaint([this, &R, pic, video, pdf](const Rect& f) {
            float sc = R.scale();
            Rect box = pdf ? Rect{f.x + 24, f.y + kTitleH + 6, f.w - 48, f.h - kTitleH - 24} : f;
            gfx::Texture tx = R.loadImageAsync(pic, (int)(box.w * sc), (int)(box.h * sc), true);
            if (!tx) {
                symbol({f.cx() - 12, f.cy() - 12, 24, 24}, "photo", fg(0.25f), 113);
                return;
            }
            float k = std::min(box.w / tx.w, box.h / tx.h);
            if (!pdf) k = std::min(k, 2.f / sc);   // small pictures aren't blown up past 2x
            Rect d{box.cx() - tx.w * k / 2, box.cy() - tx.h * k / 2, tx.w * k, tx.h * k};
            if (pdf) {
                R.shadow(d.offset(0, 2), 2, 10, Color::black(0.5f));
                R.rect(d, 0, Color::white());
                R.image(d, tx.id, 0);
            } else {
                // edge to edge: the window's rounded corners; letterboxed: a card
                bool edge = d.x <= f.x + 1.5f || d.y <= f.y + 1.5f;
                R.image(d, tx.id, edge ? kWinR : 8);
            }
            if (video) {   // a play badge on the frame
                Rect p{d.cx() - 32, d.cy() - 32, 64, 64};
                R.rect(p, 32, Color::black(0.45f));
                symbol(p.inset(20, 19), "play.fill", Color::white(0.95f), 0);
            }
        });
    } else if (text_) {
        buildText(area, W);
    } else if (waiting) {
        area.center();
        area.add(L.label(isPdf(cur_) ? tr("Rendering the document…") : tr("Loading the movie…"), Regular, 13, fg(0.45f)));
    } else {
        buildGeneric(area);
    }
    root.add(area);
    if (movie) {   // the player's controls along the bottom, while the pointer moves or it is paused
        bool show = !player_->playing() || now() - movedAt_ < 2.5f || scrubbing_;
        if (show) {
            float cw = std::min(W.w - 28, 560.f);
            ui::Node& c = mediaControls(true, cw);
            c.absolute((W.w - cw) / 2, W.h - 58);
            root.add(c);
        }
    }

    // ---- the controls, floating over the content
    float sideW = 84;
    std::string openLabel = cur_.dir ? tr("Open in Files") : opener_.empty() ? "" : trf("Open with %1", opener_);
    float ow = openLabel.empty() ? 0 : ts().measure(Medium, 12, openLabel) + 26;
    float side = std::max(sideW, openLabel.empty() ? 0.f : ow + 12);
    ui::Node& top = L.box().absolute(0, 0).size(W.w, kTitleH + 6).row().align(YGAlignCenter)
                        .padEdge(YGEdgeLeft, side).padEdge(YGEdgeRight, 8).hit("title");
    bool scrolled = scroll_ > 0;
    top.onPaint([&R, overPicture, scrolled, see](const Rect& f) {
        if (overPicture) {
            // a soft shade so the name and the lights read over any picture
            R.rectGradient({f.x, f.y, f.w, f.h + 22}, kWinR, Color::black(0.42f), Color::black(0));
        } else if (scrolled) {
            // text scrolls away under the controls
            Color c = isDark() ? (see ? Color{0.105f, 0.105f, 0.115f, 0.9f} : Color::rgb(30, 30, 31))
                               : (see ? Color{0.97f, 0.97f, 0.975f, 0.92f} : Color::rgb(246, 246, 247));
            Color c0 = c;
            c0.a = 0;
            R.rectGradient({f.x, f.y, f.w, f.h + 14}, kWinR, c, c0);
        }
        R.captureBackdrop();   // the glass button refracts what is under it
    });
    std::string title = ts().ellipsize(Semibold, 13, placeName(cur_.path), std::max(60.f, W.w - 2 * side - 16));
    ui::Node& t = L.label(title, Semibold, 13, overPicture ? Color::white(focused ? 0.95f : 0.55f) : focused ? kInk : kInk2, 1).grow().shrink(1);
    top.add(t);
    if (!openLabel.empty()) {
        bool hot = hover() == "open";
        ui::Node& b = L.box().h(28).w(ow).center().hit("open");
        bool clear = overPicture || isDark();   // over a picture: a dark lens, white text
        b.onPaint([&R, hot, clear](const Rect& f) {
            if (!clear) { capsule(R, f, hot); return; }
            bool st = R.seeThrough();
            R.setSeeThrough(false);   // a lens over the picture, not a window onto the desktop
            gfx::GlassStyle g = liquidGlass();
            g.tint = Color::black();
            g.tintAmount = hot ? 0.16f : 0.26f;
            g.frost = 0.6f;
            g.refract = 0.5f;
            g.chroma = 0.6f;
            R.glass(f, f.h / 2, g);
            R.setSeeThrough(st);
        });
        b.add(L.label(openLabel, Medium, 12, clear ? Color::white(0.95f) : kInk));
        top.add(b);
    } else {
        top.padEdge(YGEdgeRight, side);
    }
    root.add(top);
}

// Anything Quick Look can't show: its icon, big, and what it is.
void QuickLook::buildGeneric(ui::Node& area) {
    auto& L = layout();
    area.row().align(YGAlignCenter).justify(YGJustifyCenter).pad(36, 24).padEdge(YGEdgeTop, kTitleH).gap(26);
    ui::Node& ic = L.box().size(160, 160);
    ic.onPaint([this](const Rect& f) { drawIcon(cur_, f, true, false); });
    area.add(ic);
    ui::Node& col = L.box().column().shrink(1).gap(6);
    col.add(L.label(ts().ellipsize(Semibold, 22, placeName(cur_.path), 320), Semibold, 22, kInk).h(28));
    std::string kind = files::kindName(cur_.type);
    if (cur_.dir) {
        std::error_code ec;
        size_t n = 0;
        for (auto it = std::filesystem::directory_iterator(cur_.path, ec); !ec && it != std::filesystem::directory_iterator(); it.increment(ec)) n++;
        kind += " – " + trn("%1 item", "%1 items", (long long)n);
    } else {
        kind += " – " + humanBytes(cur_.size);
    }
    col.add(L.label(kind, Regular, 13, fg(0.62f)).h(18));
    col.add(L.label(trf("Last modified %1", dateOf(cur_.mtime)), Regular, 13, fg(0.62f)).h(18));
    area.add(col);
}

// ---- text: source code on the monospaced grid with line numbers and colours; prose wrapped as text
void QuickLook::layoutRows(float width, bool code, float cw) {
    rows_.clear();
    rowsW_ = width;
    float y = 0;
    if (code) {
        int cols = std::max(10, (int)(width / std::max(1.f, cw)));
        for (size_t li = 0; li < lines_.size(); li++) {
            const std::string& s = lines_[li];
            size_t i = 0;
            do {   // as many cells as fit, a whole character at a time
                size_t start = i;
                int n = 0;
                while (i < s.size()) {
                    unsigned char c = (unsigned char)s[i];
                    size_t len = c < 0x80 ? 1 : c < 0xE0 ? 2 : c < 0xF0 ? 3 : 4;
                    int w = cells(s, i, i + len);
                    if (n + w > cols && n > 0) break;
                    n += w;
                    i += len;
                }
                Row r;
                r.line = (int)li;
                r.from = (int)start;
                r.to = (int)std::min(i, s.size());
                r.lh = 17;
                r.y = y;
                y += r.lh;
                rows_.push_back(r);
            } while (i < s.size());
        }
        return;
    }
    // prose; Markdown's headings, lists and code blocks set apart
    bool md = lang_ != nullptr, fence = false;
    for (size_t li = 0; li < lines_.size(); li++) {
        std::string s = lines_[li];
        text::Font f = Regular;
        float size = 13, lh = 20, before = 0;
        Color c = fg(0.86f);
        if (md) {
            if (s.rfind("```", 0) == 0 || s.rfind("~~~", 0) == 0) {
                fence = !fence;
                y += 6;
                continue;
            }
            if (fence) {
                f = Mono;
                size = 12;
                lh = 17;
                c = fg(0.75f);
            } else if (s.rfind("# ", 0) == 0) {
                s = s.substr(2), f = Semibold, size = 22, lh = 30, before = 8;
            } else if (s.rfind("## ", 0) == 0) {
                s = s.substr(3), f = Semibold, size = 18, lh = 26, before = 6;
            } else if (s.rfind("### ", 0) == 0 || s.rfind("#### ", 0) == 0) {
                s = s.substr(s.find(' ') + 1), f = Semibold, size = 15, lh = 22, before = 4;
            } else {
                size_t k = s.find_first_not_of(' ');
                if (k != std::string::npos && k + 1 < s.size() && (s[k] == '-' || s[k] == '*' || s[k] == '+') && s[k + 1] == ' ')
                    s = s.substr(0, k) + "•  " + s.substr(k + 2);   // a list item
                else if (k != std::string::npos && s[k] == '>')
                    c = fg(0.55f);   // a quote
            }
            if (!fence) {   // **bold**, `code`, [links](url) and the like: their marks left out
                std::string o;
                for (size_t i = 0; i < s.size(); i++) {
                    if (s[i] == ']' && i + 1 < s.size() && s[i + 1] == '(') {   // [text](url): the text
                        size_t e = s.find(')', i + 2);
                        if (e != std::string::npos) {
                            size_t open = o.rfind('[');
                            if (open != std::string::npos) o.erase(open, 1);
                            i = e;
                            continue;
                        }
                    }
                    if (s[i] == '`' || (s[i] == '*' && i + 1 < s.size() && s[i + 1] == '*')) {
                        if (s[i] == '*') i++;
                        continue;
                    }
                    o += s[i];
                }
                s = o;
            }
        }
        y += before;
        std::vector<std::string> parts = f == Mono ? std::vector<std::string>{s} : wrapText(f, size, s, width);
        if (parts.empty()) parts.push_back("");
        for (auto& p : parts) {
            Row r;
            r.line = (int)li;
            r.text = p;
            r.font = f;
            r.size = size;
            r.lh = lh;
            r.color = c;
            r.y = y;
            y += lh;
            rows_.push_back(r);
        }
    }
}

void QuickLook::buildText(ui::Node& area, const Rect& W) {
    auto& R = r();
    bool code = !syntax::prose(lang_);
    bool numbers = code && !syntax::monospaced(lang_);
    const float pad = 18, top = kTitleH + 8, fs = 12;
    float cw = ts().measure(Mono, fs, "M");
    int digits = (int)std::to_string(std::max<size_t>(1, lines_.size())).size();
    float gutter = numbers ? std::max(2, digits) * cw + 16 : 0;
    float width = W.w - 2 * pad - gutter - 10;
    if (rowsW_ != width) layoutRows(width, code, cw);
    float total = rows_.empty() ? 0 : rows_.back().y + rows_.back().lh;
    if (lines_.empty()) {
        area.add(layout().label(tr("(empty document)"), Regular, 13, fg(0.35f)).margin(YGEdgeTop, top).margin(YGEdgeLeft, pad));
        return;
    }
    area.onPaint([this, &R, code, numbers, pad, top, fs, cw, gutter, total](const Rect& f) {
        maxScroll_ = std::max(0.f, total + top + 18 - f.h);
        scroll_ = std::clamp(scroll_, 0.f, maxScroll_);
        float y0 = f.y + top - scroll_;
        // the first row in view
        auto it = std::upper_bound(rows_.begin(), rows_.end(), f.y - y0, [](float v, const Row& r) { return v < r.y + r.lh; });
        float x0 = f.x + pad + gutter;
        R.pushClip(f);   // (clip() holds in the children, not this node's own drawing)
        if (numbers)   // the gutter's rule
            R.rect({x0 - 9, f.y + top - 6, 1, f.h - top}, 0, fg(0.08f));
        for (; it != rows_.end(); ++it) {
            const Row& row = *it;
            float y = y0 + row.y;
            if (y > f.bottom()) break;
            if (!code) {
                ts().drawIn(R, row.font, row.size, {f.x + pad, y, f.w - 2 * pad, row.lh}, row.text, row.color, 0);
                continue;
            }
            const std::string& s = lines_[row.line];
            if (numbers && row.from == 0)
                ts().drawIn(R, Mono, fs - 1, {f.x + pad, y, gutter - 18, row.lh}, std::to_string(row.line + 1), fg(0.3f), 2);
            if (row.line >= (int)spans_.size()) continue;
            for (const auto& sp : spans_[row.line]) {
                int a = std::max(sp.from, row.from), b = std::min(sp.to, row.to);
                if (b <= a) continue;
                float x = x0 + cells(s, row.from, a) * cw;
                ts().drawIn(R, Mono, fs, {x, y, (cells(s, a, b) + 1) * cw, row.lh}, std::string_view(s).substr(a, b - a),
                            codeColor(sp.kind), 0);
            }
        }
        R.popClip();
    });
}

// ---- music: the cover, the title, artist and album, and the player
void QuickLook::buildMusic(ui::Node& area) {
    auto& L = layout();
    auto& R = r();
    const Rect W = window();
    const media::Info& in = probe_->info;
    area.row().align(YGAlignCenter).justify(YGJustifyCenter).pad(28, 22).padEdge(YGEdgeTop, kTitleH).gap(26);
    float side = std::clamp(W.h - kTitleH - 60, 120.f, 220.f);
    ui::Node& art = L.box().size(side, side).shrink(0);
    std::string cover = probe_->cover;
    art.onPaint([this, &R, cover](const Rect& f) {
        if (!cover.empty()) {
            float sc = R.scale();
            if (gfx::Texture t = R.loadImageAsync(cover, (int)(f.w * sc), (int)(f.h * sc), true)) {
                float k = std::min(f.w / t.w, f.h / t.h);
                Rect d{f.cx() - t.w * k / 2, f.cy() - t.h * k / 2, t.w * k, t.h * k};
                R.shadow(d.offset(0, 4), 10, 18, Color::black(0.35f));
                R.image(d, t.id, 10);
                return;
            }
        }
        drawIcon(cur_, f, true, false);
    });
    area.add(art);
    float colW = std::clamp(W.w - side - 56 - 26, 160.f, 380.f);
    ui::Node& col = L.box().column().w(colW).shrink(1).gap(4);
    std::string title = in.title.empty() ? placeName(cur_.path) : in.title;
    col.add(L.label(ts().ellipsize(Semibold, 20, title, colW), Semibold, 20, kInk).h(26));
    if (!in.artist.empty()) col.add(L.label(ts().ellipsize(Regular, 14, in.artist, colW), Regular, 14, fg(0.7f)).h(19));
    if (!in.album.empty()) col.add(L.label(ts().ellipsize(Regular, 13, in.album, colW), Regular, 13, fg(0.5f)).h(18));
    col.add(L.box().h(10));
    if (player_) {
        col.add(mediaControls(false, colW));
        if (player_->silent()) col.add(L.label(tr("No sound output"), Regular, 11, fg(0.45f)).h(16).margin(YGEdgeLeft, 4));
    }
    area.add(col);
}

// ---- a movie: its frames, letterboxed in the window
void QuickLook::buildVideo(ui::Node&, ui::Node& area, const Rect&) {
    auto& R = r();
    area.hit("media:video");
    std::string poster = render_ && render_->done ? render_->png : "";
    area.onPaint([this, &R, poster](const Rect& f) {
        R.rect(f, kWinR, Color::black());
        int w = 0, h = 0;
        if (player_->frame(frame_, w, h)) R.streamPixels(frameTex_, w, h, frame_.data());
        gfx::Texture t = frameTex_;
        if (!t && !poster.empty()) t = R.loadImageAsync(poster, (int)(f.w * R.scale()), (int)(f.h * R.scale()), true);
        if (t) {
            float k = std::min(f.w / t.w, f.h / t.h);
            Rect d{f.cx() - t.w * k / 2, f.cy() - t.h * k / 2, t.w * k, t.h * k};
            bool edge = d.x <= f.x + 1.5f || d.y <= f.y + 1.5f;
            R.image(d, t.id, edge ? kWinR : 0);
        }
        if (player_->waiting()) sphere::spinner(R, {f.cx() - 14, f.cy() - 14, 28, 28}, Color::white(0.85f), now());
    });
}

// play / pause, the time, the bar to scrub, the time left. Over a movie: a dark lens with white on it
ui::Node& QuickLook::mediaControls(bool overVideo, float width) {
    auto& L = layout();
    auto& R = r();
    ui::Node& row = L.box().row().size(width, overVideo ? 44 : 34).align(YGAlignCenter).gap(10).pad(overVideo ? 10 : 0, 0);
    if (overVideo)
        row.onPaint([&R](const Rect& f) {
            bool st = R.seeThrough();
            R.setSeeThrough(false);
            gfx::GlassStyle g = liquidGlass();
            g.tint = Color::black();
            g.tintAmount = 0.34f;
            g.frost = 0.7f;
            g.refract = 0.4f;
            R.glass(f, f.h / 2, g);
            R.setSeeThrough(st);
        });
    Color ink = overVideo ? Color::white(0.95f) : kInk;
    Color dim = overVideo ? Color::white(0.7f) : fg(0.55f);
    bool playing = player_->playing();
    bool hotPlay = hover() == "media:play";
    ui::Node& pb = L.box().size(30, 30).shrink(0).hit("media:play");
    pb.onPaint([this, &R, playing, hotPlay, overVideo, ink](const Rect& f) {
        if (!overVideo) R.rect(f, f.h / 2, hotPlay ? Color{kAccent.r, kAccent.g, kAccent.b, 0.85f} : kAccent);
        else if (hotPlay) R.rect(f, f.h / 2, Color::white(0.14f));
        Color c = overVideo ? ink : Color::white();
        if (playing) symbol(f.inset(9.5f, 9), "pause.fill", c, 0);
        else symbol(Rect{f.x + 10.5f, f.y + 9, 11, 12}, "play.fill", c, 0);
    });
    row.add(pb);
    double dur = player_->duration();
    double pos = scrubbing_ ? scrubT_ : player_->position();
    row.add(L.label(media::clock(pos), Regular, 11, dim, 2).w(dur >= 3600 ? 52 : 38).shrink(0));
    ui::Node& bar = L.box().grow().shrink(1).h(22).hit("media:bar");
    bool hotBar = hover() == "media:bar" || scrubbing_;
    float frac = dur > 0 ? (float)std::clamp(pos / dur, 0.0, 1.0) : 0.f;
    bar.onPaint([this, &R, frac, hotBar, overVideo](const Rect& f) {
        barRect_ = f;
        Rect track{f.x, f.cy() - 2, f.w, 4};
        R.rect(track, 2, overVideo ? Color::white(0.28f) : fg(0.14f));
        R.rect({track.x, track.y, std::max(4.f, track.w * frac), track.h}, 2, overVideo ? Color::white(0.92f) : kAccent);
        if (hotBar) {
            float x = track.x + track.w * frac;
            R.rect({x - 6, f.cy() - 6, 12, 12}, 6, Color::white());
            R.rectBorder({x - 6, f.cy() - 6, 12, 12}, 6, Color::black(0), 0.5f, Color::black(0.25f));
        }
    });
    row.add(bar);
    row.add(L.label(dur > 0 ? "-" + media::clock(std::max(0.0, dur - pos)) : "--:--", Regular, 11, dim).w(dur >= 3600 ? 56 : 42).shrink(0));
    return row;
}

// window size for the first item: pictures get their own shape
void sizeFor(const std::string& path, int& w, int& h) {
    FileEntry e = entryFor(path);
    w = 560;
    h = 340;
    if (isAudio(e)) {
        w = 640;
        h = 300;
    } else if (showsAsText(e)) {
        w = 760;
        h = 640;
    } else if (isPdf(e)) {
        w = 640;
        h = 820;
    } else if (isVideo(e)) {
        w = 960;
        h = 540;
    } else if (isPicture(e)) {
        int iw = 0, ih = 0;
        if (gdk_pixbuf_get_file_info(path.c_str(), &iw, &ih) && iw > 0 && ih > 0) {
            float k = std::min({1100.f / iw, 760.f / ih, 2.f});
            w = std::max(360, (int)(iw * k));
            h = std::max(240, (int)(ih * k));
        }
    }
}

} // namespace

int runQuickLook(int argc, char** argv) {
    std::vector<std::string> paths;
    std::vector<char*> rest = {argv[0]};
    bool follow = false;
    for (int i = 2; i < argc; i++) {
        if (!strcmp(argv[i], "--follow")) follow = true;
        else if (argv[i][0] == '-' && argv[i][1] == '-') {
            rest.push_back(argv[i]);   // --scale, --screenshot...: App's own options
            if (i + 1 < argc && strcmp(argv[i], "--no-icons") && strcmp(argv[i], "--bare")) rest.push_back(argv[++i]);
        } else paths.push_back(argv[i]);
    }
    if (paths.empty()) {
        fprintf(stderr, "usage: velocity-files --quicklook [--follow] PATH...\n");
        return 1;
    }
    int w, h;
    sizeFor(paths[0], w, h);
    QuickLook ql(paths, follow, w, h);
    return ql.run((int)rest.size(), rest.data());
}

} // namespace finder
