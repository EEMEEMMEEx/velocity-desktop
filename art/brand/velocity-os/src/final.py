import sys as _s, os as _o; _s.path.insert(0, _o.path.dirname(_o.path.abspath(__file__)))
"""Final Velocity OS identity kit, built from variant 2 (Diamond)."""
import os, sys, zipfile
import numpy as np
from PIL import Image, ImageDraw, ImageFont
from geom import bbox, translate, scale, raster, path_d
from letters import word
from diamond import unified, tile_badge

OUT = sys.argv[1]
SVG, PNG = os.path.join(OUT, 'svg'), os.path.join(OUT, 'png')
for d in (SVG, PNG):
    os.makedirs(d, exist_ok=True)

COLORS = (('currentColor', ''), ('#000000', '-black'), ('#FFFFFF', '-white'))
SIZES = (16, 32, 48, 64, 128, 256, 512)
SMALL_MAX = 32  # sizes up to this use the small-size cut


def normalize(shape, box=100, margin=0):
    x0, y0, x1, y1 = bbox(shape)
    s = (box - 2 * margin) / max(x1 - x0, y1 - y0)
    sh = scale(translate(shape, -x0, -y0), s)
    w, h = (x1 - x0) * s, (y1 - y0) * s
    return translate(sh, (box - w) / 2, (box - h) / 2)


def split(fn, small):
    m, a = fn(small)
    n = len(m)
    sh = normalize(m + a)
    return sh, sh[:n], sh[n:]


def svg_doc(paths, w, h, title):
    """paths: list of (shape, fill, opacity)."""
    f = lambda v: ('%.2f' % v).rstrip('0').rstrip('.')
    body = ''.join(
        f'<path fill="{fill}"' + (f' fill-opacity="{op}"' if op < 1 else '') + f' d="{path_d(sh)}"/>'
        for sh, fill, op in paths)
    return (f'<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 {f(w)} {f(h)}" width="{f(w)}" height="{f(h)}">'
            f'<title>{title}</title>{body}</svg>\n')


def write(name, text):
    with open(os.path.join(SVG, name), 'w') as fh:
        fh.write(text)


# ---- shapes ----
sym, sym_win, sym_v = split(unified, False)
sml, sml_win, sml_v = split(unified, True)
tile, _, _ = split(tile_badge, False)
tile_s, _, _ = split(tile_badge, True)

wm_a, wa = word('VELOCITY', 16, 15)
wm_b, wb = word('OS', 8, 13)
WM_GAP = 34
wordmark = wm_a + translate(wm_b, wa + WM_GAP, 0)
WM_W = wa + WM_GAP + wb   # cap height is 100


def lockup_h():
    s = 1.5                       # symbol is 1.5x cap height
    sh = translate(scale(sym, s), 0, 50 - 75)
    shape = sh + translate(wordmark, 150 + 48, 0)
    x0, y0, x1, y1 = bbox(shape)
    return translate(shape, -x0, -y0), x1 - x0, y1 - y0


def lockup_v():
    s = 4.4
    symw = 100 * s
    W = max(symw, WM_W)
    sh = translate(scale(sym, s), (W - symw) / 2, 0)
    shape = sh + translate(wordmark, (W - WM_W) / 2, symw + 96)
    x0, y0, x1, y1 = bbox(shape)
    return translate(shape, -x0, -y0), x1 - x0, y1 - y0


LH, LHW, LHH = lockup_h()
LV, LVW, LVH = lockup_v()

# ---- SVG ----
for fill, suf in COLORS:
    write(f'velocity-symbol{suf}.svg', svg_doc([(sym, fill, 1)], 100, 100, 'Velocity OS'))
    write(f'velocity-symbol-small{suf}.svg', svg_doc([(sml, fill, 1)], 100, 100, 'Velocity OS (16 to 32 px)'))
    write(f'velocity-symbol-tint{suf}.svg',
          svg_doc([(sym_win, fill, 1), (sym_v, fill, 0.5)], 100, 100, 'Velocity OS (tint)'))
    write(f'velocity-app-tile{suf}.svg', svg_doc([(tile, fill, 1)], 100, 100, 'Velocity OS app tile'))
    write(f'velocity-app-tile-small{suf}.svg', svg_doc([(tile_s, fill, 1)], 100, 100, 'Velocity OS app tile (16 to 32 px)'))
    write(f'velocity-lockup-horizontal{suf}.svg', svg_doc([(LH, fill, 1)], LHW, LHH, 'Velocity OS'))
    write(f'velocity-lockup-stacked{suf}.svg', svg_doc([(LV, fill, 1)], LVW, LVH, 'Velocity OS'))
    write(f'velocity-wordmark{suf}.svg', svg_doc([(wordmark, fill, 1)], WM_W, 100, 'Velocity OS'))


# ---- PNG ----
def rgba(cov, rgb):
    a = (np.clip(cov, 0, 1) * 255 + 0.5).astype('uint8')
    arr = np.zeros(cov.shape + (4,), dtype='uint8')
    arr[..., 0], arr[..., 1], arr[..., 2] = rgb
    arr[..., 3] = a
    return Image.fromarray(arr, 'RGBA')


for tag, rgb in (('black', (0, 0, 0)), ('white', (255, 255, 255))):
    for kind, big, small in (('symbol', sym, sml), ('app-tile', tile, tile_s)):
        d = os.path.join(PNG, kind, tag)
        os.makedirs(d, exist_ok=True)
        for sz in SIZES:
            src = small if sz <= SMALL_MAX else big
            ss = 8 if sz <= 64 else 4 if sz <= 256 else 2
            rgba(raster(src, sz / 100, sz / 100, sz, sz, ss=ss), rgb).save(
                os.path.join(d, f'velocity-{kind}-{sz}.png'), optimize=True)
    d = os.path.join(PNG, 'lockup', tag)
    os.makedirs(d, exist_ok=True)
    for name, sh, w, h, target_h in (('horizontal', LH, LHW, LHH, 256), ('stacked', LV, LVW, LVH, 512)):
        s = target_h / h
        W, H = int(round(w * s)) + 2, target_h + 2
        rgba(raster(sh, s, s, W, H, ss=2, ox=1, oy=1), rgb).save(
            os.path.join(d, f'velocity-lockup-{name}-{target_h}h.png'), optimize=True)

# ---- preview sheet ----
FONT = '/usr/share/fonts/opentype/inter/'
f_title = ImageFont.truetype(FONT + 'InterDisplay-Bold.otf', 40)
f_sub = ImageFont.truetype(FONT + 'Inter-Regular.otf', 19)
f_h = ImageFont.truetype(FONT + 'Inter-SemiBold.otf', 17)
f_small = ImageFont.truetype(FONT + 'Inter-Medium.otf', 14)

W = 1960
pw = (W - 3 * 40) // 2
ph = 1040
Hs = 150 + ph + 40 + 420 + 40
sheet = Image.new('RGB', (W, Hs), (244, 244, 245))
d = ImageDraw.Draw(sheet)
d.text((40, 42), 'Velocity OS  ·  final mark', font=f_title, fill=(10, 10, 10))
d.text((40, 98), 'Master symbol, small-size cut (16 to 32 px), tint, app tile and lockups, on light and dark. '
       'Clear space and minimum sizes at the bottom.', font=f_sub, fill=(90, 90, 96))


def stamp(cov, x, y, color, op=1.0):
    h, w = cov.shape
    m = Image.fromarray((np.clip(cov * op, 0, 1) * 255).astype('uint8'), 'L')
    sheet.paste(Image.new('RGB', (w, h), color), (x, y), m)


for p, (bg, fg, sub) in enumerate((((255, 255, 255), (0, 0, 0), (150, 150, 156)),
                                   ((12, 12, 13), (255, 255, 255), (120, 120, 128)))):
    px, py = 40 + p * (pw + 40), 150
    d.rounded_rectangle((px, py, px + pw, py + ph), 22, fill=bg, outline=(225, 225, 228) if p == 0 else None)
    x0 = px + 48
    # hero
    stamp(raster(sym, 2.6, 2.6, 260, 260), x0, py + 48, fg)
    # tint + tile
    stamp(raster(sym_win, 1.2, 1.2, 120, 120), x0 + 330, py + 48, fg)
    stamp(raster(sym_v, 1.2, 1.2, 120, 120), x0 + 330, py + 48, fg, 0.5)
    d.text((x0 + 330, py + 182), 'tint', font=f_small, fill=sub)
    stamp(raster(tile, 1.2, 1.2, 120, 120), x0 + 490, py + 48, fg)
    d.text((x0 + 490, py + 182), 'app tile', font=f_small, fill=sub)
    stamp(raster(tile_s, 0.32, 0.32, 32, 32, ss=8), x0 + 650, py + 48 + 44, fg)
    stamp(raster(tile_s, 0.16, 0.16, 16, 16, ss=8), x0 + 700, py + 48 + 52, fg)
    d.text((x0 + 650, py + 182), '32 · 16', font=f_small, fill=sub)
    # size ramp
    yb = py + 330 + 128
    x = x0
    for sz in (128, 64, 48, 32, 16):
        src = sml if sz <= SMALL_MAX else sym
        stamp(raster(src, sz / 100, sz / 100, sz, sz, ss=8 if sz <= 64 else 4), x, yb - 64 - sz // 2, fg)
        d.text((x, yb + 14), f'{sz}', font=f_small, fill=sub)
        x += sz + 40
    big = np.kron(raster(sml, 0.16, 0.16, 16, 16, ss=8), np.ones((4, 4)))
    stamp(big, x, yb - 96, fg)
    d.text((x, yb + 14), '16 ×4', font=f_small, fill=sub)
    # horizontal lockup
    s = 52 / LHH
    stamp(raster(LH, s, s, int(LHW * s) + 2, int(LHH * s) + 2), x0, py + 560, fg)
    # stacked lockup
    s = 330 / LVH
    stamp(raster(LV, s, s, int(LVW * s) + 2, int(LVH * s) + 2), x0, py + 680, fg)

# clear space + minimum sizes (light)
cy0 = 150 + ph + 40
d.rounded_rectangle((40, cy0, W - 40, cy0 + 420), 22, fill=(255, 255, 255), outline=(225, 225, 228))
d.text((88, cy0 + 30), 'Clear space', font=f_h, fill=(20, 20, 24))
# symbol with clear space = 1/4 of its height on every side
S0, cs = 200, 50
bx, by = 88 + cs, cy0 + 72 + cs
d.rectangle((bx - cs, by - cs, bx + S0 + cs, by + S0 + cs), outline=(200, 200, 205))
d.rectangle((bx, by, bx + S0, by + S0), outline=(225, 225, 230))
for (ax, ay, aw, ah) in ((bx - cs, by, cs, S0), (bx + S0, by, cs, S0), (bx, by - cs, S0, cs), (bx, by + S0, S0, cs)):
    d.rectangle((ax, ay, ax + aw, ay + ah), fill=(238, 238, 242))
stamp(raster(sym, S0 / 100, S0 / 100, S0, S0), bx, by, (0, 0, 0))
d.text((bx + S0 + cs + 16, by + S0 // 2 - 10), 'x = ¼ of the symbol height', font=f_small, fill=(120, 120, 126))
# lockup clear space
s = 70 / LHH
lw_ = int(LHW * s)
lx, ly = 760, cy0 + 120
csl = int(70 / 4)
d.rectangle((lx - csl, ly - csl, lx + lw_ + csl, ly + 70 + csl), outline=(200, 200, 205))
stamp(raster(LH, s, s, lw_ + 2, 72), lx, ly, (0, 0, 0))
d.text((1360, cy0 + 30), 'Minimum size', font=f_h, fill=(20, 20, 24))
rows = ['Master symbol: 48 px and up', 'Small-size cut: 16 to 32 px', 'Horizontal lockup: 24 px tall',
        'Stacked lockup: 64 px tall', 'Tint: 48 px and up, never as a favicon']
for i, r in enumerate(rows):
    d.text((1360, cy0 + 80 + i * 34), r, font=f_sub, fill=(70, 70, 76))

prev = os.path.join(OUT, 'velocity-os-final.png')
sheet.save(prev, optimize=True)
