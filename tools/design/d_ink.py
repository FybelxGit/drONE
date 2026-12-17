# Concept D  "ABDRUCK"  - mirrored ink blot (Rorschach) on paper, torn into dark moss below
import sys; import os; sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from common import *

TEAR = 468        # logical y of the torn edge between paper and moss

def plate(seed=12, level=0.5, splash=0.0, moss_up=0.0, bottom=True):
    rng = np.random.default_rng(seed)
    paper = np.full((H, W, 3), 246, np.float32) - noise(H, W, 6, seed, 2)[..., None] * 8
    # ---- ink: marbled, mirrored left/right
    hw = W // 2
    n1 = noise(H, hw, 120, seed + 1, 5); n2 = noise(H, hw, 40, seed + 2, 4); n3 = noise(H, hw, 12, seed + 3, 3)
    field = n1 * 0.6 + n2 * 0.3 + n3 * 0.1
    yy = np.linspace(0, 1, H, dtype=np.float32)[:, None]; xx = np.linspace(0, 1, hw, dtype=np.float32)[None, :]
    # threshold rises away from the centre (instead of fading), so the ink stays crisp black everywhere
    d = np.sqrt((xx / 0.55) ** 2 + ((yy - 0.27) / 0.30) ** 2)
    thr = 0.53 + 0.06 * (0.5 - level) + 0.10 * np.clip(d - 0.4, 0, 2)
    xr = np.linspace(0, 1, hw, dtype=np.float32)[None, :]          # distance from the axis (0..1 of half width)
    thr = thr + 0.4 * np.clip((0.075 - yy) * 30, 0, 1) * np.clip((xr - 0.32) * 8, 0, 1)      # clean top bar for the keys
    thr = thr + 0.35 * np.clip((xr - 0.50) * 5, 0, 1) * np.clip((0.62 - yy) * 6, 0, 1)   # clean paper behind the columns
    blot = np.clip((field - thr) * 60, 0, 1)
    marb = np.abs(np.sin(field * 46.0 + n2 * 11))
    lines = np.clip((0.10 - marb) * 25, 0, 1) * np.clip((field - thr + 0.07) * 30, 0, 1)
    speck = (n3 > 0.78) * np.clip((field - thr + 0.05) * 20, 0, 1)
    ink = np.clip(blot + lines + speck, 0, 1)
    ink = np.concatenate([ink[:, ::-1], ink], 1)[:, :W]
    if ink.shape[1] < W: ink = np.pad(ink, ((0, 0), (0, W - ink.shape[1])))
    # keep the knob columns clean: paper there
    xf = np.linspace(-1, 1, W, dtype=np.float32)[None, :]
    if splash > 0:    # transients throw mirrored droplets outward
        r2 = np.random.default_rng(seed + 99); dm = np.zeros((H, hw), np.float32)
        for _ in range(int(60 * splash)):
            a = r2.uniform(-1.4, 1.4); dist = r2.uniform(0.18, 0.42) * W * (0.6 + 0.6 * splash)
            x = int(abs(math.cos(a)) * dist * 0.9); y = int(0.27 * H + math.sin(a) * dist * 0.6)
            cv2.circle(dm, (x, y), int(r2.uniform(1, 6) * S), 1.0, -1, cv2.LINE_AA)
        dm *= np.clip((0.6 - yy) * 8, 0, 1)
        ink = np.maximum(ink, np.concatenate([dm[:, ::-1], dm], 1)[:, :W] if True else dm)
    ink = cv2.GaussianBlur(ink, (0, 0), 0.6)
    img = paper * (1 - ink[..., None]) + np.array([18, 20, 18], np.float32) * ink[..., None]
    # ---- moss below a torn edge
    m1 = noise(H, W, 5, seed + 5, 3); m2 = noise(H, W, 30, seed + 6, 4); m3 = noise(H, W, 200, seed + 7, 3)
    moss = np.array([34, 74, 46], np.float32) * (0.45 + 0.9 * m1[..., None]) * (0.55 + 0.7 * m2[..., None])
    moss = moss * (0.7 + 0.5 * m3[..., None])
    # mirrored ink continues into the moss
    mink = np.clip((np.abs(np.sin(field * 22)) < 0.12) * 1.0, 0, 1) * np.clip((n2 - 0.4) * 6, 0, 1)
    mink = np.concatenate([mink[:, ::-1], mink], 1)[:, :W]
    if mink.shape[1] < W: mink = np.pad(mink, ((0, 0), (0, W - mink.shape[1])))
    moss = moss * (1 - 0.8 * mink[..., None])
    xs = np.arange(W, dtype=np.float32)
    edge = (TEAR - 40 * moss_up) * S + (noise(1, W, 60, seed + 8, 5)[0] - 0.5) * 26 * S + (noise(1, W, 6, seed + 9, 2)[0] - 0.5) * 6 * S
    ys = np.arange(H, dtype=np.float32)[:, None]
    m = np.clip((ys - edge[None, :]) / 2.0, 0, 1)
    # the moss fades upward into the paper with a misty band before the tear (like the photo bleeding through)
    bleed = np.clip(1 - (edge[None, :] - ys) / (70 * S), 0, 1) * (ys < edge[None, :]) * 0.35 * m3
    img = img * (1 - bleed[..., None]) + moss * bleed[..., None]
    img = img * (1 - m[..., None]) + moss * m[..., None]
    # paper fibres along the tear
    fib = ((ys - edge[None, :]) > -3 * S) & ((ys - edge[None, :]) < 2 * S) & (noise(H, W, 3, seed + 10, 1) > 0.45)
    img[fib] = img[fib] * 0.3 + 236 * 0.7
    # bottom torn edge to white, like the scan
    bot = (H - 10 * S) + (noise(1, W, 40, seed + 11, 4)[0] - 0.5) * 16 * S
    mb = np.clip((ys - bot[None, :]) / 2, 0, 1) * (1.0 if bottom else 0.0)
    img = img * (1 - mb[..., None]) + 246 * mb[..., None]
    img += rng.standard_normal((H, W, 1)).astype(np.float32) * 2.0
    return np.clip(img, 0, 255).astype(np.uint8)

K = (0.07, 0.08, 0.07, 1); KD = (0.07, 0.08, 0.07, 0.6); P = (0.96, 0.96, 0.95, 1); PD = (0.96, 0.96, 0.95, 0.68)
PAPER_SET = [K, KD, P]     # ink, dim ink, paper on the sheet (swapped by the dark skin)

def ink_disc(c, x, y, r, seed, col):
    rng = random.Random(seed)
    c.new_path()
    n = 48
    for i in range(n + 1):
        a = 2 * math.pi * i / n
        rr = r * (1 + 0.05 * math.sin(a * 3 + seed) + rng.uniform(-0.03, 0.03))
        (c.move_to if i == 0 else c.line_to)(x + math.cos(a) * rr, y + math.sin(a) * rr)
    c.close_path(); c.set_source_rgba(*col); c.fill()

def knob(c, x, y, r, name, val, v, seed, on_paper=True):
    a0, a1 = math.radians(135), math.radians(405)
    fg, fgd, bg = tuple(PAPER_SET) if on_paper else (P, PD, K)
    ink_disc(c, x, y, r, seed, fg)
    ang = a0 + (a1 - a0) * v
    c.new_path(); c.set_line_width(1.6); c.set_source_rgba(*bg)
    c.move_to(x + math.cos(ang) * r * 0.2, y + math.sin(ang) * r * 0.2); c.line_to(x + math.cos(ang) * r * 0.85, y + math.sin(ang) * r * 0.85); c.stroke()
    # value: a row of tick marks outside, filled up to the value
    for i in range(21):
        t = i / 20; a = a0 + (a1 - a0) * t
        c.new_path(); c.set_line_width(1.0)
        c.set_source_rgba(*(fg if t <= v else fgd[:3] + (0.25,)))
        c.move_to(x + math.cos(a) * (r + 3), y + math.sin(a) * (r + 3)); c.line_to(x + math.cos(a) * (r + (7 if t <= v else 5)), y + math.sin(a) * (r + (7 if t <= v else 5))); c.stroke()
    text(c, name, x, y + r + 21, 9.5, "Inter", fg, "center", bold=True, track=0.8)
    text(c, val, x, y + r + 33, 9.5, "Inter", fg[:3] + (0.75 if on_paper else 0.9,), "center")

def render(**kw):
    img = plate(**kw)
    surf, c = ctx_on(img)
    # logo: drONE set tight, with a mirrored "O" blot mark
    ink_disc(c, 30, 28, 11, 3, K)
    c.new_path(); c.set_source_rgba(*P); c.arc(30, 28, 4, 0, 2 * math.pi); c.fill()
    text(c, "drONE", 48, 34, 17, "Inter Display", K, bold=True)
    text(c, PRESET[0], 480, 30, 18, "Cardo", K, "center", slant=True)
    text(c, "PADS  412 / 1014", 480, 44, 7.5, "Inter", KD, "center", bold=True, track=1.6)
    for i, k in enumerate(["dice", "lock", "undo", "redo", "AB", "stop", "save"]):
        if k == "AB": text(c, "A/B", 700 + i * 34, 31, 10, "Inter", K, "center", bold=True)
        else: icon(c, k, 700 + i * 34, 27, 12, K, 1.2)
    # columns on paper
    for col, (title, ks, x0) in enumerate((("SOURCE", SOURCE, 40), ("TEXTURE", TEXTURE, 752))):
        text(c, title, x0 + 84, 82, 9, "Inter", K, "center", bold=True, track=3)
        text(c, "i" if col == 0 else "ii", x0 + 84, 96, 10, "Cardo", KD, "center", slant=True)
        for i, (n, val, v) in enumerate(ks):
            knob(c, x0 + 38 + (i % 2) * 92, 140 + (i // 2) * 104, 17, n, val, v, 40 + col * 10 + i)
    # ONE sits at the bottom of the blot, on paper
    c.new_path(); c.arc(480, 396, 34, 0, 2 * math.pi); c.set_source_rgba(*P); c.fill()
    knob(c, 480, 396, 22, "ONE", "", .64, 7)
    c.new_path(); c.rectangle(440, 426, 80, 22); c.set_source_rgba(*P); c.fill()
    text(c, "ONE", 480, 438, 8.5, "Inter", K, "center", bold=True, track=0.8); text(c, "0.64", 480, 448, 9.5, "Cardo", KD, "center", slant=True)
    c.new_path(); c.rectangle(392, 14, 176, 38); c.set_source_rgba(*P); c.fill()
    text(c, PRESET[0], 480, 30, 18, "Cardo", K, "center", slant=True)
    text(c, "PADS  412 / 1014", 480, 44, 7.5, "Inter", KD, "center", bold=True, track=1.6)
    # lower half on moss: page index, deck, keyboard in pale paper colour
    # page index: two rows on a torn paper strip, active page inverted
    c.new_path(); c.rectangle(18, 482, 924, 40); c.set_source_rgba(*P[:3], 0.94); c.fill()
    x = 30
    for i, p in enumerate(PAGES):
        act = p == "GRAIN"; row = i // 10
        if i == 10: x = 30
        wdt = text_width(c, p, 8.6, "Inter", track=0.8)
        if act:
            c.new_path(); c.rectangle(x - 6, 485 + row * 18, wdt + 12, 15); c.set_source_rgba(*K); c.fill()
        text(c, p, x, 496 + row * 18, 8.6, "Inter", P if act else K, bold=True, track=0.8)
        x += wdt + 24
    text(c, "GRAIN", 26, 552, 16, "Inter Display", P, bold=True)
    text(c, "the cloud of small pieces", 26, 567, 10, "Cardo", PD, slant=True)
    icon(c, "lock", 32, 588, 13, P, 1.2); icon(c, "copy", 54, 589, 13, P, 1.2)
    for i, (n, val, v) in enumerate(DECK):
        knob(c, 236 + i * 100, 580, 18, n, val, v, 60 + i, on_paper=False)
    # keyboard: paper keys torn out of the moss
    kx, ky, kw, kh = 24, 668, 912, 92
    wh, bl = keyboard_keys(kx, kw)
    for i, (x, w) in enumerate(wh):
        c.new_path(); c.rectangle(x + 0.8, ky, w - 1.6, kh)
        c.set_source_rgba(*(P if i not in (14, 16, 18) else (0.62, 0.74, 0.60, 1))); c.fill()
    for x, w in bl:
        c.new_path(); c.rectangle(x, ky, w, kh * 0.6); c.set_source_rgba(*K); c.fill()
    text(c, "Size \u2014 length of each grain. Short grains shimmer, long grains smear into a cloud.", 26, 780, 9.5, "Cardo", P, slant=True)
    text(c, "VOICES 4/8   LIMIT \u25cb   CPU 12%", 934, 780, 7.5, "Inter", PD, "right", bold=True, track=1)
    return to_bgr(surf)

if __name__ == "__main__":
    cv2.imwrite("/tmp/des/D2_abdruck.png", render())
