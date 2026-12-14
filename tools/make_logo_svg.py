"""Builds the drONE logo as SVG with real outlines (no font needed): 'dr' Fira Sans Light, ring with dot, 'NE' Fira Sans Medium."""
import sys
from fontTools.ttLib import TTFont
from fontTools.pens.svgPathPen import SVGPathPen
from fontTools.pens.transformPen import TransformPen

FL = "/usr/share/fonts/truetype/google-fonts/ofl/firasans/FiraSans-Light.ttf"
FM = "/usr/share/fonts/truetype/google-fonts/ofl/firasans/FiraSans-Medium.ttf"

def text_paths(fontfile, text, x, base, size, track=0.0):
    f = TTFont(fontfile); gs = f.getGlyphSet(); cmap = f.getBestCmap(); upm = f["head"].unitsPerEm
    k = size / upm; paths = []
    for ch in text:
        g = cmap[ord(ch)]
        pen = SVGPathPen(gs)
        gs[g].draw(TransformPen(pen, (k, 0, 0, -k, x, base)))
        paths.append(pen.getCommands())
        x += gs[g].width * k + track * size
    return paths, x

def logo(ink, fx=False, size=100.0):
    pad = size * 0.12
    base = size * 0.95
    dr, x = text_paths(FL, "dr", pad, base, size)
    r = size * 0.27; cy = base - r * 1.02
    cx = x + size * 0.06 + r
    ne, x2 = text_paths(FM, "NE", cx + r + size * 0.1, base, size, track=0.06)
    stroke = size * 0.045
    parts = [f'<path d="{" ".join(dr + ne)}"/>',
             f'<circle cx="{cx:.2f}" cy="{cy:.2f}" r="{r - stroke / 2:.2f}" fill="none" stroke="{ink}" stroke-width="{stroke:.2f}"/>',
             f'<circle cx="{cx:.2f}" cy="{cy:.2f}" r="{r * 0.2:.2f}"/>']
    w = x2 + pad
    if fx:
        bx = x2 + size * 0.12; bw, bh = size * 0.95, size * 0.56
        sw = size * 0.035
        fxp, _ = text_paths(FM, "FX", 0, 0, size * 0.38)
        # centre the FX text in the box
        fxp, tw = text_paths(FM, "FX", 0, 0, size * 0.38)
        fxp, _ = text_paths(FM, "FX", bx + bw / 2 - tw / 2, cy + size * 0.135, size * 0.38)
        parts += [f'<rect x="{bx:.2f}" y="{cy - bh / 2:.2f}" width="{bw:.2f}" height="{bh:.2f}" fill="none" stroke="{ink}" stroke-width="{sw:.2f}"/>',
                  f'<path d="{" ".join(fxp)}"/>']
        w = bx + bw + pad
    h = size * 1.12
    return (f'<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 {w:.1f} {h:.1f}" width="{w * 4:.0f}" height="{h * 4:.0f}">\n'
            f'  <title>drONE{" FX" if fx else ""}</title>\n  <g fill="{ink}">\n    ' + "\n    ".join(parts) + "\n  </g>\n</svg>\n")

out = sys.argv[1]
open(f"{out}/drONE_logo.svg", "w").write(logo("#1c1b19"))
open(f"{out}/drONE_logo_light.svg", "w").write(logo("#eee8da"))
open(f"{out}/drONE_FX_logo.svg", "w").write(logo("#1c1b19", fx=True))
print("ok")

# ------------------------------------------------------------------ dust versions
import subprocess, tempfile, random, math, os
from PIL import Image

def dust_logo(ink, fx=False, amount=0.38, seed=7, animated=False):
    solid = logo(ink, fx)
    vb = [float(v) for v in solid.split('viewBox="')[1].split('"')[0].split()]
    W, H = vb[2], vb[3]
    with tempfile.TemporaryDirectory() as td:
        sp = os.path.join(td, "s.svg"); pp = os.path.join(td, "s.png")
        open(sp, "w").write(solid.replace(ink, "#000000"))
        subprocess.run(["rsvg-convert", "-w", "2400", sp, "-o", pp], check=True)
        im = Image.open(pp).convert("RGBA")
    a = im.split()[3]; pw, ph = im.size; k = W / pw
    rnd = random.Random(seed)
    step = 7                                       # px in the 2400-wide raster
    front = 1.0 - (0.2 + 0.55 * amount)
    holes, grains = [], []
    px = a.load()
    for y in range(0, ph, step):
        for x in range(0, pw, step):
            if px[x, y] < 120: continue
            u = x / pw
            kk = (u - front) / (1.0 - front)
            r1 = rnd.random()
            if kk <= 0 or r1 > (kk ** 1.3) * (0.45 + 0.75 * amount): continue
            r2, r3 = rnd.random(), rnd.random()
            hx, hy = (x + (rnd.random() - 0.5) * step) * k, (y + (rnd.random() - 0.5) * step) * k
            holes.append((hx, hy, step * k * (0.35 + 0.45 * r2 * (0.4 + 0.6 * kk))))
            travel = (0.02 + 0.55 * kk * kk + 0.3 * r2) * (0.35 + 0.65 * amount) * H * 0.9 * (0.4 + 0.6 * r3)
            gx = hx + travel; gy = hy - travel * (0.12 + 0.25 * (r3 - 0.5)) + (rnd.random() - 0.5) * H * 0.03
            size = max(0.25, step * k * (0.45 + 0.35 * r1) * (1.0 - 0.6 * min(1.0, travel / (H * 0.8))))
            op = max(0.08, (1.0 - 0.75 * min(1.0, travel / (H * 0.9))) * (1.0 - 0.4 * kk))
            grains.append((gx, gy, size, op, r2, travel))
    extra = max(0.0, max((g[0] + g[2] for g in grains), default=W) - W) + H * 0.05
    W2 = W + extra
    body = solid.split("<g ")[1].split("</g>")[0]
    body = "<g " + body + "</g>"
    out = [f'<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 {W2:.1f} {H:.1f}" width="{W2 * 4:.0f}" height="{H * 4:.0f}">',
           f'  <title>drONE{" FX" if fx else ""} (dust)</title>',
           '  <defs><mask id="erode" maskUnits="userSpaceOnUse" x="0" y="0" width="%.1f" height="%.1f">' % (W2, H),
           '    <rect x="0" y="0" width="%.1f" height="%.1f" fill="#fff"/>' % (W2, H)]
    out += ['    <circle cx="%.2f" cy="%.2f" r="%.2f" fill="#000"/>' % (x, y, r) for x, y, r in holes]
    out += ['  </mask></defs>', f'  <g mask="url(#erode)">', '    ' + body.replace("<g ", "<g ", 1), '  </g>', f'  <g fill="{ink}">']
    for gx, gy, s, op, r2, travel in grains:
        rect = '<circle cx="%.2f" cy="%.2f" r="%.2f" opacity="%.2f"' % (gx, gy, s * 0.45, op)
        if animated:
            dur = 4.0 + 5.0 * r2
            dx = H * 0.25 * (0.3 + r2)
            rect += '><animateTransform attributeName="transform" type="translate" values="0 0; %.2f %.2f; 0 0" dur="%.1fs" repeatCount="indefinite"/>' % (dx, -dx * 0.2, dur)
            rect += '<animate attributeName="opacity" values="%.2f;%.2f;%.2f" dur="%.1fs" repeatCount="indefinite"/></circle>' % (op, op * 0.15, op, dur)
        else:
            rect += "/>"
        out.append("    " + rect)
    out += ["  </g>", "</svg>"]
    return "\n".join(out) + "\n"

open(f"{out}/drONE_logo_dust.svg", "w").write(dust_logo("#1c1b19"))
open(f"{out}/drONE_logo_dust_light.svg", "w").write(dust_logo("#eee8da"))
open(f"{out}/drONE_FX_logo_dust.svg", "w").write(dust_logo("#1c1b19", fx=True))
open(f"{out}/drONE_logo_dust_animated.svg", "w").write(dust_logo("#1c1b19", animated=True))
print("dust ok")
