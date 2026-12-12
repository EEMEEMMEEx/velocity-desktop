"""Tiny vector toolkit: build filled shapes from lines and cubic beziers,
emit SVG path data, and rasterize with nonzero winding (anti-aliased) via numpy."""
import math
import numpy as np

# A subpath is a list of segments. First item: ('M', (x, y)); then ('L', p) or ('C', c1, c2, p).
# Every subpath is implicitly closed. A shape is a list of subpaths.


def _pts_of(sub, steps=24):
    pts = [sub[0][1]]
    cur = sub[0][1]
    for seg in sub[1:]:
        if seg[0] == 'L':
            pts.append(seg[1]); cur = seg[1]
        else:
            _, c1, c2, p = seg
            for i in range(1, steps + 1):
                t = i / steps; u = 1 - t
                x = u**3*cur[0] + 3*u*u*t*c1[0] + 3*u*t*t*c2[0] + t**3*p[0]
                y = u**3*cur[1] + 3*u*u*t*c1[1] + 3*u*t*t*c2[1] + t**3*p[1]
                pts.append((x, y))
            cur = p
    return pts


def area(sub):
    p = _pts_of(sub, 8)
    return 0.5 * sum(p[i][0]*p[(i+1) % len(p)][1] - p[(i+1) % len(p)][0]*p[i][1] for i in range(len(p)))


def reverse(sub):
    # rebuild list of (start, seg) then reverse
    start = sub[0][1]
    segs = []
    cur = start
    for seg in sub[1:]:
        segs.append((cur, seg)); cur = seg[-1]
    # close back to start implicitly: add explicit line if needed
    if math.dist(cur, start) > 1e-9:
        segs.append((cur, ('L', start)))
    out = [('M', start)]
    for s0, seg in reversed(segs):
        if seg[0] == 'L':
            out.append(('L', s0))
        else:
            out.append(('C', seg[2], seg[1], s0))
    return out


def orient(sub, positive=True):
    a = area(sub)
    if (a > 0) != positive:
        return reverse(sub)
    return sub


def poly(points, hole=False):
    sub = [('M', points[0])] + [('L', p) for p in points[1:]]
    return orient(sub, not hole)


def rect(x0, y0, x1, y1, hole=False):
    return poly([(x0, y0), (x1, y0), (x1, y1), (x0, y1)], hole)


def _arc_segs(cx, cy, r, t0, t1):
    """Cubic segments along a circle from angle t0 to t1 (radians, math y-up, screen y-down)."""
    n = max(1, int(math.ceil(abs(t1 - t0) / (math.pi / 2) - 1e-9)))
    segs = []
    d = (t1 - t0) / n
    k = 4/3 * math.tan(d / 4)
    for i in range(n):
        a = t0 + i*d; b = a + d
        p0 = (cx + r*math.cos(a), cy - r*math.sin(a))
        p3 = (cx + r*math.cos(b), cy - r*math.sin(b))
        c1 = (p0[0] - k*r*math.sin(a), p0[1] - k*r*math.cos(a))
        c2 = (p3[0] + k*r*math.sin(b), p3[1] + k*r*math.cos(b))
        segs.append(('C', c1, c2, p3))
    return segs


def circle(cx, cy, r, hole=False):
    sub = [('M', (cx + r, cy))] + _arc_segs(cx, cy, r, 0, 2*math.pi)
    return orient(sub, not hole)


def ring(cx, cy, r_out, r_in):
    return [circle(cx, cy, r_out), circle(cx, cy, r_in, hole=True)]


def sector(cx, cy, r_out, r_in, t0, t1):
    """Annular sector with radial ends, degrees, counter-clockwise from t0 to t1 (math y-up)."""
    a, b = math.radians(t0), math.radians(t1)
    sub = [('M', (cx + r_out*math.cos(a), cy - r_out*math.sin(a)))]
    sub += _arc_segs(cx, cy, r_out, a, b)
    sub.append(('L', (cx + r_in*math.cos(b), cy - r_in*math.sin(b))))
    sub += _arc_segs(cx, cy, r_in, b, a)
    return orient(sub, True)


def stadium(x0, x1, yc, h):
    """Horizontal bar with fully rounded ends."""
    r = h / 2
    sub = [('M', (x0 + r, yc - r)), ('L', (x1 - r, yc - r))]
    sub += _arc_segs(x1 - r, yc, r, math.pi/2, -math.pi/2)
    sub.append(('L', (x0 + r, yc + r)))
    sub += _arc_segs(x0 + r, yc, r, -math.pi/2, -3*math.pi/2)
    return orient(sub, True)


def transform(shape, fn):
    out = []
    for sub in shape:
        ns = []
        for seg in sub:
            ns.append((seg[0],) + tuple(fn(p) for p in seg[1:]))
        out.append(ns)
    return out


def translate(shape, dx, dy):
    return transform(shape, lambda p: (p[0] + dx, p[1] + dy))


def scale(shape, s, ox=0, oy=0):
    return transform(shape, lambda p: (ox + p[0]*s, oy + p[1]*s))


def shear(shape, k, y_ref):
    """Italic lean: x += k*(y_ref - y)."""
    return transform(shape, lambda p: (p[0] + k*(y_ref - p[1]), p[1]))


def bbox(shape):
    pts = [p for sub in shape for p in _pts_of(sub, 12)]
    xs = [p[0] for p in pts]; ys = [p[1] for p in pts]
    return min(xs), min(ys), max(xs), max(ys)


def path_d(shape, nd=2):
    f = lambda v: (('%.*f' % (nd, v)).rstrip('0').rstrip('.')) or '0'
    P = lambda p: f'{f(p[0])} {f(p[1])}'
    parts = []
    for sub in shape:
        s = 'M' + P(sub[0][1])
        for seg in sub[1:]:
            if seg[0] == 'L':
                s += 'L' + P(seg[1])
            else:
                s += 'C' + ' '.join(P(q) for q in seg[1:])
        parts.append(s + 'Z')
    return ''.join(parts)


def svg(shape, w, h, fill='currentColor', title=None, pad=0):
    t = f'<title>{title}</title>' if title else ''
    vb = f'{-pad:g} {-pad:g} {w + 2*pad:g} {h + 2*pad:g}'
    return (f'<svg xmlns="http://www.w3.org/2000/svg" viewBox="{vb}" '
            f'width="{w + 2*pad:g}" height="{h + 2*pad:g}">{t}'
            f'<path fill="{fill}" d="{path_d(shape)}"/></svg>\n')


def raster(shape, sx, sy, W, H, ss=4, ox=0.0, oy=0.0):
    """Coverage mask (float 0..1, HxW). Device px = ox + x*sx, oy + y*sy."""
    edges = []
    for sub in shape:
        pts = _pts_of(sub, 32)
        n = len(pts)
        for i in range(n):
            x0, y0 = pts[i]; x1, y1 = pts[(i+1) % n]
            X0, Y0 = (ox + x0*sx)*ss, (oy + y0*sy)*ss
            X1, Y1 = (ox + x1*sx)*ss, (oy + y1*sy)*ss
            if Y0 == Y1:
                continue
            d = 1 if Y1 > Y0 else -1
            edges.append((X0, Y0, X1, Y1, d))
    e = np.array(edges, dtype=np.float64)
    WW, HH = W*ss, H*ss
    mask = np.zeros((HH, WW), dtype=np.uint8)
    ymin = np.minimum(e[:, 1], e[:, 3]); ymax = np.maximum(e[:, 1], e[:, 3])
    xs_grid = np.arange(WW) + 0.5
    for row in range(HH):
        y = row + 0.5
        sel = (ymin <= y) & (ymax > y)
        if not sel.any():
            continue
        es = e[sel]
        t = (y - es[:, 1]) / (es[:, 3] - es[:, 1])
        xi = es[:, 0] + t*(es[:, 2] - es[:, 0])
        order = np.argsort(xi)
        xi = xi[order]; dirs = es[order, 4]
        wind = np.cumsum(dirs)
        for j in range(len(xi) - 1):
            if wind[j] != 0:
                a = int(math.ceil(xi[j] - 0.5)); b = int(math.ceil(xi[j+1] - 0.5))
                a = max(a, 0); b = min(b, WW)
                if b > a:
                    mask[row, a:b] = 1
    cov = mask.reshape(H, ss, W, ss).mean(axis=(1, 3))
    return cov


def clip(points, p, q, ref):
    """Clip polygon (list of points) to the half-plane bounded by line p-q that contains ref."""
    side = lambda x: (q[0]-p[0])*(x[1]-p[1]) - (q[1]-p[1])*(x[0]-p[0])
    s_ref = side(ref)
    inside = lambda x: side(x) * s_ref >= 0
    out = []
    n = len(points)
    for i in range(n):
        a, b = points[i], points[(i+1) % n]
        ia, ib = inside(a), inside(b)
        if ia:
            out.append(a)
        if ia != ib:
            sa, sb = side(a), side(b)
            t = sa / (sa - sb)
            out.append((a[0] + t*(b[0]-a[0]), a[1] + t*(b[1]-a[1])))
    return out


def miter_polyline(pts, w):
    """Outline a polyline of width w with miter joins and butt ends; returns point list."""
    def offs(sign):
        res = []
        n = len(pts)
        for i in range(n):
            if i == 0 or i == n-1:
                j, k = (0, 1) if i == 0 else (n-2, n-1)
                dx, dy = pts[k][0]-pts[j][0], pts[k][1]-pts[j][1]
                L = math.hypot(dx, dy); nx, ny = -dy/L*sign*w/2, dx/L*sign*w/2
                res.append((pts[i][0]+nx, pts[i][1]+ny))
            else:
                d1 = (pts[i][0]-pts[i-1][0], pts[i][1]-pts[i-1][1])
                d2 = (pts[i+1][0]-pts[i][0], pts[i+1][1]-pts[i][1])
                l1, l2 = math.hypot(*d1), math.hypot(*d2)
                n1 = (-d1[1]/l1*sign, d1[0]/l1*sign); n2 = (-d2[1]/l2*sign, d2[0]/l2*sign)
                m = (n1[0]+n2[0], n1[1]+n2[1]); ml = math.hypot(*m); m = (m[0]/ml, m[1]/ml)
                cosh = m[0]*n1[0] + m[1]*n1[1]
                L = w/2/cosh
                res.append((pts[i][0]+m[0]*L, pts[i][1]+m[1]*L))
        return res
    a = offs(1); b = offs(-1)
    return a + b[::-1]
