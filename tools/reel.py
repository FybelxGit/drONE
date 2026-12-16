"""drONE preview reel (vertical 4:5, for Instagram / Reels): macro close-ups of the 3D models with a very shallow
depth of field, floating dust, a black-and-white film passage with a light-bar title, the real plugin UI behind a
red HUD, a Lite close-up and the four plug-ins as a product shot. Audio: a drONE render (tools/render_wav.cpp).
usage: python3 reel.py <export_dir> <fullui_dir> <audio.wav> <out_dir> [scene ...] [--still t1,t2,...]
"""
import sys, os, math, json, subprocess, wave
import numpy as np, cv2
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import model3d_v2 as m3

SRC, FULL, AUDIO, OUT = sys.argv[1:5]
OW, OH, FPS = int(os.environ.get("REEL_W", 1080)), int(os.environ.get("REEL_H", 1350)), 30
TOOLS = os.path.dirname(os.path.abspath(__file__))
LOGO_SVG = os.path.join(TOOLS, "..", "docs", "logo", "drONE_logo_light.svg")
FONT = "/usr/share/fonts/opentype/inter/Inter-Medium.otf"
FONT_THIN = "/usr/share/fonts/opentype/inter/Inter-Light.otf"

def ease(x): x = min(1.0, max(0.0, x)); return x * x * (3 - 2 * x)
def lerp(a, b, k): return a + (b - a) * k
I4 = np.eye(4, dtype=np.float32)
def place(x, z, rot, cx, cz): return m3.translate(x, 0, z) @ m3.translate(cx, 0, cz) @ m3.rot_y(rot) @ m3.translate(-cx, 0, -cz)

# ----------------------------------------------------------------------------- audio envelope (drives lights)
def load_env():
    with wave.open(AUDIO) as w:
        sr, n, ch, sw = w.getframerate(), w.getnframes(), w.getnchannels(), w.getsampwidth()
        raw = w.readframes(n)
    if sw == 3:
        b = np.frombuffer(raw, np.uint8).reshape(-1, 3)
        x = (b[:, 0].astype(np.int32) | (b[:, 1].astype(np.int32) << 8) | (b[:, 2].astype(np.int32) << 16))
        x = np.where(x >= 1 << 23, x - (1 << 24), x).astype(np.float32) / (1 << 23)
    else:
        x = np.frombuffer(raw, np.int16).astype(np.float32) / 32768
    x = x.reshape(-1, ch).mean(1)
    hop = sr // FPS
    env = np.array([np.sqrt(np.mean(x[i * hop:(i + 1) * hop] ** 2) + 1e-12) for i in range(len(x) // hop)])
    db = 20 * np.log10(env + 1e-9)
    return np.clip((db + 42) / 32, 0, 1)
ENV = load_env()
def env(f): return float(ENV[min(len(ENV) - 1, max(0, f))])

# ----------------------------------------------------------------------------- scene data
def load(kind, f):
    g = f
    while not os.path.exists(os.path.join(SRC, kind, "%05d.json" % g)) and g > 0: g -= 1
    while not os.path.exists(os.path.join(SRC, kind, "%05d.json" % g)): g += 1
    return cv2.imread(os.path.join(SRC, kind, "%05d.jpg" % g)), json.load(open(os.path.join(SRC, kind, "%05d.json" % g)))

def C(t, tgt, az, el, d, focus=None): return (t, tgt, az, el, d, focus)
def cam_at(keys, t):
    if t <= keys[0][0]:
        k = keys[0]; return (k[1], k[2], k[3], k[4], k[5] if k[5] is not None else k[4])
    for a, b in zip(keys, keys[1:]):
        if t <= b[0]:
            k = ease((t - a[0]) / (b[0] - a[0])) * 0.35 + (t - a[0]) / (b[0] - a[0]) * 0.65
            fa = a[5] if a[5] is not None else a[4]; fb = b[5] if b[5] is not None else b[4]
            return (tuple(lerp(np.array(a[1], float), np.array(b[1], float), k)), lerp(a[2], b[2], k), lerp(a[3], b[3], k), lerp(a[4], b[4], k), lerp(fa, fb, k))
    k = keys[-1]; return (k[1], k[2], k[3], k[4], k[5] if k[5] is not None else k[4])

HERO = [("synth", I4), ("fx", place(0, -1000, 0, 480, 335)),
        ("slite", place(-430, 900, 12, 260, 200)), ("flite", place(870, 900, -12, 260, 200))]
# scenes: t0, t1, look ("color" / "bw" / "ui" / "hero"), placements, camera keys (focus distance optional, for rack focus),
# light (offset from the camera target), aperture, first export frame
SHOTS = [
    dict(name="r00_knob", t0=0.0, t1=2.9, look="color", place=[("synth", I4)], fr=300,
         cam=[C(0.0, (786, 20, 140), -36, 17, 175, 105), C(2.9, (782, 20, 136), -22, 20, 150, 150)], light=(-240, 430, -140), ap=1.1),
    dict(name="r01_scope", t0=2.9, t1=5.4, look="color", place=[("synth", I4)], fr=420,
         cam=[C(2.9, (480, 6, 176), 14, 30, 330), C(5.4, (478, 6, 168), 4, 33, 262)], light=(-200, 520, 160), ap=0.9),
    dict(name="r02_cable", t0=5.4, t1=7.7, look="color", place=[("synth", I4)], fr=520,
         cam=[C(5.4, (300, 22, 366), 40, 24, 230, 150), C(7.7, (318, 22, 370), 28, 26, 205, 205)], light=(-160, 420, 200), ap=0.9),
    dict(name="r03_keys_bw", t0=7.7, t1=11.0, look="bw", place=[("synth", I4)], fr=620, title=True,
         cam=[C(7.7, (760, 12, 700), 76, 9, 470), C(11.0, (420, 12, 700), 82, 10, 450)], light=(500, 260, -420), ap=1.5),
    dict(name="r04_fx_bw", t0=11.0, t1=13.6, look="bw", place=[("fx", I4)], fr=740,
         cam=[C(11.0, (720, 16, 190), -64, 13, 400), C(13.6, (560, 16, 196), -72, 15, 380)], light=(-420, 300, -300), ap=1.6),
    dict(name="r05_ui", t0=13.6, t1=16.4, look="ui", fr=1000),
    dict(name="r06_lite", t0=16.4, t1=18.9, look="color", place=[("slite", I4)], fr=1100,
         cam=[C(16.4, (262, 28, 250), 24, 44, 400, 300), C(18.9, (260, 28, 244), 12, 48, 340, 340)], light=(-260, 520, -40), ap=0.9),
    dict(name="r07_hero", t0=18.9, t1=24.0, look="hero", place=HERO, fr=1130,
         cam=[C(18.9, (480, 0, 420), -8, 30, 2050), C(24.0, (480, 0, 430), 4, 34, 2600)], light=(-600, 1900, 400), ap=0.5, end=True),
]
TOTAL = SHOTS[-1]["t1"]

# ----------------------------------------------------------------------------- image helpers
yy, xx = np.mgrid[0:OH, 0:OW].astype(np.float32)
rr = np.sqrt(((xx - OW / 2) / OW) ** 2 + ((yy - OH / 2) / OH) ** 2)
VIG = np.clip(1.2 - rr * 1.5, 0.15, 1.0)[..., None]
GRAIN = [np.random.default_rng(i).normal(0, 1, (OH // 2, OW // 2)).astype(np.float32) for i in range(12)]

def dof(img, dist, focus, ap):
    d = cv2.resize(dist, (OW, OH), interpolation=cv2.INTER_LINEAR)
    coc = np.clip(np.abs(d - focus) / np.maximum(d, 1) * ap * 3.0, 0, 1.0)[..., None]
    small = cv2.resize(img, (OW // 4, OH // 4), interpolation=cv2.INTER_AREA)
    lv = [img]
    for s in (1.3, 3.2, 7.0):
        lv.append(cv2.resize(cv2.GaussianBlur(small, (0, 0), s), (OW, OH), interpolation=cv2.INTER_LINEAR))
    x = coc * 3.0
    out = lv[0]
    for i in range(3):
        w = np.clip(x - i, 0, 1)
        out = out * (1 - w) + lv[i + 1] * w
    return out

def bloom(img, thr, amt, sigma):
    small = cv2.resize(img, (OW // 4, OH // 4), interpolation=cv2.INTER_AREA)
    b = cv2.GaussianBlur(np.clip(small - thr, 0, None), (0, 0), sigma)
    return img + cv2.resize(b, (OW, OH)) * amt

def grain(img, f, amt):
    g = cv2.resize(GRAIN[f % 12], (OW, OH), interpolation=cv2.INTER_LINEAR)[..., None]
    return img + g * amt

def grade_color(img, f):
    img = bloom(img, 150, 0.7, 6)
    x = np.clip(img / 255.0, 0, 1)
    x = np.clip((x - 0.03) / 0.97, 0, 1) ** 1.12                     # crushed blacks
    gray = x.mean(2, keepdims=True)
    x = gray + (x - gray) * 1.05
    x = x * np.array([1.06, 1.0, 0.93])                               # BGR: cool shadows, warm highlights
    x = x + (1 - x) * np.array([0.0, 0.0, 0.0]) + np.clip(0.18 - gray, 0, 1) * np.array([0.10, 0.04, -0.04])
    img = x * 255 * VIG
    return grain(img, f, 3.5)

def grade_bw(img, f):
    g = cv2.cvtColor(np.clip(img, 0, 255).astype(np.uint8), cv2.COLOR_BGR2GRAY).astype(np.float32)
    g = bloom(np.repeat(g[..., None], 3, 2), 170, 0.9, 5)[..., 0]
    x = np.clip(g / 255.0, 0, 1)
    x = x * x * (3 - 2 * x) * 0.55 + x * 0.45                          # film S-curve
    x = np.clip((x - 0.05) / 0.92, 0, 1)
    img = np.repeat((x * 255)[..., None], 3, 2) * VIG
    img = grain(img, f, 9.0)
    if f % 7 == 0: img = img * 0.97                                    # gate flicker
    return img

# ----------------------------------------------------------------------------- floating dust (bokeh specks in the light)
RNG = np.random.default_rng(11)
NP = 140
P_X, P_Y, P_Z = RNG.uniform(0, 1, NP), RNG.uniform(0, 1, NP), RNG.uniform(0, 1, NP)
P_VX, P_VY, P_PH = RNG.normal(0, 0.006, NP), RNG.uniform(-0.012, -0.002, NP), RNG.uniform(0, 6.28, NP)
def dust(img, t, pan, lit=1.0, strength=1.0):
    layer = np.zeros((OH // 2, OW // 2), np.float32)
    for i in range(NP):
        z = P_Z[i]
        x = (P_X[i] + P_VX[i] * t + pan[0] * (0.3 + z) + 0.01 * math.sin(t * 0.7 + P_PH[i])) % 1.0
        y = (P_Y[i] + P_VY[i] * t + pan[1] * (0.3 + z)) % 1.0
        r = 0.6 + z * z * 7.0
        a = (0.35 + 0.65 * (1 - abs(z - 0.25))) * (0.5 + 0.5 * math.sin(t * 1.3 + P_PH[i] * 3))
        cv2.circle(layer, (int(x * OW / 2), int(y * OH / 2)), max(1, int(r)), float(a) * (1.0 if r < 3 else 0.45), -1, cv2.LINE_AA)
    layer = cv2.GaussianBlur(layer, (0, 0), 1.2)
    layer = cv2.resize(layer, (OW, OH), interpolation=cv2.INTER_LINEAR)[..., None]
    light = np.clip(1.3 - rr[..., None] * 1.8, 0.2, 1.0) * lit
    return img + layer * light * np.array([170, 200, 225], np.float32) * strength

# ----------------------------------------------------------------------------- logo / title / text
def svg_png(path, w):
    tmp = os.path.join(OUT, "_logo_%d.png" % w)
    if not os.path.exists(tmp): subprocess.run(["rsvg-convert", "-w", str(w), path, "-o", tmp], check=True)
    return cv2.imread(tmp, cv2.IMREAD_UNCHANGED)

def light_bar_title(img, t, f, cy):
    """RUMOR-style: the logo as a glowing light bar, revealed by a scanning streak, with an anamorphic flare"""
    lg = svg_png(LOGO_SVG, int(OW * 0.62))
    a = lg[..., 3].astype(np.float32) / 255.0
    h, w = a.shape
    x0, y0 = (OW - w) // 2, int(cy - h / 2)
    k = ease(t / 0.9)                                                   # sweep from left to right
    sweep = np.clip((np.arange(w)[None, :] / w - (k * 1.25 - 0.25)) * -12 + 1, 0, 1)
    flick = 1.0 if t > 1.1 else (0.55 + 0.45 * (math.sin(t * 61) > -0.3))
    mask = np.zeros((OH, OW), np.float32)
    mask[y0:y0 + h, x0:x0 + w] = a * sweep * flick
    # the bar itself: a long thin bright band through the letters
    band = np.zeros((OH, OW), np.float32)
    bh = int(h * 0.42)
    band[int(cy - bh / 2):int(cy + bh / 2), int(OW * 0.02):int(OW * 0.98)] = 0.85 * k * flick
    band = cv2.GaussianBlur(band, (0, 0), 3)
    core = np.maximum(mask, band * (1 - mask * 1.0) * 0.9)
    small = cv2.resize(core, (OW // 4, OH // 4), interpolation=cv2.INTER_AREA)
    glow = cv2.resize(cv2.GaussianBlur(small, (0, 0), 6), (OW, OH))
    streak = cv2.resize(cv2.GaussianBlur(small, (0, 0), sigmaX=60, sigmaY=1.5), (OW, OH))
    # letters cut dark into the bar (as in the reference: dark type on the lit band)
    letters = cv2.GaussianBlur(mask, (0, 0), 0.8)
    lit = np.clip(band * 1.1 + glow * 1.4 + streak * 1.6, 0, 1.6)[..., None]
    img = img * (1 - np.clip(lit, 0, 1) * 0.85) + 245 * lit
    img = img * (1 - letters[..., None] * 0.92 * (band[..., None] > 0.2))
    return img

def logo_over(img, a, cy, w_frac=0.56, col=(236, 240, 240)):
    lg = svg_png(LOGO_SVG, int(OW * w_frac))
    al = lg[..., 3:4].astype(np.float32) / 255.0 * a
    h, w = al.shape[:2]
    x0, y0 = (OW - w) // 2, int(cy - h / 2)
    reg = img[y0:y0 + h, x0:x0 + w]
    sh = cv2.GaussianBlur(al[..., 0], (0, 0), 6)[..., None]
    reg[:] = reg * (1 - 0.5 * sh) * (1 - al) + np.array(col, np.float32) * al
    return img

def text_over(img, text, cy, size, a, font=FONT, spacing=0.18, col=(225, 230, 230)):
    from PIL import Image, ImageDraw, ImageFont
    fnt = ImageFont.truetype(font, int(size))
    widths = [fnt.getlength(ch) for ch in text]
    sp = size * spacing
    total = sum(widths) + sp * (len(text) - 1)
    canvas = Image.new("L", (OW, int(size * 2)), 0)
    d = ImageDraw.Draw(canvas)
    x = (OW - total) / 2
    for ch, w in zip(text, widths):
        d.text((x, size * 0.4), ch, font=fnt, fill=255); x += w + sp
    m = np.asarray(canvas, np.float32)[..., None] / 255.0 * a
    y0 = int(cy - size)
    reg = img[y0:y0 + m.shape[0]]
    reg[:] = reg * (1 - m) + np.array(col, np.float32) * m
    return img

# ----------------------------------------------------------------------------- 3D frame
R = None
def render3d(shot, t, f):
    global R
    if R is None:
        R = m3.Renderer(OW, OH, samples=4); R.meadow = None
    fr = shot["fr"] + int((t - shot["t0"]) * FPS)
    for kind in set(p[0] for p in shot["place"]):
        img, sc = load(kind, fr); R.update(kind, img, sc)
    tgt, az, el, d, focus = cam_at(shot["cam"], t)
    cam = m3.make_camera(tgt, az, el, d, fov=26 if shot["look"] != "hero" else 30, aspect=OW / OH)
    lo = shot["light"]
    pulse = 1.0 + 0.12 * env(f)
    L = m3.make_light((tgt[0] + lo[0], tgt[1] + lo[1], tgt[2] + lo[2]), tgt, inner=10, outer=30 if shot["look"] != "hero" else 34,
                      power=(1.9 if shot["look"] != "bw" else 2.0) * pulse, fillCol=(0.03, 0.032, 0.038), ambient=0.008, envBox=0.7)
    col, dist = R.render(cam, L, shot["place"], floor_albedo=0.05)
    img = np.clip(np.nan_to_num(col, nan=0.0, posinf=8.0, neginf=0.0), 0, 8) ** (1 / 2.2) * 255
    img = cv2.cvtColor(img.astype(np.float32), cv2.COLOR_RGB2BGR)
    return dof(img, dist, focus, shot["ap"])

# ----------------------------------------------------------------------------- UI scene: the real plugin behind a HUD
UI_BASE = None
def ui_frame(shot, t, f):
    global UI_BASE
    if UI_BASE is None: UI_BASE = cv2.imread(os.path.join(FULL, "synth.jpg")).astype(np.float32)
    base = UI_BASE.copy()
    k = base.shape[1] / 960.0
    # the scope keeps moving: paste the screen of the current export frame
    dec, sc = load("synth", shot["fr"] + int((t - shot["t0"]) * FPS) * 2)
    kd = dec.shape[1] / 960.0
    x0, y0, x1, y1 = 343, 76, 619, 276
    scr = dec[int(y0 * kd):int(y1 * kd), int(x0 * kd):int(x1 * kd)]
    base[int(y0 * k):int(y1 * k), int(x0 * k):int(x1 * k)] = cv2.resize(scr, (int(x1 * k) - int(x0 * k), int(y1 * k) - int(y0 * k)), interpolation=cv2.INTER_CUBIC)
    # camera: a slow push from the whole panel's upper half into the scope
    u = (t - shot["t0"]) / (shot["t1"] - shot["t0"])
    e = ease(u) * 0.6 + u * 0.4
    cx, cy = lerp(480, 480, e) * k, lerp(250, 175, e) * k
    vw = lerp(760, 380, e) * k; vh = vw * OH / OW
    M = np.float32([[OW / vw, 0, OW / 2 - cx * OW / vw], [0, OW / vw, OH / 2 - cy * OW / vw]])
    img = cv2.warpAffine(base, M, (OW, OH), flags=cv2.INTER_AREA if vw > OW else cv2.INTER_CUBIC)
    # monitor look: slight desaturation, scanlines, chromatic fringe, grain
    gray = img.mean(2, keepdims=True); img = gray + (img - gray) * 0.75
    img = img * (0.93 + 0.07 * np.sin(yy[..., None] * math.pi / 2.0))
    b, g, r = cv2.split(img)
    sh = np.float32([[1, 0, 2.5], [0, 1, 0]]); r = cv2.warpAffine(r, sh, (OW, OH), borderMode=cv2.BORDER_REFLECT)
    img = cv2.merge([b, g, r]) * VIG
    img = bloom(img, 170, 0.5, 4)
    # HUD: red frame around the scope screen, corner ticks, a status line
    def to_screen(px, py): return (int((px * k - cx) * OW / vw + OW / 2), int((py * k - cy) * OW / vw + OH / 2))
    p0, p1 = to_screen(337, 70), to_screen(625, 282)
    red = (40, 40, 215)
    a = ease((t - shot["t0"]) / 0.5)
    hud = np.zeros((OH, OW, 3), np.uint8)
    cv2.rectangle(hud, p0, p1, red, 2, cv2.LINE_AA)
    L = 26
    for (x, y, dx, dy) in [(p0[0], p0[1], 1, 1), (p1[0], p0[1], -1, 1), (p0[0], p1[1], 1, -1), (p1[0], p1[1], -1, -1)]:
        cv2.line(hud, (x - dx * 8, y), (x + dx * L, y), (230, 230, 235), 3, cv2.LINE_AA)
        cv2.line(hud, (x, y - dy * 8), (x, y + dy * L), (230, 230, 235), 3, cv2.LINE_AA)
    cv2.putText(hud, "CH1 OUT  -  %.1f dB" % (-42 + 32 * env(f)), (p0[0] + 4, p1[1] + 34), cv2.FONT_HERSHEY_SIMPLEX, 0.75, red, 2, cv2.LINE_AA)
    cv2.putText(hud, "REC", (p1[0] - 70, p0[1] - 14), cv2.FONT_HERSHEY_SIMPLEX, 0.75, red, 2, cv2.LINE_AA)
    if int(t * 2) % 2 == 0: cv2.circle(hud, (p1[0] - 86, p0[1] - 22), 7, red, -1, cv2.LINE_AA)
    hm = (hud.max(2, keepdims=True) > 0).astype(np.float32)
    img = img * (1 - hm * a) + hud.astype(np.float32) * a
    # audio-driven light bars on the left edge, as in the reference
    for i in range(5):
        hgt = int(OH * (0.18 + 0.5 * env(f - i * 3) * (0.6 + 0.4 * math.sin(i * 1.7 + t * 2))))
        x = 26 + i * 0
        if i == 0:
            cv2.rectangle(img, (18, OH // 2 - hgt // 2), (30, OH // 2 + hgt // 2), (238, 240, 240), -1)
    return grain(img, f, 6.0)

# ----------------------------------------------------------------------------- compose a frame
def shot_index(t):
    for i, s in enumerate(SHOTS):
        if s["t0"] <= t < s["t1"]: return i
    return len(SHOTS) - 1

def frame_at(i, f):
    shot = SHOTS[i]; t = f / FPS; lt = t - shot["t0"]
    look = shot["look"]
    if look == "ui":
        img = ui_frame(shot, t, f)
    else:
        img = render3d(shot, t, f)
        pan = (lt * 0.012, -lt * 0.004)
        if look == "bw":
            img = grade_bw(dust(img, t, pan, 0.8, 0.8), f)
        else:
            img = grade_color(dust(img, t, pan, 1.0, 1.0 if look == "color" else 0.7), f)
    if shot.get("title"):
        img = light_bar_title(img, max(0.0, lt - 0.35), f, OH * 0.5)
    if shot.get("end"):
        a = ease((lt - 1.4) / 1.2)
        img = img * (1 - 0.35 * a)
        img = logo_over(img, a, OH * 0.2)
        b = ease((lt - 2.4) / 1.0)
        img = text_over(img, "4 DRONE PLUG-INS", OH * 0.78, 34, b * 0.95, FONT, 0.32)
        img = text_over(img, "FREE  ·  OPEN SOURCE  ·  VST3 / AU / CLAP", OH * 0.83, 24, b * 0.8, FONT_THIN, 0.22)
    # cuts: a fast dip at every shot start (flash for the light-bar title)
    if lt < 0.25 and i > 0: img = img * ease(lt / 0.25)
    if t < 0.8: img = img * ease(t / 0.8)
    if t > TOTAL - 0.9: img = img * (1 - ease((t - (TOTAL - 0.9)) / 0.9))
    return np.clip(img, 0, 255).astype(np.uint8)

def render_scene(i):
    shot = SHOTS[i]; f0, f1 = int(round(shot["t0"] * FPS)), int(round(shot["t1"] * FPS))
    tmp = os.path.join(OUT, shot["name"] + ".part.mp4")
    p = subprocess.Popen(["ffmpeg", "-y", "-loglevel", "error", "-f", "rawvideo", "-pix_fmt", "bgr24", "-s", f"{OW}x{OH}", "-r", str(FPS), "-i", "-",
                          "-c:v", "libx264", "-preset", "veryfast", "-crf", "17", "-pix_fmt", "yuv420p", tmp], stdin=subprocess.PIPE)
    for f in range(f0, f1): p.stdin.write(frame_at(i, f).tobytes())
    p.stdin.close()
    if p.wait() == 0: os.replace(tmp, os.path.join(OUT, shot["name"] + ".mp4")); print("scene", shot["name"], flush=True)

if __name__ == "__main__":
    os.makedirs(OUT, exist_ok=True)
    a = sys.argv[5:]
    if a and a[0] == "--still":
        for ts in a[1].split(","):
            t = float(ts)
            cv2.imwrite(os.path.join(OUT, "still_%05.2f.jpg" % t), frame_at(shot_index(t), int(round(t * FPS))), [cv2.IMWRITE_JPEG_QUALITY, 88])
            print("still", t, flush=True)
    else:
        names = a or [s["name"] for s in SHOTS]
        for i, s in enumerate(SHOTS):
            if s["name"] in names: render_scene(i)
