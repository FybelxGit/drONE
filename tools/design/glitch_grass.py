# The lower half of the Ink series: glitched grass on white paper (black paper at night).
# Pieces: hairline grid, line drawings traced from grass, blocks of grass photo (some sliced and shifted),
# pixel-sort streaks (green and chrome) running down, thin grass strands, a column of hex numbers.
# Textures: ambientCG Grass001 / Grass004 / Moss001, CC0 (textures/LICENSE.txt).
import os
import numpy as np, cv2
import cairocffi as cairo
from common import S, W, H, noise

HERE = os.path.dirname(os.path.abspath(__file__))
_tex = {}

def tex(name):
    if name not in _tex:
        img = cv2.imread(os.path.join(HERE, "textures", name + "_1K_Color.jpg")).astype(np.float32)
        # vivid, a little lighter: the grass of the references is fresh green
        hsv = cv2.cvtColor(img.astype(np.uint8), cv2.COLOR_BGR2HSV).astype(np.float32)
        hsv[..., 1] = np.clip(hsv[..., 1] * 1.35, 0, 255); hsv[..., 2] = np.clip(hsv[..., 2] * 1.25 + 10, 0, 255)
        _tex[name] = cv2.cvtColor(hsv.astype(np.uint8), cv2.COLOR_HSV2BGR).astype(np.float32)
    return _tex[name]

def crop(name, w, h, rng, zoom=1.0):
    t = tex(name)
    t = cv2.resize(t, (int(t.shape[1] * zoom), int(t.shape[0] * zoom)), interpolation=cv2.INTER_CUBIC) if zoom != 1.0 else t
    while t.shape[0] < h + 2 or t.shape[1] < w + 2: t = np.tile(t, (2, 2, 1))
    y = rng.integers(0, t.shape[0] - h); x = rng.integers(0, t.shape[1] - w)
    return t[y:y + h, x:x + w].copy()

def blit(img, piece, x, y, alpha=1.0, mask=None):
    h, w = piece.shape[:2]
    x0, y0 = max(0, x), max(0, y); x1, y1 = min(W, x + w), min(H, y + h)
    if x1 <= x0 or y1 <= y0: return
    p = piece[y0 - y:y1 - y, x0 - x:x1 - x]
    a = alpha if mask is None else (mask[y0 - y:y1 - y, x0 - x:x1 - x] * alpha)[..., None]
    img[y0:y1, x0:x1] = img[y0:y1, x0:x1] * (1 - a) + p * a

def lines_overlay(c_fn):
    surf = cairo.ImageSurface(cairo.FORMAT_A8, W, H); c = cairo.Context(surf); c.scale(S, S)
    c_fn(c); surf.flush()
    return np.ndarray((H, surf.get_stride()), np.uint8, buffer=surf.get_data())[:, :W].astype(np.float32) / 255

def field(top, night, seed=3, keep_clear=(), numbers=False):
    """the whole canvas filled with the glitch field; use it below `top` (logical px).
    keep_clear: logical rects where only faint pieces go (controls lie there)"""
    rng = np.random.default_rng(seed)
    ground = np.float32(22 if night else 246)
    linec = np.array([232, 232, 228] if night else [24, 26, 24], np.float32)
    img = np.full((H, W, 3), ground, np.float32)
    img += (noise(H, W, 3 * S, seed + 1, 2)[..., None] - 0.5) * 8          # paper grain
    clear = np.zeros((H, W), np.float32)
    for (x, y, w, h) in keep_clear: clear[int(y * S):int((y + h) * S), int(x * S):int((x + w) * S)] = 1
    clear = cv2.GaussianBlur(clear, (0, 0), 6 * S)
    calm = 1 - 0.55 * clear                                             # pieces fade where controls are

    # 1 hairline grid, like construction lines
    def grid(c):
        c.set_line_width(0.6)
        for _ in range(18):
            x = rng.uniform(0, 960); c.move_to(x, top); c.line_to(x, 800)
        for _ in range(4):
            y = rng.uniform(top + 10, 790); c.move_to(0, y); c.line_to(960, y)
        c.set_source_rgba(1, 1, 1, 1); c.stroke()
    g = lines_overlay(grid)
    img += (linec - img) * (0.22 * g)[..., None]

    # 2 line drawings traced from grass: edge maps in patches
    src = cv2.resize(tex("Grass004"), (W, H), interpolation=cv2.INTER_CUBIC)
    edges = cv2.Canny(cv2.GaussianBlur(src.astype(np.uint8), (0, 0), 2.2), 70, 170).astype(np.float32) / 255
    patch = np.clip((noise(H, W, 70 * S, seed + 2, 3) - 0.62) * 9, 0, 1)
    img += (linec - img) * (0.85 * edges * patch * calm)[..., None]

    def spot(wl, hl):
        """a place for a piece, mostly where no control is (top band, margins)"""
        for _ in range(40):
            x = rng.uniform(-20, 950); y = rng.uniform(top + 2, 792)
            if clear[min(H - 1, int((y + hl / 2) * S)), min(W - 1, max(0, int((x + wl / 2) * S)))] < 0.3 or rng.random() < 0.08: break
        return int(x * S), int(y * S)

    # 3 blocks of grass photo, some sliced and shifted sideways (glitch)
    for k in range(26):
        wl, hl = rng.uniform(24, 130), rng.uniform(10, 44)
        w = int(wl * S); h = int(hl * S)
        x, y = spot(wl, hl)
        piece = crop(rng.choice(["Grass004", "Grass001", "Moss001"]), w, h, rng, zoom=rng.uniform(0.6, 1.4))
        if rng.random() < 0.6:                                         # horizontal slices, shifted
            for _ in range(rng.integers(2, 6)):
                y0 = rng.integers(0, h - 2); hh = rng.integers(2, max(3, h // 4))
                piece[y0:y0 + hh] = np.roll(piece[y0:y0 + hh], rng.integers(-w // 3, w // 3), axis=1)
        a = float(calm[min(H - 1, y + h // 2), min(W - 1, max(0, x + w // 2))])
        blit(img, piece, x, y, alpha=0.95 * a)

    # 4 pixel-sort streaks: one row of grass pulled down into a long smear; some in chrome
    for k in range(12):
        wl = rng.uniform(8, 50)
        w = int(wl * S); L = int(rng.uniform(30, 200) * S)
        x, y = spot(wl, 20)
        row = crop("Grass004", w, 1, rng)[0]
        if rng.random() < 0.45:                                        # chrome: grey, hard contrast bands
            gl = row.mean(axis=1, keepdims=True)
            gl = 128 + 127 * np.sin((gl / 255) * 9 + rng.uniform(0, 6))
            row = np.repeat(gl, 3, axis=1) * np.array([1.0, 1.0, 0.96], np.float32)
        piece = np.repeat(row[None], L, axis=0)
        fade = np.clip(np.linspace(1.2, -0.1, L), 0, 1)[:, None] * np.ones((1, w), np.float32)
        jitter = (rng.random((L, 1)) < 0.06).astype(np.float32) * 0.5
        fade = fade * (1 - jitter)
        a = float(calm[min(H - 1, y + L // 3), min(W - 1, x + w // 2)])
        blit(img, piece, x, y, alpha=0.9 * a, mask=fade)

    # 5 thin grass strands
    def strands(c):
        for k in range(70):
            x = rng.uniform(-10, 970); y = rng.uniform(top + 10, 810)
            ang = rng.uniform(-2.4, -0.7); L = rng.uniform(25, 110); bend = rng.uniform(-0.9, 0.9)
            c.move_to(x, y)
            ex, ey = x + np.cos(ang) * L, y + np.sin(ang) * L
            c.curve_to(x + np.cos(ang) * L * 0.4, y + np.sin(ang) * L * 0.4, ex - bend * 25, ey + 10, ex + bend * 18, ey)
            c.set_line_width(rng.uniform(0.5, 1.3)); c.set_source_rgba(1, 1, 1, rng.uniform(0.4, 0.9)); c.stroke()
    st = lines_overlay(strands)
    green = np.array([40, 190, 110], np.float32)                       # BGR lime
    img += (green - img) * (0.8 * st * calm)[..., None]

    # 6 a column of numbers (as in a hex dump). The plug-ins draw these themselves since they change (InkLife).
    print("glitch field: numbers start at y = %.1f" % (top + 14))
    if not numbers: return np.clip(img, 0, 255)
    def nums(c):
        c.select_font_face("Inter", cairo.FONT_SLANT_NORMAL, cairo.FONT_WEIGHT_NORMAL); c.set_font_size(6.5)
        c.set_source_rgba(1, 1, 1, 1)
        for x in (3.0, 938.0):
            y = top + 14
            while y < 795:
                c.move_to(x, y); c.show_text("%04x" % rng.integers(0, 65535)); y += 8.5
    nm = lines_overlay(nums)
    img += (linec - img) * (0.55 * nm)[..., None]

    return np.clip(img, 0, 255)
