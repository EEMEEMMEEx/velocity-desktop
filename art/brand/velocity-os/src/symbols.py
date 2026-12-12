"""Four monochrome symbol concepts for Velocity OS on a 100 x 100 grid (y down)."""
import math
from geom import poly, rect, circle, sector, stadium, shear, clip, miter_polyline


def _dir(a_deg):
    a = math.radians(a_deg)
    return math.cos(a), -math.sin(a)


def gauge():
    """A: speedometer arc with the needle pushed past the ring toward 'fast'."""
    cx, cy = 50, 55
    Ro, Ri = 45, 31
    na = 42  # needle angle (deg, math)
    gap = 13
    shape = [sector(cx, cy, Ro, Ri, -45, na - gap), sector(cx, cy, Ro, Ri, na + gap, 225)]
    ux, uy = _dir(na)
    nx, ny = -uy, ux
    base, tipw, L = 6.0, 2.6, 52
    tip = (cx + ux * L, cy + uy * L)
    back = (cx - ux * 4, cy - uy * 4)
    shape.append(poly([(back[0] + nx * base, back[1] + ny * base), (tip[0] + nx * tipw, tip[1] + ny * tipw),
                       (tip[0] - nx * tipw, tip[1] - ny * tipw), (back[0] - nx * base, back[1] - ny * base)]))
    shape.append(circle(cx, cy, 11))
    return shape


def slipstream():
    """B: a solid sphere moving right, its trailing edge streaming into speed lines."""
    cx, cy, r = 63, 50, 31
    shape = [circle(cx, cy, r)]
    h, gap = 12, 7
    ys = [cy - (h + gap), cy, cy + (h + gap)]
    starts = [20, 5, 20]
    for y, x0 in zip(ys, starts):
        shape.append(stadium(x0, cx, y, h))
    return shape


def split_v():
    """C: forward-leaning V; the left stroke splits into racing streaks."""
    W, Hh = 84, 76
    top, bottom = 12, 12 + Hh
    cx = 50
    c = 7.5           # half-width of the flat foot
    w = 22            # perpendicular stroke thickness
    xl, xr = cx - W / 2, cx + W / 2
    dxl = (cx - c) - xl
    a = w * math.hypot(dxl, Hh) / Hh   # horizontal stroke width
    yi = top + Hh * (cx - (xl + a)) / dxl
    right = poly([(cx - c, bottom), (cx + c, bottom), (xr, top), (xr - a, top), (cx, yi)])
    shape = [right]
    n, g = 3, 3.2
    sw = (a - (n - 1) * g) / n
    stagger = [0.30, 0.15, 0.0]  # outer streaks start lower: a motion trail
    for i in range(n):
        x0 = xl + i * (sw + g); x1 = x0 + sw
        t0 = stagger[i]
        pts = [(x0 + dxl * t0, top + Hh * t0), (x1 + dxl * t0, top + Hh * t0),
               (x1 + dxl, bottom), (x0 + dxl, bottom)]
        # keep inside the V: left of the right arm's outer edge
        pts = clip(pts, (cx + c, bottom), (xr, top), (0, 50))
        shape.append(poly(pts))
    return shear(shape, 0.17, 50)


def rising_v():
    """D: a V whose right stroke keeps climbing into an arrowhead: acceleration."""
    w = 16
    left, vtx, tip = (11, 24), (40, 80), (88, 15)
    ux, uy = tip[0] - vtx[0], tip[1] - vtx[1]
    L = math.hypot(ux, uy); ux, uy = ux / L, uy / L
    nx, ny = -uy, ux
    head_len, head_w = 31, 21
    base = (tip[0] - ux * head_len, tip[1] - uy * head_len)
    stem_end = (base[0] + ux * 3, base[1] + uy * 3)
    body = miter_polyline([left, vtx, stem_end], w)
    foot = vtx[1] + w * 0.62
    body = clip(body, (0, foot), (100, foot), (50, 0))   # flat foot like the wordmark V
    head = [tip, (base[0] + nx * head_w, base[1] + ny * head_w), (base[0] - nx * head_w, base[1] - ny * head_w)]
    return [poly(body), poly(head)]


CONCEPTS = [
    ('a-gauge', 'A', 'Gauge', gauge),
    ('b-slipstream', 'B', 'Slipstream', slipstream),
    ('c-split-v', 'C', 'Split V', split_v),
    ('d-rising-v', 'D', 'Rising V', rising_v),
]
