# Preview picture of the drONE Ink Series: day and night in one picture.
# White paper on the left, black paper on the right, torn apart in the middle; one mirrored print across the tear
# (black ink on the day side, light ink on the night side), moss along the bottom, the four plug-ins in their skins.
#   python3 ink_preview.py <shots dir (drone_snapshot SERIES=1 SCALE=2)> <out file without extension>
import os, sys, math
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
os.environ.setdefault("DRONE_S", "2")
import numpy as np, cv2
import cairocffi as cairo
import common, d3_deep, d_ink
from p_ink import ink_print

CW, CH = 3840, 2160
SEAM = 1920
rng = np.random.default_rng(7)

def smooth_noise(n, scale, seed, oct=4):
    r = np.random.default_rng(seed); out = np.zeros(n, np.float32); amp = 1.0; tot = 0
    for o in range(oct):
        k = max(2, int(n / scale * 2 ** o)); v = r.random(k).astype(np.float32)
        out += np.interp(np.linspace(0, k - 1, n), np.arange(k), v) * amp; tot += amp; amp *= 0.5
    return out / tot

def paper(night):
    """paper + moss texture from the panel renderer, stretched over the whole picture"""
    if night: d_ink.PAPER_SET[:] = [(0.92, 0.92, 0.90, 1), (0.92, 0.92, 0.90, 0.62), (0.10, 0.10, 0.10, 1)]
    else: d_ink.PAPER_SET[:] = [d_ink.K, d_ink.KD, d_ink.P]
    dk = ((22, 24, 25), (232, 230, 226)) if night else None
    img = d3_deep.render(dark=dk, seed=31 if night else 12, level=-20, bottom=False, moss_up=-3.0, pre=None, ferns=False,
                         ghost=False, fluff=False, edge_line=False, ui=lambda c: None, shapes=[])
    S = common.S
    p = img[int(30 * S):int(420 * S), int(20 * S):int(940 * S)]           # paper only
    return cv2.resize(p, (CW, CH), interpolation=cv2.INTER_CUBIC).astype(np.float32)

def moss(night=False):
    """the glitched grass of the lower half of the plug-ins (white paper; black at night)"""
    import glitch_grass
    S = common.S
    f = glitch_grass.field(top=0.0, night=night, seed=9)
    m = f[int(420 * S):int(800 * S), :]
    return cv2.resize(m, (CW, int(CW * m.shape[0] / m.shape[1])), interpolation=cv2.INTER_CUBIC).astype(np.float32)

def shade(alpha, ink, light):
    """the print with depth, as in the plug-in: shadow, lit body, glossy rims"""
    a = alpha.astype(np.float32)
    k = a.shape[0] / 330.0
    edge = cv2.GaussianBlur(a, (0, 0), 1.6 * k + 0.6); dome = cv2.GaussianBlur(a, (0, 0), 9 * k + 2)
    gdx = cv2.Sobel(dome, cv2.CV_32F, 1, 0, ksize=3) / 8 * 2 * (9 * k + 2) * 1.4
    gdy = cv2.Sobel(dome, cv2.CV_32F, 0, 1, ksize=3) / 8 * 2 * (9 * k + 2) * 1.4
    gex = cv2.Sobel(edge, cv2.CV_32F, 1, 0, ksize=3) / 8 * 2 * (1.6 * k + 0.6) * 1.6
    gey = cv2.Sobel(edge, cv2.CV_32F, 0, 1, ksize=3) / 8 * 2 * (1.6 * k + 0.6) * 1.6
    lx, ly = -0.55, -0.83
    diffuse = np.clip(0.42 - 0.9 * (gdx * lx + gdy * ly) + 0.18 * dome, 0, 1)
    ink = np.array(ink, np.float32)
    deep = ink * (0.8 if light else 0.35); lit = np.array([255, 255, 255], np.float32) if light else np.minimum(255, ink + (255 - ink) * 0.45)
    c = deep + (ink - deep) * np.clip(diffuse * 1.6, 0, 1)[..., None]
    t = np.clip((diffuse - 0.62) * 1.3, 0, 1)[..., None]; c = c + (lit - c) * t
    facing = -(gex * lx + gey * ly); band = np.clip(edge * (1 - edge) * 4, 0, 1)
    spec = np.clip(np.minimum(np.clip(facing, 0, 1) ** 2 * band * 1.1, 0.85), 0, 1)[..., None]
    c = c + (255 - c) * spec
    dark = np.clip(np.minimum(-facing * band * 0.9, 0.7), 0, 1)[..., None]
    c = c + (deep * (0.85 if light else 0.5) - c) * dark
    sh = cv2.GaussianBlur(a, (0, 0), 5 * k + 1.5)
    M = np.float32([[1, 0, 3.5 * k], [0, 1, 6 * k]]); sh = cv2.warpAffine(sh, M, (a.shape[1], a.shape[0]))
    return c, a, sh

def place(canvas, img, x, y, w, angle=0.0, shadow=0.5):
    """a plug-in screenshot lying on the paper, slightly turned, with a soft shadow"""
    h = int(img.shape[0] * w / img.shape[1])
    im = cv2.resize(img, (w, h), interpolation=cv2.INTER_AREA).astype(np.float32)
    pad = 120
    big = np.zeros((h + 2 * pad, w + 2 * pad, 3), np.float32); big[pad:pad + h, pad:pad + w] = im
    al = np.zeros((h + 2 * pad, w + 2 * pad), np.float32); al[pad:pad + h, pad:pad + w] = 1
    M = cv2.getRotationMatrix2D(((w + 2 * pad) / 2, (h + 2 * pad) / 2), angle, 1.0)
    big = cv2.warpAffine(big, M, (w + 2 * pad, h + 2 * pad), flags=cv2.INTER_CUBIC)
    al = cv2.warpAffine(al, M, (w + 2 * pad, h + 2 * pad), flags=cv2.INTER_LINEAR)
    sh = cv2.GaussianBlur(al, (0, 0), 26); sh = np.roll(np.roll(sh, 30, 0), 14, 1)
    x0, y0 = x - pad, y - pad
    ys, xs = slice(max(0, y0), min(CH, y0 + big.shape[0])), slice(max(0, x0), min(CW, x0 + big.shape[1]))
    by, bx = slice(ys.start - y0, ys.stop - y0), slice(xs.start - x0, xs.stop - x0)
    region = canvas[ys, xs]
    region *= (1 - shadow * sh[by, bx])[..., None]
    a = al[by, bx][..., None]
    canvas[ys, xs] = region * (1 - a) + big[by, bx] * a

def text(surf_img, s, x, y, size, col, weight="bold", anchor="left", track=0.0, alpha=1.0):
    h, w = surf_img.shape[:2]
    surf = cairo.ImageSurface(cairo.FORMAT_A8, w, h); c = cairo.Context(surf)
    c.select_font_face("Inter", cairo.FONT_SLANT_NORMAL, cairo.FONT_WEIGHT_BOLD if weight == "bold" else cairo.FONT_WEIGHT_NORMAL)
    c.set_font_size(size)
    if track:
        widths = [c.text_extents(ch)[4] + track for ch in s]; total = sum(widths) - track
    else:
        total = c.text_extents(s)[4]
    x0 = x - total if anchor == "right" else (x - total / 2 if anchor == "center" else x)
    c.set_source_rgba(1, 1, 1, 1)
    if track:
        xx = x0
        for ch, wd in zip(s, widths): c.move_to(xx, y); c.show_text(ch); xx += wd
    else:
        c.move_to(x0, y); c.show_text(s)
    surf.flush()
    m = np.ndarray((h, surf.get_stride()), np.uint8, buffer=surf.get_data())[:, :w].astype(np.float32)[..., None] / 255 * alpha
    surf_img[:] = surf_img * (1 - m) + np.array(col, np.float32) * m
    return total

def logo(canvas, x, y, h, ink, paper_col):
    """the Ink logo: a round blot with a hole for an eye (the paper shows through), then drONE"""
    cx, cy = x + h / 2, y + h / 2
    yy, xx = np.mgrid[0:CH, 0:CW].astype(np.float32)
    a = np.arctan2(xx - cx, -(yy - cy))
    r = h / 2 * (1 + 0.045 * np.sin(a * 3 + 1.3) + 0.025 * np.sin(a * 7 + 0.4))
    d = np.sqrt((xx - cx) ** 2 + (yy - cy) ** 2)
    m = np.clip(r - d + 0.5, 0, 1)
    eye = np.clip(h * 0.15 - np.sqrt((xx - cx + h * 0.06) ** 2 + (yy - cy + h * 0.07) ** 2) + 0.5, 0, 1)
    m = m * (1 - eye)                                               # the eye is a hole, not a painted dot
    canvas[:] = canvas * (1 - m[..., None]) + np.array(ink, np.float32) * m[..., None]
    return text(canvas, "drONE", x + h * 1.28, y + h * 0.86, h * 0.95, ink)

def splash(cx, cy, r, seed, shape):
    rs = np.random.default_rng(seed)
    H, W = shape
    yy, xx = np.mgrid[0:H, 0:W].astype(np.float32)
    d = np.sqrt((xx - cx) ** 2 + ((yy - cy) * 1.1) ** 2) / r
    n = common.noise(H, W, r * 0.9, seed, 3)
    m = np.clip((1.0 - d + (n - 0.5) * 0.9) * 10, 0, 1)
    for k in range(int(14 + rs.random() * 12)):
        ang = rs.random() * 6.283; t = rs.random(); dist = r * (1.15 + 1.6 * t); rr = max(1.5, r * (0.16 - 0.11 * t) * (0.6 + 0.6 * rs.random()))
        px, py = cx + np.cos(ang) * dist, cy + np.sin(ang) * dist * 0.85
        m = np.maximum(m, np.clip(rr - np.sqrt((xx - px) ** 2 + (yy - py) ** 2) + 0.5, 0, 1))
    return m

def put_ink(canvas, alpha, x0, y0, day_ink, night_ink, seam_x, blur=0.0, strength=1.0):
    """ink on both papers: dark ink left of the tear, light ink right of it"""
    h, w = alpha.shape
    if blur: alpha = cv2.GaussianBlur(alpha, (0, 0), blur)
    for light, ink in ((False, day_ink), (True, night_ink)):
        c, a, sh = shade(alpha, ink, light)
        side = (np.arange(w)[None, :] + x0 >= seam_x[y0:y0 + h, None]) if light else (np.arange(w)[None, :] + x0 < seam_x[y0:y0 + h, None])
        side = side.astype(np.float32)
        reg = canvas[y0:y0 + h, x0:x0 + w]
        reg *= (1 - (0.30 if not light else 0.45) * sh * side * strength)[..., None]
        aa = (a * side * strength)[..., None]
        reg[:] = reg * (1 - aa) + c * aa

def main(shots, out):
    load = lambda n: cv2.imread(os.path.join(shots, f"series_ink_{n}.png"))
    day_syn, night_fx, day_lite, night_lite = load("day_synth"), load("night_fx"), load("day_lite"), load("night_fx_lite")
    canvas = paper(False)
    dark = paper(True)
    # the tear between day and night: the night paper lies on top
    seam = SEAM + (smooth_noise(CH, 300, 3) - 0.5) * 140 + (smooth_noise(CH, 18, 4, 2) - 0.5) * 14
    xs = np.arange(CW, dtype=np.float32)[None, :]
    on_night = np.clip(xs - seam[:, None] + 0.5, 0, 1)
    fibre = np.clip(1 - np.abs(xs - seam[:, None] + 3) / 3.5, 0, 1) * (0.5 + 0.5 * common.noise(CH, CW, 6, 9, 2))
    shadow = np.clip((seam[:, None] - xs) / 26, 0, 1) * np.exp(-np.clip(seam[:, None] - xs, 0, None) / 22)
    canvas = canvas * (1 - 0.35 * shadow[..., None])
    canvas = canvas * (1 - on_night[..., None]) + dark * on_night[..., None]
    canvas = canvas + (np.array([215, 214, 208], np.float32) - canvas) * (fibre * 0.8)[..., None]
    # out of focus stains behind everything (depth)
    st = np.zeros((CH, CW), np.float32)
    for (sx, sy, sr, sd) in ((420, 380, 70, 1), (1500, 1880, 60, 2), (2600, 300, 80, 3), (3450, 1720, 66, 4), (980, 1950, 40, 5), (3100, 1950, 44, 6)):
        st = np.maximum(st, splash(sx, sy, sr, sd, (CH, CW)))
    st = cv2.GaussianBlur(st, (0, 0), 9)
    left = (xs < seam[:, None]).astype(np.float32)
    canvas = canvas * (1 - (0.22 * st * left)[..., None]) + np.array([20, 20, 22], np.float32) * (0.22 * st * left)[..., None]
    canvas = canvas + (np.array([225, 224, 220], np.float32) - canvas) * (0.16 * st * (1 - left))[..., None]
    # the print across the tear: mirrored around it, like folded paper
    pw, ph = 1320, 690
    alpha = ink_print((0.62, 0.62, 0.55, 0.45, 0.75), 4242, pw, ph)
    put_ink(canvas, alpha, SEAM - pw // 2, 110, (44, 28, 18), (232, 230, 226), seam)
    # moss along the bottom, under a torn paper edge
    ms = moss(False)
    msn = moss(True)
    edge_y = 1990 + (smooth_noise(CW, 60, 11, 3) - 0.5) * 34
    ys = np.arange(CH, dtype=np.float32)[:, None]
    mm = np.clip(ys - edge_y[None, :] + 0.5, 0, 1)
    msh = np.exp(-np.clip(ys - edge_y[None, :], 0, None) / 14) * mm
    m_full = np.zeros_like(canvas)
    m_full[1900:] = ms[:CH - 1900] * (1 - on_night[1900:, :, None]) + msn[:CH - 1900] * on_night[1900:, :, None]
    canvas = canvas * (1 - mm[..., None]) + m_full * (1 - 0.25 * msh[..., None]) * mm[..., None]
    lip = np.clip(1 - np.abs(ys - edge_y[None, :] + 2) / 2.5, 0, 1)
    canvas = canvas + (np.array([230, 230, 226], np.float32) - canvas) * (0.7 * lip)[..., None]
    # the plug-ins: day on the white paper, night on the black paper, the Lite versions meeting at the tear
    place(canvas, day_syn, 150, 820, 1380, angle=1.2, shadow=0.55)
    place(canvas, night_fx, 2330, 880, 1380, angle=-1.2, shadow=0.75)
    place(canvas, day_lite, 1330, 1480, 600, angle=-2.5, shadow=0.55)
    place(canvas, night_lite, 1930, 1510, 600, angle=2.5, shadow=0.75)
    # sharp splashes in front
    for (sx, sy, sr, sd) in ((150, 2040, 34, 21), (1700, 760, 22, 22), (3600, 2010, 40, 23), (3720, 700, 24, 24), (1120, 650, 18, 25)):
        sp = splash(sx, sy, sr, sd, (CH, CW))
        y0, y1, x0, x1 = max(0, sy - 4 * sr), min(CH, sy + 4 * sr), max(0, sx - 4 * sr), min(CW, sx + 4 * sr)
        put_ink(canvas, sp[y0:y1, x0:x1].copy(), x0, y0, (24, 22, 20), (232, 230, 226), seam)
    # logo and words: black on the day side, white on the night side
    logo(canvas, 170, 160, 120, (20, 20, 18), (242, 242, 240))
    text(canvas, "INK SERIES", 176, 370, 46, (20, 20, 18), track=16)
    text(canvas, "DAY", 176, 440, 30, (20, 20, 18), weight="normal", track=10, alpha=0.75)
    text(canvas, "NIGHT", 3670, 440, 30, (232, 230, 226), weight="normal", track=10, alpha=0.75, anchor="right")
    text(canvas, "every preset prints its own sound", 3670, 236, 44, (232, 230, 226), weight="normal", anchor="right")
    text(canvas, "drONE  ·  drONE FX  ·  drONE Lite  ·  drONE FX Lite", 3670, 300, 30, (232, 230, 226), weight="normal", anchor="right", alpha=0.7)
    img = np.clip(canvas, 0, 255).astype(np.uint8)
    cv2.imwrite(out + "_4K.jpg", img, [cv2.IMWRITE_JPEG_QUALITY, 93])
    cv2.imwrite(out + "_1080p.jpg", cv2.resize(img, (1920, 1080), interpolation=cv2.INTER_AREA), [cv2.IMWRITE_JPEG_QUALITY, 92])
    print("wrote", out)

if __name__ == "__main__":
    main(sys.argv[1], sys.argv[2])
