import sys as _s, os as _o; _s.path.insert(0, _o.path.dirname(_o.path.abspath(__file__)))
import os, sys, shutil, zipfile
import numpy as np
from PIL import Image, ImageDraw, ImageFont
from geom import bbox, translate, scale, svg, raster, path_d
from letters import word
from diamond import VARIANTS as CONCEPTS

OUT = sys.argv[1]
SVG_DIR = os.path.join(OUT, 'svg')
os.makedirs(SVG_DIR, exist_ok=True)

INK, PAPER = '#000000', '#FFFFFF'
DARK_BG = (12, 12, 13)


def normalize(shape, box=100, margin=4):
    x0, y0, x1, y1 = bbox(shape)
    s = (box - 2 * margin) / max(x1 - x0, y1 - y0)
    sh = scale(translate(shape, -x0, -y0), s)
    w, h = (x1 - x0) * s, (y1 - y0) * s
    return translate(sh, (box - w) / 2, (box - h) / 2)


def wordmark():
    a, wa = word('VELOCITY', 16, 15)
    b, wb = word('OS', 8, 13)
    gap = 34
    return a + translate(b, wa + gap, 0), wa + gap + wb


def lockup(sym):
    wm, ww = wordmark()
    s = 1.42
    symh = 100 * s
    sym2 = translate(scale(sym, s), 0, 50 - symh / 2)
    gap = 46
    shape = sym2 + translate(wm, symh + gap, 0)
    x0, y0, x1, y1 = bbox(shape)
    return translate(shape, -x0, -y0), x1 - x0, y1 - y0


def write(name, text):
    with open(os.path.join(SVG_DIR, name), 'w') as f:
        f.write(text)


# ---- SVG export ----
wm, ww = wordmark()
for fill, tag in ((INK, 'black'), (PAPER, 'white')):
    write(f'wordmark-{tag}.svg', svg(wm, round(ww, 2), 100, fill, 'Velocity OS', pad=0))
write('wordmark.svg', svg(wm, round(ww, 2), 100, 'currentColor', 'Velocity OS'))

concepts = []
smalls = {}
for slug, letter, name, fn in CONCEPTS:
    main, accent = fn()
    n_main = len(main)
    sym = normalize(main + accent)
    sm, sa = fn(small=True)
    small = normalize(sm + sa)
    smalls[slug] = small
    write(f'{slug}-symbol-small.svg', svg(small, 100, 100, 'currentColor', f'Velocity OS symbol: {name}, 16-32 px cut'))
    main_n, accent_n = sym[:n_main], sym[n_main:]
    lk, lw, lh = lockup(sym)
    concepts.append((slug, letter, name, sym, lk, lw, lh, main_n, accent_n))
    write(f'{slug}-symbol.svg', svg(sym, 100, 100, 'currentColor', f'Velocity OS symbol: {name}'))
    for fill, tag in ((INK, 'black'), (PAPER, 'white')):
        write(f'{slug}-symbol-{tag}.svg', svg(sym, 100, 100, fill, f'Velocity OS symbol: {name}'))
        write(f'{slug}-lockup-{tag}.svg', svg(lk, round(lw, 2), round(lh, 2), fill, f'Velocity OS: {name}'))
    if accent_n:
        write(f'{slug}-symbol-tint.svg',
              '<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 100 100" width="100" height="100">'
              f'<title>Velocity OS symbol: {name} (tint)</title><g fill="currentColor">'
              f'<path d="{path_d(main_n)}"/><path fill-opacity="0.5" d="{path_d(accent_n)}"/></g></svg>\n')

# ---- Preview sheet ----
FONT = '/usr/share/fonts/opentype/inter/'
f_title = ImageFont.truetype(FONT + 'InterDisplay-Bold.otf', 40)
f_sub = ImageFont.truetype(FONT + 'Inter-Regular.otf', 19)
f_letter = ImageFont.truetype(FONT + 'InterDisplay-Bold.otf', 64)
f_name = ImageFont.truetype(FONT + 'Inter-SemiBold.otf', 24)
f_small = ImageFont.truetype(FONT + 'Inter-Medium.otf', 14)

SS = 2  # draw the sheet at 2x for crispness; downsample at the end is not needed, we keep 2x
W = 1960
label_w = 200
panel_w = (W - label_w - 3 * 40) // 2
row_h = 370
head_h = 150
Hs = head_h + row_h * len(concepts) + 40
sheet = Image.new('RGB', (W, Hs), (244, 244, 245))
d = ImageDraw.Draw(sheet)
d.text((40, 42), 'Velocity OS  ·  window-in-V, refined from the sketch', font=f_title, fill=(10, 10, 10))
d.text((40, 98), 'Symbol at 128 / 64 px, then the simplified small-size cut at 32 / 16 px (16 px also enlarged 4x), the two-tone tint, and the lockup, on light and dark.',
       font=f_sub, fill=(90, 90, 96))


def stamp(img, cov, x, y, color):
    h, w = cov.shape
    layer = Image.new('RGB', (w, h), color)
    m = Image.fromarray((np.clip(cov, 0, 1) * 255).astype('uint8'), 'L')
    img.paste(layer, (x, y), m)


for r, (slug, letter, name, sym, lk, lw, lh, main_n, accent_n) in enumerate(concepts):
    y0 = head_h + r * row_h
    d.text((40, y0 + 40), letter, font=f_letter, fill=(10, 10, 10))
    d.text((40, y0 + 122), name, font=f_name, fill=(40, 40, 44))
    for p, (bg, fg, sub) in enumerate((((255, 255, 255), (0, 0, 0), (150, 150, 156)),
                                       (DARK_BG, (255, 255, 255), (120, 120, 128)))):
        px = label_w + 40 + p * (panel_w + 40)
        d.rounded_rectangle((px, y0 + 10, px + panel_w, y0 + row_h - 20), 22, fill=bg,
                            outline=(225, 225, 228) if p == 0 else None)
        x = px + 36
        base = y0 + 36 + 128
        for sz in (128, 64, 32, 16):
            src = smalls[slug] if sz <= 32 else sym
            cov = raster(src, sz / 100, sz / 100, sz, sz, ss=8 if sz <= 32 else 4)
            stamp(sheet, cov, x, base - 64 - sz // 2, fg)
            d.text((x, base + 10), f'{sz}', font=f_small, fill=sub)
            x += sz + 34
        cov16 = raster(smalls[slug], 0.16, 0.16, 16, 16, ss=8)
        big = np.kron(cov16, np.ones((4, 4)))
        x += 6
        stamp(sheet, big, x, base - 96, fg)
        d.text((x, base + 10), '16 ×4', font=f_small, fill=sub)
        if accent_n:
            x += 64 + 40
            cm = raster(main_n, 1.28, 1.28, 128, 128)
            ca = raster(accent_n, 1.28, 1.28, 128, 128)
            stamp(sheet, cm, x, base - 128, fg)
            stamp(sheet, ca * 0.5, x, base - 128, fg)
            d.text((x, base + 10), 'tint', font=f_small, fill=sub)
        # lockup
        cap = 42
        s = cap / 100
        LW, LH = int(lw * s) + 2, int(lh * s) + 2
        cov = raster(lk, s, s, LW, LH, ss=4)
        stamp(sheet, cov, px + 36, y0 + row_h - 58 - LH, fg)

prev = os.path.join(OUT, 'velocity-os-window-v.png')
sheet.save(prev, optimize=True)

# ---- zip ----
zpath = os.path.join(OUT, 'velocity-os-window-v.zip')
with zipfile.ZipFile(zpath, 'w', zipfile.ZIP_DEFLATED) as z:
    for fn in sorted(os.listdir(SVG_DIR)):
        z.write(os.path.join(SVG_DIR, fn), f'velocity-os-window-v/svg/{fn}')
    z.write(prev, 'velocity-os-window-v/velocity-os-window-v.png')
print(prev, zpath, len(os.listdir(SVG_DIR)))
