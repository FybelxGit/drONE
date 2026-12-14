"""Tutorial video compositor: the real plugin frames in a clean editorial layout, a moving camera,
an animated cursor with click ripples, highlight rings and a caption column. No voice, only text.
usage: python3 tutorial_comp.py <tutorial_dir> <out_dir> [--still t1,t2,...] [--seg i,j]
"""
import sys, os, json, math, subprocess
import numpy as np, cv2
from PIL import Image, ImageDraw, ImageFont, ImageFilter

SRC, OUT = sys.argv[1], sys.argv[2]
S = json.load(open(os.path.join(SRC, "script.json")))
OW, OH, FPS = 1920, 1080, 30
VP = (48, 56, 1352, 968)            # x, y, w, h of the plugin viewport
COLX = 1440                         # caption column
AMBER = (255, 179, 71)
FL = "/usr/share/fonts/truetype/google-fonts/ofl/firasans/FiraSans-Light.ttf"
FM = "/usr/share/fonts/truetype/google-fonts/ofl/firasans/FiraSans-Medium.ttf"
FR = "/usr/share/fonts/truetype/google-fonts/ofl/firasans/FiraSans-Regular.ttf"
FT = "/usr/share/fonts/truetype/google-fonts/ofl/firasans/FiraSans-Thin.ttf"

def ease(x):
    x = min(1.0, max(0.0, x)); return x * x * (3 - 2 * x)

# ----------------------------------------------------------------------------- static layers
yy, xx = np.mgrid[0:OH, 0:OW].astype(np.float32)
glow = np.exp(-(((xx - 700) / 900.0) ** 2 + ((yy - 480) / 650.0) ** 2))
BG = (np.dstack([14 + 10 * glow, 15 + 11 * glow, 17 + 14 * glow])).astype(np.float32)   # BGR, cool-dark with a soft centre
GRAIN = [np.random.default_rng(i).normal(0, 1.6, (OH // 2, OW // 2)).astype(np.float32) for i in range(6)]

def rgba_layer(draw_fn):
    im = Image.new("RGBA", (OW, OH), (0, 0, 0, 0)); d = ImageDraw.Draw(im); draw_fn(d, im)
    a = np.asarray(im).astype(np.float32)
    return a

def blend(frame, layer, alpha=1.0):
    if alpha <= 0: return
    a = layer[..., 3:4] / 255.0 * alpha
    frame[:] = frame * (1 - a) + layer[..., [2, 1, 0]] * a

def wrap(d, text, font, width):
    words = text.replace("\n", " ").split()
    lines, cur = [], ""
    for w in words:
        t = (cur + " " + w).strip()
        if d.textlength(t, font=font) <= width: cur = t
        else: lines.append(cur); cur = w
    if cur: lines.append(cur)
    return lines

def logo(d, cx, cy, size, col=(238, 232, 218, 255), fx=False):
    fT = ImageFont.truetype(FL, size); fM = ImageFont.truetype(FM, size)
    wdr = d.textlength("dr", font=fT); r = size * 0.27
    wne = sum(d.textlength(c, font=fM) for c in "NE") + size * 0.06
    w = wdr + 6 + 2 * r + 10 + wne + (size * 1.25 if fx else 0)
    x = cx - w / 2; y = cy - size * 0.62
    d.text((x, y), "dr", font=fT, fill=col)
    ox = x + wdr + 6 + r
    d.ellipse([ox - r, cy - r, ox + r, cy + r], outline=col, width=max(2, size // 26))
    d.ellipse([ox - r * .2, cy - r * .2, ox + r * .2, cy + r * .2], fill=col)
    xx2 = ox + r + 10
    for ch in "NE": d.text((xx2, y), ch, font=fM, fill=col); xx2 += d.textlength(ch, font=fM) + size * 0.06
    if fx:
        bx = xx2 + size * 0.15; bw, bh = size * 0.95, size * 0.56
        d.rectangle([bx, cy - bh / 2, bx + bw, cy + bh / 2], outline=col, width=max(2, size // 40))
        f2 = ImageFont.truetype(FM, int(size * 0.38)); tw = d.textlength("FX", font=f2)
        d.text((bx + bw / 2 - tw / 2, cy - size * 0.24), "FX", font=f2, fill=col)

# caption column per step (cached)
_cap = {}
def caption_layer(st):
    key = (st["t0"], st["text"])
    if key in _cap: return _cap[key]
    def dr(d, im):
        fN = ImageFont.truetype(FM, 22); fTi = ImageFont.truetype(FL, 46); fB = ImageFont.truetype(FL, 27)
        x, y = COLX, 230
        d.text((x, y), "%02d" % st["chapter"], font=ImageFont.truetype(FT, 96), fill=AMBER + (255,))
        y += 122
        d.rectangle([x, y, x + 44, y + 3], fill=AMBER + (255,))
        y += 22
        for ln in wrap(d, st["title"].upper(), fTi, 430): d.text((x, y), ln, font=fTi, fill=(240, 236, 226, 255)); y += 56
        y += 18
        for ln in wrap(d, st["text"], fB, 430): d.text((x, y), ln, font=fB, fill=(196, 192, 182, 255)); y += 40
        d.text((x, OH - 92), "drONE  /  TUTORIAL", font=fN, fill=(120, 118, 112, 255))
    _cap[key] = rgba_layer(dr)
    return _cap[key]

FIXED = rgba_layer(lambda d, im: (d.rectangle([COLX - 40, 120, COLX - 39, OH - 120], fill=(255, 255, 255, 28))))

# cursor sprite (arrow) and ripple
def cursor_sprite(scale=1.0):
    im = Image.new("RGBA", (64, 64), (0, 0, 0, 0)); d = ImageDraw.Draw(im)
    pts = [(4, 2), (4, 40), (14, 31), (21, 47), (28, 44), (21, 28), (34, 28)]
    sh = Image.new("RGBA", (64, 64), (0, 0, 0, 0)); ImageDraw.Draw(sh).polygon([(x + 2, y + 3) for x, y in pts], fill=(0, 0, 0, 150))
    sh = sh.filter(ImageFilter.GaussianBlur(2.5))
    im = Image.alpha_composite(sh, im); d = ImageDraw.Draw(im)
    d.polygon(pts, fill=(250, 250, 250, 255), outline=(20, 20, 20, 255))
    d.line(pts + [pts[0]], fill=(20, 20, 20, 255), width=2)
    return np.asarray(im).astype(np.float32)
CURSOR = cursor_sprite()

def paste_sprite(frame, spr, x, y, alpha=1.0):
    h, w = spr.shape[:2]; x, y = int(x), int(y)
    x0, y0, x1, y1 = max(0, x), max(0, y), min(OW, x + w), min(OH, y + h)
    if x1 <= x0 or y1 <= y0: return
    s = spr[y0 - y:y1 - y, x0 - x:x1 - x]
    a = s[..., 3:4] / 255.0 * alpha
    frame[y0:y1, x0:x1] = frame[y0:y1, x0:x1] * (1 - a) + s[..., [2, 1, 0]] * a

# ----------------------------------------------------------------------------- data access
STEPS, CARDS, VIEWS = S["steps"], S["cards"], S["views"]
TOTAL = S["duration"]
_img = {}
def frame_data(f):
    if f in _img: return _img[f]
    p = os.path.join(SRC, "view", "%05d.jpg" % f)
    g = f
    while not os.path.exists(p) and g > 0: g -= 1; p = os.path.join(SRC, "view", "%05d.jpg" % g)
    img = cv2.imread(p); sc = json.load(open(p[:-4] + ".json"))
    if len(_img) > 4: _img.clear()
    _img[f] = (img, sc)
    return img, sc

def step_at(t):
    for i, st in enumerate(STEPS):
        if st["t0"] <= t < st["t1"]: return i
    return None

def resolve(target, sc):
    """editor-space point (and highlight rect) for a cursor target"""
    kind, _, val = target.partition(":")
    if kind == "knob":
        for k in sc["knobs"]:
            if k["id"] == val: return (k["x"], k["y"]), (k["x"] - k["r"] - 6, k["y"] - k["r"] - 6, 2 * k["r"] + 12, 2 * k["r"] + 12, True)
    if kind == "btn":
        best = None
        for b in sc["buttons"]:
            if b["text"] == val: best = b
        if best: return (best["x"] + best["w"] / 2, best["y"] + best["h"] / 2), (best["x"] - 4, best["y"] - 4, best["w"] + 8, best["h"] + 8, False)
    if kind == "combo":
        # combos are found by their label printed above: pick the combo whose text or order matches; fall back to first
        cbs = sc.get("combos", [])
        labels = {"CHORD": 1, "VOICE MODE": 0, "SCALE": 1, "TYPE": 0, "DUCK SOURCE": 2, "KEY": 0}
        if cbs:
            i = min(len(cbs) - 1, labels.get(val, 0))
            b = cbs[i]; return (b["x"] + b["w"] / 2, b["y"] + b["h"] / 2), (b["x"] - 4, b["y"] - 4, b["w"] + 8, b["h"] + 8, False)
    if kind == "rect":
        x, y, w, h = map(float, val.split(",")); return (x + w / 2, y + h / 2), (x - 4, y - 4, w + 8, h + 8, False)
    if kind == "xy":
        x, y = map(float, val.split(",")); return (x, y), None
    return (480, 400), None

# ----------------------------------------------------------------------------- camera
def cam_rect_at(t):
    i = step_at(t)
    if i is None:
        # cards, intro, outro: full view of whatever is on screen
        inst = "synth"
        for v in VIEWS:
            if v["t0"] <= t < v["t1"]: inst = v["inst"]
        return [0, 0, 960, 798 if inst == "synth" else 670]
    st = STEPS[i]
    cur = st["cam"]
    prev = STEPS[i - 1]["cam"] if i > 0 and abs(STEPS[i - 1]["t1"] - st["t0"]) < 1e-6 and STEPS[i - 1]["inst"] == st["inst"] else None
    if prev is None: return cur
    k = ease((t - st["t0"]) / 0.9)
    return [p + (c - p) * k for p, c in zip(prev, cur)]

def cam_transform(rect, imgw, imgh, edw, edh):
    x, y, w, h = rect
    w = min(w, edw); h = min(h, edh)
    vx, vy, vw, vh = VP
    s = min(vw / w, vh / h)
    s = min(s, 2.6)
    cx, cy = x + w / 2, y + h / 2
    # keep the view inside the plugin when zoomed
    halfw, halfh = vw / s / 2, vh / s / 2
    if halfw * 2 < edw: cx = min(max(cx, halfw), edw - halfw)
    else: cx = edw / 2
    if halfh * 2 < edh: cy = min(max(cy, halfh), edh - halfh)
    else: cy = edh / 2
    tx = vx + vw / 2 - cx * s; ty = vy + vh / 2 - cy * s
    return s, tx, ty

# ----------------------------------------------------------------------------- cursor path
def cursor_at(t, sc):
    i = step_at(t)
    if i is None: return None
    st = STEPS[i]
    if not st["cur"]: return None
    keys = st["cur"]
    pts = []
    for c in keys:
        p, hl = resolve(c["to"], sc); pts.append((c, p, hl))
    # before the first target: glide in from the right edge of the view
    start = (pts[0][1][0] + 160, pts[0][1][1] + 120)
    pos, hl_now, click_t, k_now = start, None, None, None
    prev_p, prev_t = start, st["t0"]
    for c, p, hl in pts:
        arrive = c["t"] + 0.55
        if t < c["t"]:
            pos = prev_p; break
        if t < arrive:
            k = ease((t - c["t"]) / 0.55)
            pos = (prev_p[0] + (p[0] - prev_p[0]) * k, prev_p[1] + (p[1] - prev_p[1]) * k); hl_now = (hl, k); break
        pos = p; hl_now = (hl, 1.0)
        if c.get("click"): click_t = arrive
        if c.get("drag"):
            dk = ease((t - arrive) / 1.4)
            pos = (p[0] + c["drag"][0] * dk, p[1] + c["drag"][1] * dk)
        prev_p, prev_t = (pos if not c.get("drag") else (p[0] + c["drag"][0], p[1] + c["drag"][1])), arrive
    fade = min(1.0, (t - st["t0"]) / 0.3, (st["t1"] - t) / 0.3)
    return pos, hl_now, click_t, fade

# ----------------------------------------------------------------------------- frame
CARD_CACHE = {}
def card_layer(c):
    if c["n"] in CARD_CACHE: return CARD_CACHE[c["n"]]
    def dr(d, im):
        d.rectangle([0, 0, OW, OH], fill=(10, 10, 11, 170))
        f1 = ImageFont.truetype(FT, 220); f2 = ImageFont.truetype(FL, 64); f3 = ImageFont.truetype(FR, 22)
        num = "%02d" % c["n"]; w = d.textlength(num, font=f1)
        d.text((OW / 2 - w / 2, 270), num, font=f1, fill=AMBER + (255,))
        w = d.textlength(c["title"].upper(), font=f2)
        d.text((OW / 2 - w / 2, 560), c["title"].upper(), font=f2, fill=(242, 238, 228, 255))
        n = c["total"]; x0 = OW / 2 - (n - 1) * 14
        for i in range(n):
            col = AMBER + (255,) if i + 1 == c["n"] else (90, 88, 84, 255)
            d.ellipse([x0 + i * 28 - 4, 680 - 4, x0 + i * 28 + 4, 680 + 4], fill=col)
        lbl = "drONE FX" if c["title"] == "drONE FX" else "drONE"
        w = d.textlength(lbl, font=f3); d.text((OW / 2 - w / 2, 720), lbl, font=f3, fill=(140, 138, 130, 255))
    CARD_CACHE[c["n"]] = rgba_layer(dr)
    return CARD_CACHE[c["n"]]

INTRO_L = rgba_layer(lambda d, im: (logo(d, OW / 2, OH / 2 - 30, 190),
                                     d.text((OW / 2 - ImageDraw.Draw(Image.new("L", (1, 1))).textlength("TUTORIAL  ·  DRONE  &  DRONE FX", font=ImageFont.truetype(FL, 28)) / 2, OH / 2 + 110),
                                            "TUTORIAL  ·  DRONE  &  DRONE FX", font=ImageFont.truetype(FL, 28), fill=(200, 196, 186, 255))))
OUTRO_L = rgba_layer(lambda d, im: (logo(d, OW / 2 - 300, OH / 2 - 20, 130), logo(d, OW / 2 + 290, OH / 2 - 20, 130, fx=True),
                                     d.text((OW / 2 - 230, OH / 2 + 110), "VST3  ·  AU  ·  STANDALONE", font=ImageFont.truetype(FL, 30), fill=(200, 196, 186, 255))))

def render(f):
    t = f / FPS
    frame = BG.copy()
    img, sc = frame_data(f)
    edw, edh = sc["w"], sc["h"]
    rect = cam_rect_at(t)
    s, tx, ty = cam_transform(rect, img.shape[1], img.shape[0], edw, edh)
    k = img.shape[1] / edw                       # image is 2x
    M = np.float32([[s / k, 0, tx], [0, s / k, ty]])
    vx, vy, vw, vh = VP
    warped = cv2.warpAffine(img, M, (OW, OH), flags=cv2.INTER_AREA if s / k < 1 else cv2.INTER_LINEAR, borderMode=cv2.BORDER_CONSTANT, borderValue=(0, 0, 0))
    # plugin rectangle on screen, clipped to the viewport
    px0, py0 = max(vx, tx), max(vy, ty); px1, py1 = min(vx + vw, tx + edw * s), min(vy + vh, ty + edh * s)
    mask = np.zeros((OH, OW), np.float32)
    cv2.rectangle(mask, (int(px0), int(py0)), (int(px1) - 1, int(py1) - 1), 1.0, -1)
    sh = cv2.GaussianBlur(cv2.resize(mask, (OW // 4, OH // 4)), (0, 0), 8)
    sh = cv2.resize(np.roll(np.roll(sh, 4, 0), 2, 1), (OW, OH))[..., None]
    frame *= (1 - 0.7 * sh)
    m3 = mask[..., None]
    frame = frame * (1 - m3) + warped.astype(np.float32) * m3
    cv2.rectangle(frame, (int(px0), int(py0)), (int(px1) - 1, int(py1) - 1), (60, 60, 62), 1)

    def to_screen(p): return (tx + p[0] * s, ty + p[1] * s)
    i = step_at(t)
    if i is not None:
        st = STEPS[i]
        a = min(1.0, (t - st["t0"]) / 0.4, (st["t1"] - t) / 0.3)
        blend(frame, caption_layer(st), ease(a))
        cur = cursor_at(t, sc)
        if cur:
            pos, hl, click_t, fade = cur
            if hl and hl[0]:
                hx, hy, hw, hh, round_ = hl[0]
                (sx0, sy0), (sx1, sy1) = to_screen((hx, hy)), to_screen((hx + hw, hy + hh))
                al = ease(hl[1]) * fade
                ov = frame.copy()
                col = (AMBER[2], AMBER[1], AMBER[0])
                if round_: cv2.ellipse(ov, (int((sx0 + sx1) / 2), int((sy0 + sy1) / 2)), (int((sx1 - sx0) / 2), int((sy1 - sy0) / 2)), 0, 0, 360, col, 3, cv2.LINE_AA)
                else: cv2.rectangle(ov, (int(sx0), int(sy0)), (int(sx1), int(sy1)), col, 3, cv2.LINE_AA)
                glow_ = cv2.GaussianBlur(ov - frame, (0, 0), 6)
                frame = frame + (ov - frame) * al * 0.9 + glow_ * al * 0.8
            sp = to_screen(pos)
            if click_t is not None and 0 <= t - click_t < 0.6:
                rk = (t - click_t) / 0.6
                ov = frame.copy()
                cv2.circle(ov, (int(sp[0]), int(sp[1])), int(10 + 34 * rk), (230, 230, 230), 2, cv2.LINE_AA)
                frame = frame * (1 - (1 - rk) * 0.8) + ov * ((1 - rk) * 0.8)
            paste_sprite(frame, CURSOR, sp[0] - 4, sp[1] - 2, fade)
    blend(frame, FIXED)
    # chapter cards, intro, outro
    for c in CARDS:
        if c["t0"] <= t < c["t1"]:
            a = min(1.0, (t - c["t0"]) / 0.35, (c["t1"] - t) / 0.35)
            small = cv2.resize(frame, (OW // 8, OH // 8)); blur = cv2.resize(cv2.GaussianBlur(small, (0, 0), 2.5), (OW, OH))
            frame = frame * (1 - a) + blur * a
            blend(frame, card_layer(c), ease(a))
    if t < S["intro"]:
        a = min(1.0, t / 0.8, (S["intro"] - t) / 0.6)
        small = cv2.resize(frame, (OW // 8, OH // 8)); blur = cv2.resize(cv2.GaussianBlur(small, (0, 0), 3), (OW, OH)) * 0.35
        frame = blur if t < S["intro"] - 0.6 else frame * (1 - a) + blur * a
        blend(frame, INTRO_L, ease(a))
    if t >= TOTAL - S["outro"]:
        a = ease((t - (TOTAL - S["outro"])) / 0.8)
        small = cv2.resize(frame, (OW // 8, OH // 8)); blur = cv2.resize(cv2.GaussianBlur(small, (0, 0), 3), (OW, OH)) * 0.35
        frame = frame * (1 - a) + blur * a
        blend(frame, OUTRO_L, a)
        frame *= 1 - ease((t - (TOTAL - 1.2)) / 1.2)
    # progress line
    pw = int(OW * t / TOTAL)
    frame[OH - 4:OH, :pw] = frame[OH - 4:OH, :pw] * 0.3 + np.array([AMBER[2], AMBER[1], AMBER[0]], np.float32) * 0.7
    g = cv2.resize(GRAIN[f % 6], (OW, OH), interpolation=cv2.INTER_NEAREST)[..., None]
    if t < 1.0: frame *= ease(t / 1.0)
    return np.clip(frame + g, 0, 255).astype(np.uint8)

def segments():
    """one file per chapter (card + steps), plus intro and outro"""
    seg = [(0.0, S["intro"])]
    for c in CARDS:
        end = c["t1"]
        for st in STEPS:
            if st["chapter"] == c["n"]: end = max(end, st["t1"])
        seg.append((c["t0"], end))
    seg.append((TOTAL - S["outro"], TOTAL))
    return seg

def render_segment(i, a, b):
    f0, f1 = int(round(a * FPS)), int(round(b * FPS))
    name = os.path.join(OUT, "seg%02d" % i)
    p = subprocess.Popen(["ffmpeg", "-y", "-loglevel", "error", "-f", "rawvideo", "-pix_fmt", "bgr24", "-s", f"{OW}x{OH}", "-r", str(FPS), "-i", "-",
                          "-c:v", "libx264", "-preset", "veryfast", "-crf", "18", "-pix_fmt", "yuv420p", name + ".part.mp4"], stdin=subprocess.PIPE)
    for f in range(f0, f1): p.stdin.write(render(f).tobytes())
    p.stdin.close()
    if p.wait() == 0: os.replace(name + ".part.mp4", name + ".mp4"); print("segment", i, flush=True)

if __name__ == "__main__":
    os.makedirs(OUT, exist_ok=True)
    a = sys.argv[3:]
    if a and a[0] == "--still":
        for ts in a[1].split(","):
            t = float(ts); cv2.imwrite(os.path.join(OUT, "still_%06.1f.jpg" % t), render(int(round(t * FPS))), [cv2.IMWRITE_JPEG_QUALITY, 88])
    else:
        segs = segments()
        sel = range(len(segs))
        if a and a[0] == "--seg": lo, hi = map(int, a[1].split(",")); sel = range(lo, hi)
        for i in sel: render_segment(i, *segs[i])
