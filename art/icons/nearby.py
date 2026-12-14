#!/usr/bin/env python3
"""Nearby's app icon: the set's tile (taken from camera.svg / camera-small.svg, light and dark) with a
radar on it: rings going out from a blue disc. Writes art/icons/glass-desktop/svg/{light,dark}/nearby{,-small}.svg
and data/appicons/Nearby{,-dark,-small,-small-dark}.png (512 px and 64 px, through GdkPixbuf's SVG loader).

    python3 art/icons/nearby.py
"""
import os
import re

import gi
gi.require_version("GdkPixbuf", "2.0")
from gi.repository import GdkPixbuf  # noqa: E402

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(os.path.dirname(HERE))
SET = os.path.join(HERE, "glass-desktop", "svg")


def tile(template):
    """the template's <defs> for the tile and its first three paths (shadow, tile, rim)"""
    s = open(template).read()
    defs = re.search(r"<defs>(.*?)</defs>", s, re.S).group(1)
    keep = [d for d in re.findall(r"<(?:filter|linearGradient|clipPath) id=\"(?:f1|g2|c3|g4)\".*?</(?:filter|linearGradient|clipPath)>", defs, re.S)]
    body = s[s.index("</defs>") + 7:]
    paths = re.findall(r"<path [^>]*/>", body)[:3]
    return "\n".join(keep), "\n".join(paths)


def glyph(dark, small):
    cx, cy = 256, 262
    w = 22 if small else 14
    rings = [(92, 0.95), (134, 0.6), (176, 0.3)] if not small else [(100, 0.95), (156, 0.55)]
    blue = "#4da3ff" if dark else "#1677f2"
    out = []
    for r, a in rings:
        out.append(f'<circle cx="{cx}" cy="{cy}" r="{r}" fill="none" stroke="{blue}" stroke-width="{w}" stroke-opacity="{a}"/>')
    d = 58 if not small else 64
    out.append(f'<circle cx="{cx}" cy="{cy}" r="{d}" fill="url(#nbDisc)" filter="url(#nbShadow)"/>')
    # two small arcs either side of a dot: waves going out
    sw = 12 if not small else 16
    out.append(f'<circle cx="{cx}" cy="{cy}" r="{9 if not small else 12}" fill="#fff"/>')
    for k in (1, -1):
        for rr in ((24, 40) if not small else (30,)):
            x0 = cx + k * rr * 0.6
            out.append(f'<path d="M{cx + k * rr * 0.62:.1f},{cy - rr * 0.78:.1f} A{rr},{rr} 0 0 {1 if k > 0 else 0} {cx + k * rr * 0.62:.1f},{cy + rr * 0.78:.1f}" '
                       f'fill="none" stroke="#fff" stroke-width="{sw}" stroke-linecap="round"/>')
    defs = (f'<linearGradient id="nbDisc" x1="0" y1="0" x2="0" y2="1"><stop offset="0" stop-color="#5ac8fa"/>'
            f'<stop offset="1" stop-color="{"#0a5fd6" if not dark else "#0a6cf0"}"/></linearGradient>'
            '<filter id="nbShadow" x="-30%" y="-30%" width="160%" height="170%"><feGaussianBlur in="SourceAlpha" stdDeviation="8"/>'
            '<feOffset dy="8" result="o"/><feFlood flood-color="#0a3a8a" flood-opacity="0.35"/><feComposite in2="o" operator="in" result="s"/>'
            '<feMerge><feMergeNode in="s"/><feMergeNode in="SourceGraphic"/></feMerge></filter>')
    return defs, "\n".join(out)


for look in ("light", "dark"):
    for small in (False, True):
        suffix = "-small" if small else ""
        tdefs, tpaths = tile(os.path.join(SET, look, f"camera{suffix}.svg"))
        gdefs, gbody = glyph(look == "dark", small)
        svg = ('<svg xmlns="http://www.w3.org/2000/svg" width="512" height="512" viewBox="0 0 512 512">\n<title>Nearby</title>\n'
               f"<defs>\n{tdefs}\n{gdefs}\n</defs>\n{tpaths}\n{gbody}\n</svg>\n")
        path = os.path.join(SET, look, f"nearby{suffix}.svg")
        open(path, "w").write(svg)
        px = 64 if small else 512
        pb = GdkPixbuf.Pixbuf.new_from_file_at_size(path, px, px)
        name = "Nearby" + ("-small" if small else "") + ("-dark" if look == "dark" else "")
        pb.savev(os.path.join(ROOT, "data", "appicons", name + ".png"), "png", [], [])
        print("wrote", name)
