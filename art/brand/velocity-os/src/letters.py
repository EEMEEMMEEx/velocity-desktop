"""Custom geometric capitals for the Velocity OS wordmark. Cap height H = 100, y down.
Each glyph function returns (shape, advance_width)."""
import math
from geom import poly, rect, ring, sector, translate

H = 100.0


def _v_arms(W, h, w, c, y0=0.0):
    """V-like arms: top at y0, meeting at bottom (y0+h) with flat bottom of half-width c."""
    cx = W / 2
    d = math.hypot(cx - c, h)
    a = w * d / h  # horizontal stroke width that gives perpendicular thickness w
    yi = y0 + h * (cx - a) / (cx - c)
    return poly([(0, y0), (a, y0), (cx, yi), (W - a, y0), (W, y0), (cx + c, y0 + h), (cx - c, y0 + h)])


def V(w):
    W = 86 + w * 0.6
    return [_v_arms(W, H, w * 1.04, w * 0.62)], W


def E(w):
    hb = w * 0.9; W = 54 + w * 0.5
    return [rect(0, 0, w, H), rect(0, 0, W, hb), rect(0, (H - hb) / 2, W - 5, (H + hb) / 2),
            rect(0, H - hb, W, H)], W


def L(w):
    hb = w * 0.9; W = 50 + w * 0.5
    return [rect(0, 0, w, H), rect(0, H - hb, W, H)], W


def O(w):
    R = H / 2 + 1.6
    return ring(R, H / 2, R, R - w * 1.06), 2 * R


def C(w):
    R = H / 2 + 1.6; cut = 42
    s = sector(R, H / 2, R, R - w * 1.06, cut, 360 - cut)
    return [s], R + R * math.cos(math.radians(cut)) + 1


def I(w):
    return [rect(0, 0, w, H)], w


def T(w):
    hb = w * 0.9; W = 60 + w * 0.6
    return [rect(0, 0, W, hb), rect((W - w) / 2, 0, (W + w) / 2, H)], W


def Y(w):
    W = 80 + w * 0.6; cx = W / 2; ym = H * 0.56
    arms = _v_arms(W, ym, w * 1.04, w / 2)
    return [arms, rect(cx - w / 2, ym - w, cx + w / 2, H)], W


def S(w):
    w = w * 1.04
    Ro = (H + w) / 4
    Ri = Ro - w
    cx = Ro
    top = sector(cx, Ro, Ro, Ri, 28, 270)
    bot = sector(cx, H - Ro, Ro, Ri, -152, 90)
    return [top, bot], 2 * Ro


GLYPHS = dict(V=V, E=E, L=L, O=O, C=C, I=I, T=T, Y=Y, S=S)
# optical side bearings (left, right) in units, per glyph
SIDE = dict(V=(-3, -3), E=(0, 0), L=(0, -4), O=(0, 0), C=(0, -2), I=(0, 0), T=(-2, -2), Y=(-3, -3), S=(0, 0))


def word(text, w, track):
    shape = []
    x = 0.0
    for i, ch in enumerate(text):
        g, adv = GLYPHS[ch](w)
        l, r = SIDE[ch]
        if i > 0:
            x += l
        shape += translate(g, x, 0)
        x += adv + r + track
    return shape, x - track
