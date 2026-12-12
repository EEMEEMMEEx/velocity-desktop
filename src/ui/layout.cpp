#include "ui/layout.h"
#include "sphere/motion.h"
#include <algorithm>
#include <cmath>

namespace ui {

Node& Node::add(Node& child) {
    YGNodeInsertChild(yg, child.yg, YGNodeGetChildCount(yg));
    kids.push_back(&child);
    return *this;
}

Node& Layout::box() {
    nodes_.emplace_back();
    Node& n = nodes_.back();
    n.yg = YGNodeNew();
    n.owner = this;
    YGNodeSetContext(n.yg, &n);
    return n;
}

static YGSize measureLabel(YGNodeConstRef yn, float w, YGMeasureMode wm, float h, YGMeasureMode hm) {
    Node* n = static_cast<Node*>(YGNodeGetContext(yn));
    text::TextSystem& ts = n->owner->text();
    float tw = std::ceil(ts.measure(n->font, n->fontSize, n->label));
    float th = std::ceil(ts.lineHeight(n->font, n->fontSize));
    if (wm == YGMeasureModeExactly) tw = w;
    else if (wm == YGMeasureModeAtMost) tw = std::min(tw, w);
    if (hm == YGMeasureModeExactly) th = h;
    else if (hm == YGMeasureModeAtMost) th = std::min(th, h);
    return {tw, th};
}

Node& Layout::label(std::string s, text::Font f, float size, Color c, int alignText) {
    Node& n = box();
    n.isLabel = true;
    n.label = std::move(s);
    n.font = f;
    n.fontSize = size;
    n.color = c;
    n.alignText = alignText;
    YGNodeSetMeasureFunc(n.yg, measureLabel);
    return n;
}

void Layout::compute(Node& root, float availW, float availH, float originX, float originY) {
    YGNodeCalculateLayout(root.yg, availW, availH, YGDirectionLTR);
    place(root, originX, originY);
    frame_++;
    moved_.clear();
    born_.clear();
    root.isAnchor = true;
    root.animFull.clear();
    track(root, "", root.frame, frame_ > 1);
    animateKeyed(availW, availH);
}

// A short slide: in from the left as it fades in, out to the left as it fades away; the
// rows around it make room or close up meanwhile.
static constexpr float kGlide = 0.24f, kSlideIn = 0.24f, kSlideOut = 0.2f, kSlide = 24.f;

void Layout::track(Node& n, const std::string& anchor, const Rect& af, bool anchorWasShown) {
    std::string a = anchor;
    Rect f = af;
    bool shown = anchorWasShown;
    n.animAlpha = 1;
    n.animDx = n.animDy = 0;
    if (!n.animKey.empty()) {
        std::string full = anchor + "/" + n.animKey;
        float rx = n.frame.x - af.x, ry = n.frame.y - af.y;
        auto it = tracks_.find(full);
        bool was = it != tracks_.end() && it->second.seen + 1 == frame_;
        Track& t = tracks_[full];
        if (!was) {
            t = Track{};
            t.anchor = anchor;
            if (anchorWasShown && (n.animHow & Node::Appear)) {
                t.appear0 = sphere::motion::now();
                born_[anchor]++;
            }
        } else if ((n.animHow & Node::Move) && (std::fabs(t.rx - rx) > 0.5f || std::fabs(t.ry - ry) > 0.5f)) {
            moved_.push_back({&n, &t, t.rx - rx, t.ry - ry});
        }
        t.rx = rx;
        t.ry = ry;
        t.seen = frame_;
        t.node = &n;
        t.how = n.animHow;
        n.isAnchor = true;
        n.animFull = full;
        a = full;
        f = n.frame;
        shown = was;
    }
    for (Node* k : n.kids) track(*k, a, f, shown);
}

// a copy of what `src` drew last frame, for a ghost
static Node* copyTree(const Node& src, std::deque<Node>& into) {
    into.push_back(src);
    Node& c = into.back();
    c.yg = nullptr;
    c.animKey.clear();
    c.isAnchor = false;
    c.animAlpha = 1;
    c.animDx = c.animDy = 0;
    c.noHits = true;
    c.kids.clear();
    for (Node* k : src.kids) c.kids.push_back(copyTree(*k, into));
    return &c;
}

void Layout::animateKeyed(float availW, float availH) {
    using namespace sphere::motion;
    double now = sphere::motion::now();
    bool resized = availW != lastW_ || availH != lastH_;
    lastW_ = availW;
    lastH_ = availH;
    // What left since the last frame: its anchor changed; if the anchor is still here,
    // it slides out (its nodes from the last frame are still alive in prev_).
    std::unordered_map<std::string, int> gone;
    std::vector<std::pair<std::string, Track>> left;
    for (auto it = tracks_.begin(); it != tracks_.end();) {
        if (it->second.seen != frame_) {
            gone[it->second.anchor]++;
            left.emplace_back(it->first, std::move(it->second));
            it = tracks_.erase(it);
        } else {
            ++it;
        }
    }
    for (auto& [full, t] : left) {
        if (!(t.how & Node::Leave) || !t.node || resized || reduceMotion()) continue;
        bool anchorHere = t.anchor.empty() || (tracks_.count(t.anchor) && tracks_[t.anchor].seen == frame_);
        if (!anchorHere) continue;
        Ghost g;
        g.anchor = t.anchor;
        g.rx = t.rx;
        g.ry = t.ry;
        g.t0 = now;
        copyTree(*t.node, g.nodes);
        ghosts_.push_back(std::move(g));
    }
    // Only an addition or a removal moves the rest; re-sorting and scrolling do not.
    for (auto& m : moved_) {
        const std::string& a = m.t->anchor;
        if (resized || reduceMotion() || !(born_.count(a) || gone.count(a))) {
            m.t->move0 = -1;
            continue;
        }
        float cx = 0, cy = 0;   // from where it is drawn now (a slide may be under way)
        if (m.t->move0 >= 0) {
            float p = (float)((now - m.t->move0) / (kGlide * slow()));
            if (p < 1) {
                float k = 1 - ease(p);
                cx = m.t->fromX * k;
                cy = m.t->fromY * k;
            }
        }
        m.t->fromX = cx + m.dx;
        m.t->fromY = cy + m.dy;
        m.t->move0 = now;
    }
    animating_ = false;
    for (auto& [k, t] : tracks_) {
        if (t.move0 >= 0 && now - t.move0 >= kGlide * slow()) t.move0 = -1;
        if (t.appear0 >= 0 && now - t.appear0 >= kSlideIn * slow()) t.appear0 = -1;
        if (t.move0 >= 0 || t.appear0 >= 0) animating_ = true;
        Node& n = *t.node;
        if (t.appear0 >= 0) {
            float e = ease((float)((now - t.appear0) / (kSlideIn * slow())));
            n.animAlpha = e;
            n.animDx = -kSlide * (1 - e);
        }
        if (t.move0 >= 0) {
            float k = 1 - ease((float)((now - t.move0) / (kGlide * slow())));
            n.animDx += t.fromX * k;
            n.animDy += t.fromY * k;
        }
    }
    ghosts_.erase(std::remove_if(ghosts_.begin(), ghosts_.end(),
                                 [&](const Ghost& g) { return now - g.t0 >= kSlideOut * slow(); }),
                  ghosts_.end());
    if (!ghosts_.empty()) animating_ = true;
}

void Layout::paintGhosts(gfx::Renderer& r, Node& anchor) {
    if (ghosts_.empty()) return;
    double now = sphere::motion::now();
    for (Ghost& g : ghosts_) {
        if (g.anchor != anchor.animFull || g.nodes.empty()) continue;
        Node& root = g.nodes.front();
        float e = sphere::motion::ease((float)((now - g.t0) / (kSlideOut * sphere::motion::slow())));
        float dx = anchor.frame.x + g.rx - root.frame.x - kSlide * e;
        float dy = anchor.frame.y + g.ry - root.frame.y;
        float op = r.opacity();
        r.setOpacity(op * (1 - e));
        r.pushTransform(1, 0, 0, dx, dy);
        paint(r, root, nullptr);
        r.popTransform();
        r.setOpacity(op);
    }
}

void Layout::place(Node& n, float px, float py) {
    n.frame = {px + YGNodeLayoutGetLeft(n.yg), py + YGNodeLayoutGetTop(n.yg),
               YGNodeLayoutGetWidth(n.yg), YGNodeLayoutGetHeight(n.yg)};
    for (Node* k : n.kids) place(*k, n.frame.x, n.frame.y);
}

void Layout::paint(gfx::Renderer& r, Node& n, std::vector<Hit>* hits) {
    float a = n.alpha * n.animAlpha;
    if (a <= 0.003f) return;
    float dx = n.shiftX + n.animDx, dy = n.shiftY + n.animDy;
    bool xf = n.zoomBy != 1 || dx != 0 || dy != 0, faded = a < 0.999f;
    float op = r.opacity();
    if (faded) r.setOpacity(op * a);
    if (xf) r.pushTransform(n.zoomBy, n.frame.cx(), n.frame.cy(), dx, dy);
    if (n.noHits) inert_++;
    paintNode(r, n, hits);
    if (n.noHits) inert_--;
    if (xf) r.popTransform();
    if (faded) r.setOpacity(op);
}

void Layout::paintNode(gfx::Renderer& r, Node& n, std::vector<Hit>* hits) {
    if (n.paint) n.paint(n.frame);
    if (n.isLabel && !n.label.empty()) {
        std::string s = ts_.ellipsize(n.font, n.fontSize, n.label, n.frame.w + 0.5f);
        ts_.drawIn(r, n.font, n.fontSize, n.frame, s, n.color, n.alignText);
    }
    if (hits && !n.hitId.empty() && !inert_) {
        Rect m = r.mapRect(n.frame);
        Rect hr = hitClip_.empty() ? m : m.intersect(hitClip_.back());
        if (hr.w > 0 && hr.h > 0) hits->push_back({n.hitId, hr});
    }
    if (n.clipChildren) {
        r.pushClip(n.frame);
        Rect m = r.mapRect(n.frame);
        hitClip_.push_back(hitClip_.empty() ? m : m.intersect(hitClip_.back()));
    }
    for (Node* k : n.kids) paint(r, *k, hits);
    if (n.isAnchor) paintGhosts(r, n);
    if (n.clipChildren) {
        r.popClip();
        hitClip_.pop_back();
    }
    if (n.paintAfter) n.paintAfter(n.frame);
}

void Layout::reset() {
    for (auto it = nodes_.rbegin(); it != nodes_.rend(); ++it) {
        if (it->yg) YGNodeFree(it->yg);
        it->yg = nullptr;
    }
    prev_ = std::move(nodes_);   // kept a frame: a node that left is copied from here
    nodes_.clear();
}

} // namespace ui
