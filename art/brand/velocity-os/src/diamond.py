"""Velocity OS symbol from arizkami's sketch: a tiled diamond (window grid) resting in a V chevron.
Grid in diamond coords (a, b) in [0,1]^2: a runs left corner -> top corner, b runs left corner -> bottom corner.
Big tile: a >= t. Lower strip a < t is split into a long tile (b < 1 - s) and a small tile at the bottom point."""
import math
from geom import poly, rect, translate, scale


def _pt(cx, cy, R, a, b):
    L = (cx - R, cy); T = (cx, cy - R); B = (cx, cy + R)
    return (L[0] + a * (T[0] - L[0]) + b * (B[0] - L[0]), L[1] + a * (T[1] - L[1]) + b * (B[1] - L[1]))


def _tile(cx, cy, R, a0, a1, b0, b1):
    return poly([_pt(cx, cy, R, a0, b0), _pt(cx, cy, R, a1, b0), _pt(cx, cy, R, a1, b1), _pt(cx, cy, R, a0, b1)])


def grid(cx, cy, R, t=0.36, s=0.36, gap=4.0, small=False):
    if small:
        return [_tile(cx, cy, R, 0, 1, 0, 1)]
    g = gap / (R * math.sqrt(2))  # screen gap -> diamond units
    return [
        _tile(cx, cy, R, t + g / 2, 1, 0, 1),            # big tile (top / right)
        _tile(cx, cy, R, 0, t - g / 2, 0, 1 - s - g / 2),  # long tile (left)
        _tile(cx, cy, R, 0, t - g / 2, 1 - s + g / 2, 1),  # small tile (bottom point)
    ]


def chevron(cx, cy, R, d, w, y_end):
    """V band parallel to the diamond's lower edges, d away from them, w thick, arms cut level at y_end."""
    k = math.sqrt(2)
    vi = (cx, cy + R + d * k)
    vo = (cx, cy + R + (d + w) * k)
    at = lambda v, side: (v[0] + side * (v[1] - y_end), y_end)
    return [poly([at(vo, -1), at(vi, -1), vi, at(vi, 1), at(vo, 1), vo])]


def classic(small=False):
    """1: the sketch, cleaned up: even gutters, chevron arms end level with the side corners."""
    cx, cy, R = 50, 40, 36
    return grid(cx, cy, R, gap=4.2, small=small), chevron(cx, cy, R, d=6.5 if small else 5.0, w=10.5, y_end=cy + 1)


def unified(small=False):
    """2: one diamond silhouette. The window sits in its top corner; the rest is the V, split off by one gutter.
    Every gutter has the same width, and the V arm is exactly as thick as the long tile."""
    cx, cy, R = 50, 50, 50
    S = R * math.sqrt(2)                 # side length of the diamond
    k = 0.70                             # window side / diamond side
    gap = 7.5 if small else 5.4
    g = gap / S
    win_R = R * k
    wcx, wcy = cx, (cy - R) + win_R      # window shares the top corner
    t = ((1 - k) * S - gap / 2) / (k * S)  # long tile as thick as the V arm
    grid_shapes = grid(wcx, wcy, win_R, t=t, s=t, gap=gap, small=small)
    P = lambda a, b: _pt(cx, cy, R, a, b)
    a1, b1 = 1 - k - g, k + g
    v = [poly([P(0, 0), P(a1, 0), P(a1, b1), P(1, b1), P(1, 1), P(0, 1)])]
    return grid_shapes, v


def tile_badge(small=False):
    """3: the classic mark knocked out of a rounded-square app tile (one solid shape)."""
    from geom import _arc_segs, orient
    g, c = unified(small)
    inner = g + c
    # fit inner mark into 64 x 64 centred in a 100 tile
    from geom import bbox
    x0, y0, x1, y1 = bbox(inner)
    s = 64 / max(x1 - x0, y1 - y0)
    m = scale(translate(inner, -x0, -y0), s)
    w, h = (x1 - x0) * s, (y1 - y0) * s
    m = translate(m, (100 - w) / 2, (100 - h) / 2 + 1)
    # rounded square (positive) with the mark reversed as holes
    r = 23
    sub = [('M', (r, 0)), ('L', (100 - r, 0))]
    sub += _arc_segs(100 - r, r, r, math.pi / 2, 0)
    sub.append(('L', (100, 100 - r)))
    sub += _arc_segs(100 - r, 100 - r, r, 0, -math.pi / 2)
    sub.append(('L', (r, 100)))
    sub += _arc_segs(r, 100 - r, r, -math.pi / 2, -math.pi)
    sub.append(('L', (0, r)))
    sub += _arc_segs(r, r, r, math.pi, math.pi / 2)
    holes = [orient(p, False) for p in m]
    return [orient(sub, True)] + holes, []


VARIANTS = [
    ('1-classic', '1', 'Classic', classic),
    ('2-diamond', '2', 'Diamond', unified),
    ('3-tile', '3', 'App tile', tile_badge),
]
