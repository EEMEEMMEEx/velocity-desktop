#!/usr/bin/env python3
"""Velocity OS Symbols: the UI glyphs of Velocity Shell Desktop, drawn here as code (GPL-3.0, like the rest).

    tools/symbols/symbols.py [out-dir]        (default: data/symbols)

The style: soft, rounded and a little
heavy, solid shapes where they read better, and levels (Wi-Fi, battery) drawn as a dim full shape with
the bright part on top. Every symbol is designed on a 24-unit grid:
  * strokes: 2 units (1.8 x WEIGHT), round caps and joins; a few heavier marks go up to 2.7;
  * corners: rectangles get ROUND x their radius (up to a full pill);
  * ".fill" variants are solid, with cut-outs (knock-outs) where the outline variant has lines;
  * filled shapes get a 1.6-unit round stroke of their own, which softens every corner the same way;
  * a badge on a shape (bell.badge, folder.badge.plus...) is separated from it by a 1.5-unit gap;
  * "dim" parts (with g.dimmed()) are drawn at 30 % (the empty part of a level).
Each file is one mask: white draws, grey draws dimmer, black cuts, in order; the viewBox is the glyph's
tight bounds, so the shell fits the drawing, not an empty canvas, into the box it is given.
Names follow the ones the code asks for (wifi, speaker.wave.2.fill...), so the set drops in.
"""
import math
import os
import sys

SW = 1.8          # regular stroke (before WEIGHT)
WEIGHT = 1.12     # every stroke width is multiplied by this: a slightly heavier line
SOFT = 1.6        # the round stroke around filled shapes
ROUND = 1.3       # rectangle corner radii are multiplied by this
DIM = "#4d4d4d"   # mask grey for dim parts: ~30 %

ICONS = {}


def icon(name):
    def deco(fn):
        ICONS[name] = fn
        return fn
    return deco


class G:
    """One symbol: an ordered list of white (draw) and black (cut) shapes, and the points it covers."""

    def __init__(self):
        self.els = []
        self.pts = []   # (x, y, half-width) for the bounds
        self.ink = "white"

    class _Dim:
        def __init__(self, g):
            self.g = g

        def __enter__(self):
            self.g.ink = DIM

        def __exit__(self, *a):
            self.g.ink = "white"

    def dimmed(self):
        """with g.dimmed(): ... draws the empty part of a level at ~30 %."""
        return G._Dim(self)

    # -- the bounds
    def _cover(self, pts, w):
        for x, y in pts:
            self.pts.append((x, y, w / 2))

    def _style(self, fill, w, cut):
        c = "black" if cut else self.ink
        if fill:
            return f'fill="{c}" stroke="{c}" stroke-width="{w if w else SOFT}" stroke-linejoin="round" stroke-linecap="round"'
        return f'fill="none" stroke="{c}" stroke-width="{w * WEIGHT:.3g}" stroke-linejoin="round" stroke-linecap="round"'

    # -- primitives (cut=True: a knock-out; it doesn't grow the bounds)
    def line(self, *pts, w=SW, cut=False, close=False):
        d = "M" + " L".join(f"{x:g} {y:g}" for x, y in pts) + (" Z" if close else "")
        self.els.append(f'<path d="{d}" {self._style(False, w, cut)}/>')
        if not cut:
            self._cover(pts, w * WEIGHT)
        return self

    def poly(self, *pts, w=None, cut=False):
        d = "M" + " L".join(f"{x:g} {y:g}" for x, y in pts) + " Z"
        self.els.append(f'<path d="{d}" {self._style(True, w, cut)}/>')
        if not cut:
            self._cover(pts, w or SOFT)
        return self

    def rect(self, x, y, w, h, r=0, fill=False, sw=SW, cut=False):
        r = min(r * ROUND, w / 2, h / 2)
        if fill:
            # the soft stroke sits on the outline: inset by half of it, so the size is what was asked
            k = SOFT / 2
            x, y, w, h, r = x + k, y + k, w - 2 * k, h - 2 * k, max(0, r - k)
            self.els.append(f'<rect x="{x:g}" y="{y:g}" width="{w:g}" height="{h:g}" rx="{r:g}" {self._style(True, None, cut)}/>')
            if not cut:
                self._cover([(x, y), (x + w, y + h)], SOFT)
        else:
            self.els.append(f'<rect x="{x:g}" y="{y:g}" width="{w:g}" height="{h:g}" rx="{r:g}" {self._style(False, sw, cut)}/>')
            if not cut:
                self._cover([(x, y), (x + w, y + h)], sw * WEIGHT)
        return self

    def circle(self, cx, cy, r, fill=False, sw=SW, cut=False):
        if fill:
            self.els.append(f'<circle cx="{cx:g}" cy="{cy:g}" r="{r:g}" fill="{"black" if cut else self.ink}"/>')
            if not cut:
                self._cover([(cx - r, cy - r), (cx + r, cy + r)], 0)
        else:
            self.els.append(f'<circle cx="{cx:g}" cy="{cy:g}" r="{r:g}" {self._style(False, sw, cut)}/>')
            if not cut:
                self._cover([(cx - r, cy - r), (cx + r, cy + r)], sw * WEIGHT)
        return self

    def ellipse(self, cx, cy, rx, ry, fill=False, sw=SW, cut=False):
        st = f'fill="{"black" if cut else self.ink}"' if fill else self._style(False, sw, cut)
        self.els.append(f'<ellipse cx="{cx:g}" cy="{cy:g}" rx="{rx:g}" ry="{ry:g}" {st}/>')
        if not cut:
            self._cover([(cx - rx, cy - ry), (cx + rx, cy + ry)], 0 if fill else sw * WEIGHT)
        return self

    def arc(self, cx, cy, r, a0, a1, w=SW, cut=False):
        """An arc from angle a0 to a1 (degrees, clockwise from +x on screen: -90 is up)."""
        p0 = (cx + r * math.cos(math.radians(a0)), cy + r * math.sin(math.radians(a0)))
        p1 = (cx + r * math.cos(math.radians(a1)), cy + r * math.sin(math.radians(a1)))
        large = 1 if (a1 - a0) % 360 > 180 else 0
        d = f"M{p0[0]:.3f} {p0[1]:.3f} A{r:g} {r:g} 0 {large} 1 {p1[0]:.3f} {p1[1]:.3f}"
        self.els.append(f'<path d="{d}" {self._style(False, w, cut)}/>')
        if not cut:
            n = 24
            self._cover([(cx + r * math.cos(math.radians(a0 + (a1 - a0) * i / n)),
                          cy + r * math.sin(math.radians(a0 + (a1 - a0) * i / n))) for i in range(n + 1)], w * WEIGHT)
        return self

    def path(self, d, fill=False, w=SW, cut=False):
        """Absolute M / L / H / V / C / Q / Z only (sampled for the bounds)."""
        self.els.append(f'<path d="{d}" {self._style(fill, (w if not fill else None), cut)}/>')
        if not cut:
            self._cover(sample(d), SOFT if fill else w * WEIGHT)
        return self

    def svg(self, name):
        if not self.pts:
            raise ValueError(name + ": empty")
        x0 = min(x - h for x, y, h in self.pts)
        y0 = min(y - h for x, y, h in self.pts)
        x1 = max(x + h for x, y, h in self.pts)
        y1 = max(y + h for x, y, h in self.pts)
        x0, y0, x1, y1 = round(x0 - 0.25, 2), round(y0 - 0.25, 2), round(x1 + 0.25, 2), round(y1 + 0.25, 2)
        w, h = round(x1 - x0, 2), round(y1 - y0, 2)
        body = "\n    ".join(self.els)
        return (f'<svg xmlns="http://www.w3.org/2000/svg" viewBox="{x0:g} {y0:g} {w:g} {h:g}" width="{w:g}" height="{h:g}">\n'
                f'  <!-- Velocity OS Symbols: {name} (GPL-3.0-or-later; tools/symbols/symbols.py) -->\n'
                f'  <mask id="m" maskUnits="userSpaceOnUse" x="{x0 - 2:g}" y="{y0 - 2:g}" width="{w + 4:g}" height="{h + 4:g}">\n'
                f'    {body}\n'
                f'  </mask>\n'
                f'  <rect x="{x0 - 2:g}" y="{y0 - 2:g}" width="{w + 4:g}" height="{h + 4:g}" fill="currentColor" mask="url(#m)"/>\n'
                f'</svg>\n')


def sample(d):
    toks = d.replace(",", " ")
    out, i, cmd, cur, start = [], 0, None, (0.0, 0.0), (0.0, 0.0)
    parts = []
    num = ""
    for ch in toks:
        if ch.isalpha():
            if num.strip():
                parts.append(float(num)); num = ""
            parts.append(ch)
        elif ch in " \n\t":
            if num.strip():
                parts.append(float(num)); num = ""
        elif ch == "-" and num.strip() and num[-1] not in "eE":
            parts.append(float(num)); num = "-"
        else:
            num += ch
    if num.strip():
        parts.append(float(num))
    while i < len(parts):
        if isinstance(parts[i], str):
            cmd = parts[i]; i += 1
        if cmd in "ML":
            cur = (parts[i], parts[i + 1]); i += 2
            if cmd == "M":
                start = cur; cmd = "L"
            out.append(cur)
        elif cmd == "H":
            cur = (parts[i], cur[1]); i += 1; out.append(cur)
        elif cmd == "V":
            cur = (cur[0], parts[i]); i += 1; out.append(cur)
        elif cmd == "C":
            p1, p2, p3 = (parts[i], parts[i + 1]), (parts[i + 2], parts[i + 3]), (parts[i + 4], parts[i + 5]); i += 6
            for k in range(1, 13):
                t = k / 12
                a = (1 - t) ** 3; b = 3 * (1 - t) ** 2 * t; c = 3 * (1 - t) * t * t; e = t ** 3
                out.append((a * cur[0] + b * p1[0] + c * p2[0] + e * p3[0], a * cur[1] + b * p1[1] + c * p2[1] + e * p3[1]))
            cur = p3
        elif cmd == "Q":
            p1, p2 = (parts[i], parts[i + 1]), (parts[i + 2], parts[i + 3]); i += 4
            for k in range(1, 9):
                t = k / 8
                out.append(((1 - t) ** 2 * cur[0] + 2 * (1 - t) * t * p1[0] + t * t * p2[0],
                            (1 - t) ** 2 * cur[1] + 2 * (1 - t) * t * p1[1] + t * t * p2[1]))
            cur = p2
        elif cmd == "Z":
            cur = start
        else:
            raise ValueError("path command " + str(cmd))
    return out


# ================================================================== windows and interface


@icon("rectangle.3.group")
def _(g):
    g.rect(2, 3.6, 11.4, 16.8, 2.4)
    g.rect(15.4, 3.6, 6.6, 7.4, 2.2)
    g.rect(15.4, 13, 6.6, 7.4, 2.2)


@icon("rectangle.grid.1x2.gallery")
def _(g):   # gallery view: a big picture over a strip
    g.rect(3, 2.6, 18, 12, 2.4)
    for x in (3, 9.6, 16.2):
        g.rect(x, 17.2, 4.8, 4.4, 1.2)


@icon("app")
def _(g):
    g.rect(2.8, 2.8, 18.4, 18.4, 5.2)


@icon("rectangle.and.hand.point.up.left.fill")
def _(g):
    g.rect(1.6, 3, 19.2, 13, 2.6, fill=True)
    arrow = [(12.6, 8.6), (22, 17.4), (17.8, 17.7), (20.2, 22.1), (18.4, 22.9), (16.2, 18.6), (12.9, 21.6)]
    g.poly(*arrow, w=4.2, cut=True)
    g.poly(*arrow, w=1.4)


@icon("exclamationmark.bubble.fill")
def _(g):
    g.path("M5.4 3 H18.6 C20.4 3 21.6 4.2 21.6 6 V14.6 C21.6 16.4 20.4 17.6 18.6 17.6 H11.2 L6.4 21.4 "
           "C6 21.7 5.4 21.4 5.4 20.9 V17.6 C3.6 17.6 2.4 16.4 2.4 14.6 V6 C2.4 4.2 3.6 3 5.4 3 Z", fill=True)
    g.line((12, 6.4), (12, 11.2), w=2.2, cut=True)
    g.circle(12, 14.2, 1.3, fill=True, cut=True)


# ================================================================== people and privacy
def person(g, x=12, y=0, s=1.0, cut=False):
    g.circle(x, y + 7.2 * s, 4.2 * s, fill=True, cut=cut)
    g.path(f"M{x - 8 * s:g} {y + 21 * s:g} C{x - 8 * s:g} {y + 16.2 * s:g} {x - 4.4 * s:g} {y + 13.4 * s:g} {x:g} {y + 13.4 * s:g} "
           f"C{x + 4.4 * s:g} {y + 13.4 * s:g} {x + 8 * s:g} {y + 16.2 * s:g} {x + 8 * s:g} {y + 21 * s:g} Z", fill=True, cut=cut)


@icon("person.wave.2.fill")
def _(g):
    person(g, 9.6, 1, 0.86)
    g.arc(9.6, 8.6, 6.8, -38, 38, w=1.8)
    g.arc(9.6, 8.6, 10.6, -38, 38, w=1.8)


@icon("ear")
def _(g):
    g.path("M6.8 9.2 C6.8 5.6 9.3 2.8 12.8 2.8 C16.3 2.8 18.8 5.6 18.8 9.2 C18.8 12.4 16.6 13.4 15.6 15.2 "
           "C14.8 16.8 14.8 18.8 13.2 20.2 C11.9 21.4 9.6 21.2 8.6 19.6")
    g.path("M10 9.6 C10 7.8 11.2 6.4 12.8 6.4 C14.4 6.4 15.6 7.8 15.6 9.4 C15.6 10.8 14.4 11.4 13.4 12.2", w=1.6)


# ================================================================== everything else
@icon("tortoise.fill")
def _(g):
    g.path("M2.6 15 C2.6 10 6.2 6.6 10.8 6.6 C15.4 6.6 19 10 19 15 Z", fill=True)
    g.line((2.4, 12.4), (19.2, 12.4), w=1.2, cut=True)
    g.line((8.4, 7.4), (7.4, 12.4), w=1.2, cut=True)
    g.line((13.2, 7.4), (14.2, 12.4), w=1.2, cut=True)
    g.path("M18.2 13.4 C18.6 11.6 19.6 10.6 21 10.6 C22.4 10.6 23 11.8 22.6 13 C22.3 13.9 21.4 14.4 20.2 14.4 Z", fill=True)
    g.rect(4.4, 14.4, 3.4, 4.8, 1.5, fill=True)
    g.rect(13.6, 14.4, 3.4, 4.8, 1.5, fill=True)


@icon("hare.fill")
def _(g):
    g.ellipse(10, 15, 7.4, 5, fill=True)
    g.circle(17.4, 11, 3.8, fill=True)
    g.line((15.8, 8.4), (11.6, 3), w=2.8)
    g.line((18, 7.6), (16.6, 2.4), w=2.8)
    g.circle(2.8, 13.4, 1.9, fill=True)
    g.line((16.2, 17.6), (20.6, 19.4), w=2.6)
    g.line((5.4, 18.8), (10.2, 20.4), w=2.6)
    g.circle(18.6, 10.4, 0.85, fill=True, cut=True)


@icon("plus.forwardslash.minus")
def _(g):
    g.line((6.2, 2.8), (6.2, 10.6), w=2)
    g.line((2.3, 6.7), (10.1, 6.7), w=2)
    g.line((18.6, 3.2), (5.4, 20.8), w=2)
    g.line((13.8, 17.4), (21.6, 17.4), w=2)


def main():
    out = sys.argv[1] if len(sys.argv) > 1 else os.path.join(os.path.dirname(__file__), "..", "..", "data", "symbols")
    os.makedirs(out, exist_ok=True)
    # the ones system-mono v3 draws (tools/symbols/mono.py) are its, not ours
    sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
    from mono import MAP
    for name, fn in ICONS.items():
        if name in MAP:
            continue
        g = G()
        fn(g)
        with open(os.path.join(out, name + ".svg"), "w") as f:
            f.write(g.svg(name))
    print(f"{len([n for n in ICONS if n not in MAP])} symbols -> {os.path.normpath(out)} (the rest: tools/symbols/mono.py)")


if __name__ == "__main__":
    main()
