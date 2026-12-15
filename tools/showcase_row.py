"""Showcase still from the real plugin UI: drONE, drONE FX, drONE Lite and drONE FX Lite side by side,
true to scale, bottom aligned, on a dark studio backdrop with soft contact shadows.
usage: python3 showcase_row.py <fullui_dir> <out_dir> [width height]
writes showcase_row.png (no text, no logo) and showcase_row_logo.png (dust logo above, no text)
"""
import os, sys, subprocess, tempfile
import numpy as np, cv2
SRC, OUTD = sys.argv[1], sys.argv[2]
OW, OH = (int(sys.argv[3]), int(sys.argv[4])) if len(sys.argv) > 4 else (3840, 2160)
S = OW / 3840.0
KINDS = [("synth", 960, 798), ("fx", 960, 670), ("slite", 520, 400), ("flite", 520, 400)]   # editor size in px
GAP = 44                                                                                   # in editor px
LOGO = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "docs", "logo", "drONE_logo_dust_light.svg")

def backdrop(cy):
    yy, xx = np.mgrid[0:OH, 0:OW].astype(np.float32)
    g = np.exp(-(((xx - OW / 2) / (OW * 0.62)) ** 2 + ((yy - cy) / (OH * 0.62)) ** 2))
    bg = np.array([13, 14, 13], np.float32) + np.array([25, 27, 27], np.float32) * g[..., None]
    n = np.random.default_rng(3).normal(0, 1.6, (OH, OW, 1)).astype(np.float32)        # faint grain, no banding
    return bg + n

def render(row_w_frac, row_cy, with_logo):
    total = sum(w for _, w, _ in KINDS) + GAP * (len(KINDS) - 1)
    sc = OW * row_w_frac / total
    hmax = max(h for _, _, h in KINDS) * sc
    base = int(row_cy + hmax / 2)                                # common bottom line
    img = backdrop(row_cy)
    x = (OW - total * sc) / 2
    shadow = np.zeros((OH, OW), np.float32)
    places = []
    for kind, w, h in KINDS:
        pw, ph = int(round(w * sc)), int(round(h * sc))
        px, py = int(round(x)), base - ph
        places.append((kind, px, py, pw, ph))
        shadow[py + int(10 * S):py + ph + int(16 * S), px + int(4 * S):px + pw - int(4 * S)] = 1.0
        x += (w + GAP) * sc
    small = cv2.resize(shadow, (OW // 4, OH // 4), interpolation=cv2.INTER_AREA)
    small = cv2.GaussianBlur(small, (0, 0), 7 * S)
    img *= (1 - 0.75 * cv2.resize(small, (OW, OH), interpolation=cv2.INTER_CUBIC))[..., None]
    for kind, px, py, pw, ph in places:
        ui = cv2.imread(os.path.join(SRC, kind + ".jpg"))
        img[py:py + ph, px:px + pw] = cv2.resize(ui, (pw, ph), interpolation=cv2.INTER_AREA)
    # floor reflection, very faint
    for kind, px, py, pw, ph in places:
        rh = int(ph * 0.12)
        refl = img[base - rh:base, px:px + pw][::-1].copy()
        fade = np.linspace(0.10, 0.0, rh, dtype=np.float32)[:, None, None]
        img[base:base + rh, px:px + pw] = img[base:base + rh, px:px + pw] * (1 - fade) + refl * fade
    if with_logo:
        lw = int(OW * 0.30)
        with tempfile.TemporaryDirectory() as td:
            p = os.path.join(td, "l.png")
            subprocess.run(["rsvg-convert", "-w", str(lw), LOGO, "-o", p], check=True)
            lg = cv2.imread(p, cv2.IMREAD_UNCHANGED)
        lh = lg.shape[0]
        top_of_row = base - hmax
        lx, ly = (OW - lw) // 2, int(top_of_row / 2 - lh / 2)
        a = lg[..., 3:4].astype(np.float32) / 255.0
        reg = img[ly:ly + lh, lx:lx + lw]
        reg[:] = reg * (1 - a) + lg[..., :3].astype(np.float32) * a
    return np.clip(img, 0, 255).astype(np.uint8)

cv2.imwrite(os.path.join(OUTD, "showcase_row.png"), render(0.92, OH * 0.5, False))
cv2.imwrite(os.path.join(OUTD, "showcase_row_logo.png"), render(0.90, OH * 0.585, True))
print("ok")
