"""drONE visualizer rendered from the real 3D model (model3d.py). No text, logo at start and end.
usage: python3 viz3d.py <export_dir> <out_dir> [scene ...] [--still t1,t2,...]
"""
import sys, os, math, json, subprocess
import numpy as np, cv2
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import model3d as m3
from PIL import Image, ImageDraw, ImageFont

SRC, OUT = sys.argv[1], sys.argv[2]
OW, OH, FPS = 1920, 1080, 30

def ease(x):
    x = min(1.0, max(0.0, x)); return x * x * (3 - 2 * x)

# camera key: (t, target xyz, az, el, dist); light: (pos, target, inner, outer, power); dof aperture
def C(t, tgt, az, el, d): return (t, tgt, az, el, d)
SHOTS = [
  dict(name="v01", t0=0, t1=3, inst="synth", cam=[C(0, (480, 18, 345), -22, 15, 235), C(3, (480, 18, 345), -9, 21, 200)],
       light=((760, 900, -120), (480, 10, 345), 6, 16, 0.95), ap=2.0),
  dict(name="v02", t0=3, t1=6, logo=True),
  dict(name="v03", t0=6, t1=9, inst="synth", cam=[C(6, (480, 0, 400), 33, 35, 1950), C(9, (480, 0, 400), 23, 31, 1800)],
       light=((330, 2100, -250), (480, 0, 420), 15, 30, 1.25), ap=0.5),
  dict(name="v04", t0=9, t1=12, inst="synth", cam=[C(9, (160, 10, 190), 26, 28, 390), C(12, (200, 10, 200), 10, 30, 370)],
       light=((-80, 800, -150), (180, 10, 200), 9, 24, 1.2), ap=1.6),
  dict(name="v05", t0=12, t1=15, inst="synth", cam=[C(12, (400, 5, 560), -10, 46, 420), C(15, (560, 5, 560), 6, 50, 400)],
       light=((480, 1100, 200), (480, 5, 560), 12, 28, 1.2), ap=1.5),
  dict(name="v06", t0=15, t1=18, inst="synth", cam=[C(15, (480, 14, 180), -48, 24, 480), C(15.5, (480, 14, 180), -20, 24, 420), C(18, (480, 14, 180), -12, 19, 380)],
       light=((300, 900, -300), (480, 14, 180), 9, 22, 1.3), ap=1.5),
  dict(name="v07", t0=18, t1=21, inst="synth", cam=[C(18, (380, 5, 560), -32, 13, 390), C(21, (560, 5, 560), -18, 14, 380)],
       light=((900, 600, 200), (480, 5, 560), 10, 26, 1.3), ap=1.8),
  dict(name="v08", t0=21, t1=24, inst="synth", cam=[C(21, (170, 8, 440), 2, 56, 330), C(24, (790, 8, 440), -2, 58, 330)],
       light=((480, 900, 250), (480, 8, 440), 18, 34, 1.1), ap=1.6),
  dict(name="v09", t0=24, t1=27, inst="synth", cam=[C(24, (240, -6, 720), 44, 19, 310), C(27, (520, -6, 720), 33, 21, 300)],
       light=((700, 700, 1100), (400, -6, 720), 12, 28, 1.2), ap=1.8),
  dict(name="v10", t0=27, t1=30, inst="synth", cam=[C(27, (480, 0, 640), 17, 34, 860), C(30, (480, 0, 640), 8, 33, 800)],
       light=((250, 1300, 150), (480, 0, 600), 14, 30, 1.2), ap=0.9),
  dict(name="v11", t0=30, t1=33, inst="synth", cam=[C(30, (480, 0, 400), -74, 17, 1750), C(33, (480, 0, 400), -60, 19, 1700)],
       light=((480, 1000, -1100), (480, 0, 400), 16, 32, 1.4), ap=0.5),
  dict(name="v12", t0=33, t1=36, inst="synth", cam=[C(33, (480, 0, 400), 27, 40, 1850), C(36, (480, 0, 400), 17, 38, 1750)],
       light=((480, 2000, -100), (480, 0, 420), 13, 28, 0.9), ap=0.5),
  dict(name="v13", t0=36, t1=39, inst="synth", cam=[C(36, (620, 5, 560), 11, 36, 390), C(39, (700, 5, 560), 2, 33, 370)],
       light=((480, 900, 100), (650, 5, 560), 9, 24, 1.1), ap=1.6),
  dict(name="v14", t0=39, t1=42, inst="synth", cam=[C(39, (480, 14, 180), -19, 22, 340), C(42, (480, 14, 175), -8, 20, 300)],
       light=((700, 800, -200), (480, 14, 180), 8, 20, 1.1), ap=1.6, glitch_in=True),
  dict(name="v15", t0=42, t1=45, inst="fx", cam=[C(42, (480, 0, 335), -31, 33, 1650), C(45, (480, 0, 335), -21, 31, 1550)],
       light=((650, 1900, -250), (480, 0, 360), 15, 30, 1.25), ap=0.5, glitch_in=True),
  dict(name="v16", t0=45, t1=48, inst="fx", cam=[C(45, (130, 5, 560), 23, 32, 370), C(48, (180, 5, 560), 12, 30, 350)],
       light=((-100, 800, 300), (150, 5, 560), 9, 24, 1.25), ap=1.7),
  dict(name="v17", t0=48, t1=56, inst="both", cam=[C(48, (20, 0, 380), 6, 40, 3150), C(56, (20, 0, 380), -4, 36, 2850)],
       light=((20, 3200, -300), (20, 0, 420), 18, 34, 1.3), ap=0.35, end_logo=True),
]
PLACE = {"synth": [("synth", np.eye(4, dtype=np.float32))],
         "fx": [("fx", np.eye(4, dtype=np.float32))],
         "both": [("synth", m3.translate(-1010, 0, 0) @ m3.translate(480, 0, 400) @ m3.rot_y(6) @ m3.translate(-480, 0, -400)),
                  ("fx", m3.translate(80, 0, 60) @ m3.translate(480, 0, 335) @ m3.rot_y(-6) @ m3.translate(-480, 0, -335))]}

def cam_at(keys, t):
    if t <= keys[0][0]: k0 = keys[0]; return k0[1:]
    for a, b in zip(keys, keys[1:]):
        if t <= b[0]:
            k = (t - a[0]) / (b[0] - a[0]); k = k if len(keys) == 2 else ease(k)
            lerp = lambda x, y: x + (y - x) * k
            return (tuple(lerp(np.array(a[1]), np.array(b[1]))), lerp(a[2], b[2]), lerp(a[3], b[3]), lerp(a[4], b[4]))
    a, b = keys[-2], keys[-1]
    k = 1 + (t - b[0]) / (b[0] - a[0])
    lerp = lambda x, y: x + (y - x) * k
    return (tuple(lerp(np.array(a[1]), np.array(b[1]))), lerp(a[2], b[2]), lerp(a[3], b[3]), lerp(a[4], b[4]))

R = None
def load(kind, f):
    g = f
    while not os.path.exists(os.path.join(SRC, kind, "%05d.json" % g)) and g > 0: g -= 1
    if kind == "synth" and 1254 <= g < 1290: g = 1253
    img = cv2.imread(os.path.join(SRC, kind, "%05d.jpg" % g))
    sc = json.load(open(os.path.join(SRC, kind, "%05d.json" % g)))
    return img, sc

# ----------------------------------------------------------------------------- logo + grade
FONT_L = "/usr/share/fonts/truetype/google-fonts/ofl/firasans/FiraSans-Light.ttf"
FONT_M = "/usr/share/fonts/truetype/google-fonts/ofl/firasans/FiraSans-Medium.ttf"
def make_logo(size):
    img = Image.new("L", (OW, OH), 0); d = ImageDraw.Draw(img)
    fT = ImageFont.truetype(FONT_L, size); fM = ImageFont.truetype(FONT_M, size)
    wdr = d.textlength("dr", font=fT); wne = d.textlength("NE", font=fM) + 3 * size * 0.06
    r = size * 0.27; w = wdr + 6 + 2 * r + 10 + wne
    x = OW / 2 - w / 2; y = OH / 2 - size * 0.62
    d.text((x, y), "dr", font=fT, fill=255)
    cx = x + wdr + 6 + r; cy = y + size * 0.62
    d.ellipse([cx - r, cy - r, cx + r, cy + r], outline=255, width=max(3, size // 26))
    d.ellipse([cx - r * .2, cy - r * .2, cx + r * .2, cy + r * .2], fill=255)
    xx2 = cx + r + 10
    for ch in "NE":
        d.text((xx2, y), ch, font=fM, fill=255); xx2 += d.textlength(ch, font=fM) + size * 0.06
    return np.array(img).astype(np.float32) / 255.0
LOGO = make_logo(170); LOGO_GLOW = cv2.GaussianBlur(LOGO, (0, 0), 22)
yy, xx = np.mgrid[0:OH, 0:OW].astype(np.float32)
rr = np.sqrt(((xx - OW / 2) / OW) ** 2 + ((yy - OH / 2) / OH) ** 2)
VIG = np.clip(1.15 - rr * 1.2, 0.3, 1.0)[..., None]
GRAIN = [np.random.default_rng(i).normal(0, 1, (OH // 2, OW // 2)).astype(np.float32) for i in range(8)]

def grade(img, f):
    gray = cv2.cvtColor(np.clip(img, 0, 255).astype(np.uint8), cv2.COLOR_BGR2GRAY).astype(np.float32)[..., None]
    img = gray + (img - gray) * 0.38
    img = img * VIG
    x = np.clip(img / 255.0, 0, 1); x = np.clip((x - 0.02) / 0.98, 0, 1)
    x = x * x * (3 - 2 * x) * 0.5 + x * 0.5
    img = x * 255
    small = cv2.resize(img, (OW // 4, OH // 4), interpolation=cv2.INTER_AREA)
    bloom = cv2.resize(cv2.GaussianBlur(np.clip(small - 190, 0, None), (0, 0), 6), (OW, OH))
    img = img + bloom * 0.6
    g = cv2.resize(GRAIN[f % 8], (OW, OH), interpolation=cv2.INTER_NEAREST)[..., None]
    return img + g * (3.5 + 0.02 * img)

def glitch(img, f, s):
    rng = np.random.default_rng(f); out = img.copy(); sh = int(14 * s)
    out[..., 2] = np.roll(img[..., 2], sh, axis=1); out[..., 0] = np.roll(img[..., 0], -sh, axis=1)
    for _ in range(int(8 * s)):
        y0 = rng.integers(0, OH - 40); h = rng.integers(4, 40); out[y0:y0 + h] = np.roll(out[y0:y0 + h], int(rng.integers(-80, 80) * s), axis=1)
    return out

def dof(img, dist, focus, ap):
    d = cv2.resize(dist, (OW, OH), interpolation=cv2.INTER_NEAREST)
    coc = np.clip(np.abs(d - focus) / np.maximum(d, 1) * ap * 4.0, 0, 1)[..., None]
    small = cv2.resize(img, (OW // 4, OH // 4), interpolation=cv2.INTER_AREA)
    b1 = cv2.resize(cv2.GaussianBlur(small, (0, 0), 1.6), (OW, OH))
    b2 = cv2.resize(cv2.GaussianBlur(small, (0, 0), 5.0), (OW, OH))
    w1 = np.clip(coc * 2.0, 0, 1); w2 = np.clip(coc * 2.0 - 1.0, 0, 1)
    out = img * (1 - w1) + b1 * w1
    return out * (1 - w2) + b2 * w2

# ----------------------------------------------------------------------------- frame
def render_shot(shot, t, f):
    if shot.get("logo"):
        k = (t - shot["t0"]) / (shot["t1"] - shot["t0"])
        a = min(1.0, (t - shot["t0"]) / 0.8, (shot["t1"] - t) / 0.5)
        sweep = np.exp(-((xx - OW * (0.15 + 0.7 * k)) / 260.0) ** 2)
        lum = LOGO * (0.55 + 0.6 * sweep) * 235 + LOGO_GLOW * 60 * a
        return np.repeat((lum * max(0.0, a))[..., None], 3, 2)
    global R
    if R is None: R = m3.Renderer(OW, OH)
    places = PLACE[shot["inst"]]
    for kind in set(p[0] for p in places):
        img, sc = load(kind, f); R.update(kind, img, sc)
    tgt, az, el, d = cam_at(shot["cam"], t)
    cam = m3.make_camera(tgt, az, el, d, fov=30)
    lp, lt, inner, outer, power = shot["light"]
    k = (t - shot["t0"]) / (shot["t1"] - shot["t0"])
    lp = np.array(lp, np.float32) + np.array([60 * (k - 0.5), 0, 0], np.float32)     # the lamp drifts a little
    L = m3.make_light(lp, lt, inner, outer, power, fillCol=(0.012, 0.012, 0.014), ambient=0.004, envBox=0.7)
    col, dist = R.render(cam, L, places, floor_albedo=0.20)
    img = np.clip(col, 0, 8) ** (1 / 2.2) * 255
    img = cv2.cvtColor(img.astype(np.float32), cv2.COLOR_RGB2BGR)
    img = dof(img, dist, d, shot.get("ap", 1.0))
    # motion blur on fast camera swings
    tg2, az2, el2, d2 = cam_at(shot["cam"], t - 1 / FPS)
    sp = abs(az - az2) * 6 + abs(el - el2) * 6
    if sp > 3:
        n = int(min(41, sp * 2)) | 1
        kern = np.ones((1, n), np.float32) / n
        small = cv2.resize(img, (OW // 2, OH // 2), interpolation=cv2.INTER_AREA)
        img = cv2.resize(cv2.filter2D(small, -1, kern), (OW, OH))
    if shot.get("end_logo"):
        a = ease((t - 51.0) / 1.2)
        if a > 0:
            img = img * (1 - 0.82 * a) + (LOGO * 235 + LOGO_GLOW * 70)[..., None] * a
    return img

def frame_at(i, f):
    shot = SHOTS[i]; t = f / FPS
    img = grade(render_shot(shot, t, f), f)
    k = f - int(round(shot["t0"] * FPS))
    if shot.get("glitch_in") and k < 5: img = glitch(img, f, 1.0 - k / 5)
    fade = 1.0
    if t < 1.2: fade = ease(t / 1.2)
    if t > 54.3: fade = 1 - ease((t - 54.3) / 1.7)
    return np.clip(img * fade, 0, 255).astype(np.uint8)

def render_scene(i):
    shot = SHOTS[i]; f0, f1 = int(round(shot["t0"] * FPS)), int(round(shot["t1"] * FPS))
    tmp = os.path.join(OUT, shot["name"] + ".part.mp4")
    p = subprocess.Popen(["ffmpeg", "-y", "-loglevel", "error", "-f", "rawvideo", "-pix_fmt", "bgr24", "-s", f"{OW}x{OH}", "-r", str(FPS), "-i", "-",
                          "-c:v", "libx264", "-preset", "veryfast", "-crf", "17", "-pix_fmt", "yuv420p", tmp], stdin=subprocess.PIPE)
    for f in range(f0, f1): p.stdin.write(frame_at(i, f).tobytes())
    p.stdin.close()
    if p.wait() == 0: os.replace(tmp, os.path.join(OUT, shot["name"] + ".mp4")); print("scene", shot["name"], flush=True)

def shot_index(t):
    for i, s in enumerate(SHOTS):
        if s["t0"] <= t < s["t1"]: return i
    return len(SHOTS) - 1

if __name__ == "__main__":
    os.makedirs(OUT, exist_ok=True)
    a = sys.argv[3:]
    if a and a[0] == "--still":
        for ts in a[1].split(","):
            t = float(ts)
            cv2.imwrite(os.path.join(OUT, "still_%05.1f.jpg" % t), frame_at(shot_index(t), int(round(t * FPS))), [cv2.IMWRITE_JPEG_QUALITY, 88])
            print("still", t, flush=True)
    else:
        names = a or [s["name"] for s in SHOTS]
        for i, s in enumerate(SHOTS):
            if s["name"] in names: render_scene(i)
