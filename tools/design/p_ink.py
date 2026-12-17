# The sound's own print: a mirrored ink pattern derived from the sound's settings (idea 1).
#   bright  (tone / filter / overtones)  -> ragged, fibrous edges vs. soft round lobes
#   space   (reverb / echo)              -> spatter droplets and ink bleeding out
#   grain   (grain size)                 -> many small islands vs. few large masses
#   harmony (harmony / shimmer voices)   -> echoed contour lines inside, layered
#   release (release / tail)             -> the print runs downward in drips
# The preset name only seeds the fine randomness, so similar sounds look alike.
import os, sys, zlib; sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from common import *

CAT_INK = {   # BGR ink per category (idea 4) - all still read as black
    "Pads": (40, 22, 16), "Textures": (22, 34, 20), "Lo-Fi": (20, 30, 46), "Bells": (40, 20, 30),
    "Bass": (16, 16, 18), "Guitar": (22, 28, 38), "Voices": (34, 22, 30), "Rhythmic": (18, 20, 34), "Mine": (16, 16, 18)}

PRESETS = [  # name, category, (bright, space, grain, harmony, release)
    ("Mire Light", "Pads", (0.45, 0.55, 0.55, 0.40, 0.55)), ("Peat Choir", "Pads", (0.30, 0.70, 0.40, 0.75, 0.60)),
    ("Lichen Hours", "Pads", (0.60, 0.35, 0.30, 0.30, 0.40)), ("Moor Lantern", "Pads", (0.40, 0.60, 0.60, 0.50, 0.70)),
    ("Slow Fern", "Pads", (0.25, 0.40, 0.80, 0.20, 0.80)), ("Cold Hearth", "Pads", (0.50, 0.30, 0.50, 0.60, 0.35)),
    ("Bog Psalm", "Pads", (0.35, 0.80, 0.45, 0.85, 0.75)), ("Silt Hymn", "Pads", (0.20, 0.50, 0.70, 0.55, 0.50)),
    ("Glass Rain", "Bells", (0.90, 0.55, 0.20, 0.45, 0.30)), ("Tin Chapel", "Bells", (0.80, 0.75, 0.30, 0.70, 0.45)),
    ("Worn Reel", "Lo-Fi", (0.30, 0.25, 0.55, 0.15, 0.40)), ("Dust Tape", "Lo-Fi", (0.55, 0.20, 0.35, 0.10, 0.30)),
    ("Root Hum", "Bass", (0.10, 0.20, 0.85, 0.10, 0.45)), ("Peat Floor", "Bass", (0.15, 0.30, 0.75, 0.25, 0.60)),
    ("Spore Field", "Textures", (0.75, 0.65, 0.10, 0.35, 0.50)), ("Bark Static", "Textures", (0.85, 0.30, 0.25, 0.20, 0.35))]
BY_NAME = {p[0]: p for p in PRESETS}

def seed_of(name): return zlib.crc32(name.encode()) % 997 + 3

def _noise(h, w, scale, seed, octaves):
    return noise(h, w, max(2.0, scale), seed, octaves)

def ink_print(params, seed, w, h, live=0.0):
    """alpha (h x w, float 0..1). live = 0..1 extra breathing (sound level) on top of the stored print"""
    b, s, g, hm, r = params
    hw = w // 2 + 1
    rng = np.random.default_rng(seed)
    sc = (0.10 + 0.30 * g) * h                                   # big grain -> big masses
    n1 = _noise(h, hw, sc, seed, 4); n2 = _noise(h, hw, sc / 3, seed + 1, 3); n3 = _noise(h, hw, 0.012 * h + 1, seed + 2, 2)
    field = 0.66 * n1 + 0.28 * n2 + (0.02 + 0.22 * b) * (n3 - 0.5)
    if b < 0.5: field = cv2.GaussianBlur(field, (0, 0), (0.5 - b) * 0.02 * h + 0.1)
    yy = np.linspace(0, 1, h, dtype=np.float32)[:, None]; xx = np.linspace(0, 1, hw, dtype=np.float32)[None, :]
    yc = 0.42
    ys = np.where(yy > yc, (yy - yc) / (0.36 * (1 + 1.6 * r)), (yy - yc) / 0.36)   # release stretches it downward
    env = np.exp(-(xx / 0.52) ** 2 - ys ** 2)
    edge = np.clip((np.sqrt((xx / 0.92) ** 2 + ((yy - 0.47) / 0.47) ** 2) - 0.85) * 6, 0, 1)   # keep a paper margin
    score = field + 0.30 * env - 0.6 * edge
    cov = 0.20 + 0.06 * (1 - g) + 0.04 * live                       # how much of the area is ink
    t0 = np.quantile(score, 1 - cov)
    thr = t0 - 0.30 * env + 0.6 * edge
    ink = np.clip((field - thr) * 60, 0, 1)
    if hm > 0.05:   # harmony: echoed contours around the print
        k = 14 + 34 * hm
        fs = cv2.GaussianBlur(field, (0, 0), 0.006 * h + 0.5)
        lines = (np.abs(np.sin((fs - thr) * k * math.pi)) < 0.16 * hm + 0.04) * (fs > thr - 0.05 - 0.16 * hm) * (fs < thr)
        ink = np.maximum(ink, lines.astype(np.float32) * 0.95)
    m = np.zeros((h, hw), np.float32)
    if s > 0.05:    # space: spatter
        cnt = int(6 + 260 * s * s)
        ys_, xs_ = np.nonzero(ink > 0.5)
        if len(xs_):
            for _ in range(cnt):
                i = rng.integers(len(xs_)); a = rng.uniform(-math.pi, math.pi); d = rng.uniform(0.02, 0.04 + 0.34 * s) * h
                x = int(xs_[i] + math.cos(a) * d); y = int(ys_[i] + math.sin(a) * d * 0.8)
                rad = max(1, int(rng.uniform(0.002, 0.008 + 0.006 * s) * h))
                cv2.circle(m, (x, y), rad, 1.0, -1, cv2.LINE_AA)
    if r > 0.3:     # release: drips from the lower edges
        low = np.nonzero((ink[1:] < 0.5) & (ink[:-1] >= 0.5))
        if len(low[0]):
            for _ in range(int(2 + 30 * (r - 0.3))):
                i = rng.integers(len(low[0])); x, y = low[1][i], low[0][i]
                L = rng.uniform(0.04, 0.06 + 0.28 * (r - 0.3)) * h; wd = max(1.0, 0.009 * h)
                for k in range(int(L)):                     # tapered, slightly wandering run of ink
                    t = k / max(1, L); xx_ = x + 1.5 * math.sin(t * 3 + i)
                    cv2.circle(m, (int(xx_), int(y + k)), max(1, int(wd * (1 - 0.7 * t))), 1.0, -1, cv2.LINE_AA)
    ink = np.maximum(ink, m)
    if s > 0.4:   # wet bleed into the paper
        ink = np.maximum(ink, cv2.GaussianBlur(ink, (0, 0), 0.01 * h * s) * 0.45 * s)
    full = np.concatenate([ink[:, ::-1], ink[:, 1:]], 1)[:, :w]
    if full.shape[1] < w: full = np.pad(full, ((0, 0), (0, w - full.shape[1])))
    return cv2.GaussianBlur(full, (0, 0), 0.5)

def draw_alpha(c, a, x, y, col_bgr=(18, 18, 20)):
    hgt, wid = a.shape
    img = np.zeros((hgt, wid, 4), np.uint8)
    for k in range(3): img[..., k] = (col_bgr[k] * a).astype(np.uint8)
    img[..., 3] = (a * 255).astype(np.uint8)
    surf = cairo.ImageSurface(cairo.FORMAT_ARGB32, wid, hgt)
    buf = np.ndarray((hgt, surf.get_stride() // 4, 4), np.uint8, buffer=surf.get_data()); buf[:, :wid] = img; surf.mark_dirty()
    c.save(); c.translate(x, y); c.scale(1 / S, 1 / S); c.set_source_surface(surf, 0, 0); c.paint(); c.restore()

def thumb(name, w, h):
    n, cat, prm = BY_NAME[name]
    return ink_print(prm, seed_of(n), int(w * S), int(h * S)), CAT_INK[cat]
