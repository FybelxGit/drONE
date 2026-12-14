"""drONE visualizer 2: all four plugins as 3D models (model3d_v2.py), slow pans with spot light and shadows,
skins and folding modules, VHS passages, the logo turning to dust. No text apart from the logo.
usage: python3 viz2.py <export_dir> <out_dir> [scene ...] [--still t1,t2,...]
"""
import sys, os, math, json, subprocess
import numpy as np, cv2
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import model3d_v2 as m3

SRC, OUT = sys.argv[1], sys.argv[2]
OW, OH, FPS = int(os.environ.get("VIZ_W", 1920)), int(os.environ.get("VIZ_H", 1080)), 30
TOTAL = 48.0

def ease(x):
    x = min(1.0, max(0.0, x)); return x * x * (3 - 2 * x)

def C(t, tgt, az, el, d): return (t, tgt, az, el, d)
I4 = np.eye(4, dtype=np.float32)
def place(x, z, rot, cx, cz):
    return m3.translate(x, 0, z) @ m3.translate(cx, 0, cz) @ m3.rot_y(rot) @ m3.translate(-cx, 0, -cz)

ALL4 = [("synth", I4), ("fx", place(1030, 70, -7, 480, 335)),
        ("slite", place(-640, 330, 9, 260, 200)), ("flite", place(2080, 380, -12, 260, 200))]
SHOTS = [
  dict(name="s00", t0=0.0, t1=5.0, logo="intro", place=[("synth", I4)], cam=[C(0, (480, 40, -1400), 0, 3.5, 1520), C(5, (480, 40, -1500), 0, 2.5, 1450)],
       sun=(-40, 38, 2500), ap=0.25),
  dict(name="s01", t0=5.0, t1=9.0, place=[("synth", I4)], cam=[C(5, (480, 0, 400), -32, 33, 1720), C(9, (480, 0, 400), -17, 28, 1540)],
       sun=(-40, 42, 1500), ap=0.5),
  dict(name="s02", t0=9.0, t1=12.5, place=[("synth", I4)], cam=[C(9, (95, 8, 215), 24, 31, 390), C(12.5, (240, 8, 215), 10, 29, 370)],
       sun=(-45, 38, 900), ap=0.8),
  dict(name="s03", t0=12.5, t1=16.0, place=[("synth", I4)], cam=[C(12.5, (480, 12, 300), -28, 24, 330), C(16, (480, 12, 300), -10, 28, 285)],
       sun=(-30, 40, 900), ap=0.8),
  dict(name="s04", t0=16.0, t1=19.5, place=[("synth", I4)], cam=[C(16, (150, -12, 722), 42, 17, 330), C(19.5, (420, -12, 722), 30, 20, 330)],
       sun=(-55, 35, 1200), ap=0.9),
  dict(name="s05", t0=19.5, t1=25.5, place=[("synth", I4)], cam=[C(19.5, (480, 0, 400), 20, 38, 1560), C(25.5, (480, 0, 400), 9, 36, 1440)],
       sun=(-40, 42, 1500), ap=0.5),
  dict(name="s06", t0=25.5, t1=30.5, place=[("synth", I4)], cam=[C(25.5, (480, 0, 380), -4, 60, 1700), C(30.5, (480, 0, 380), 5, 56, 1640)],
       sun=(-35, 48, 1500), ap=0.4),
  dict(name="s07", t0=30.5, t1=35.5, place=[("fx", I4)], cam=[C(30.5, (175, 10, 225), -20, 27, 520), C(35.5, (690, 10, 225), 6, 30, 500)],
       sun=(-40, 40, 1100), ap=0.7),
  dict(name="s08", t0=35.5, t1=39.5, place=[("slite", I4), ("flite", place(600, 0, 0, 260, 200))],
       cam=[C(35.5, (560, 0, 210), -14, 40, 1080), C(39.5, (560, 0, 210), 0, 35, 960)],
       sun=(-40, 42, 1300), ap=0.6),
  dict(name="s09", t0=39.5, t1=48.0, place=ALL4, cam=[C(39.5, (720, 0, 420), 4, 40, 2500), C(48, (720, 0, 420), -6, 47, 3350)],
       sun=(-40, 42, 3400), ap=0.3, end_logo=True),
]

def cam_at(keys, t):
    if t <= keys[0][0]: return keys[0][1:]
    for a, b in zip(keys, keys[1:]):
        if t <= b[0]:
            k = (t - a[0]) / (b[0] - a[0])
            lerp = lambda x, y: x + (y - x) * k
            return (tuple(lerp(np.array(a[1]), np.array(b[1]))), lerp(a[2], b[2]), lerp(a[3], b[3]), lerp(a[4], b[4]))
    return keys[-1][1:]

def load(kind, f):
    g = f
    while not os.path.exists(os.path.join(SRC, kind, "%05d.json" % g)) and g > 0: g -= 1
    while not os.path.exists(os.path.join(SRC, kind, "%05d.json" % g)): g += 1
    return cv2.imread(os.path.join(SRC, kind, "%05d.jpg" % g)), json.load(open(os.path.join(SRC, kind, "%05d.json" % g)))

# ----------------------------------------------------------------------------- dust logo (same rules as tools/make_logo_svg.py)
LOGO_SVG = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "docs", "logo", "drONE_logo_light.svg")
class DustLogo:
    SS = 2                       # supersampling
    def __init__(self, width_px=1060, seed=7):
        import tempfile
        with tempfile.TemporaryDirectory() as td:
            pp = os.path.join(td, "l.png")
            subprocess.run(["rsvg-convert", "-w", str(width_px * self.SS), LOGO_SVG, "-o", pp], check=True)
            im = cv2.imread(pp, cv2.IMREAD_UNCHANGED)
        self.alpha = im[..., 3].astype(np.float32) / 255.0
        ph, pw = self.alpha.shape
        self.pw, self.ph = pw, ph
        rng = np.random.default_rng(seed)
        step = 3 * self.SS
        ys, xs = np.mgrid[0:ph:step, 0:pw:step]
        ok = self.alpha[ys, xs] > 0.47
        xs, ys = xs[ok].astype(np.float32), ys[ok].astype(np.float32)
        n = len(xs)
        self.u = xs / pw
        self.r1, self.r2, self.r3 = rng.random(n), rng.random(n), rng.random(n)
        self.hx = xs + (rng.random(n) - 0.5) * step; self.hy = ys + (rng.random(n) - 0.5) * step
        self.jit = (rng.random(n) - 0.5) * ph * 0.03
        self.step = step
        # the amount at which each grain leaves the letters
        amounts = np.linspace(0, 1, 401)
        self.thr = np.full(n, 9.0)
        for A in amounts[::-1]:
            front = 1.0 - (0.2 + 0.55 * A)
            kk = (self.u - front) / (1.0 - front)
            gone = (kk > 0) & (self.r1 <= np.maximum(kk, 0) ** 1.3 * (0.45 + 0.75 * A))
            self.thr[gone] = A
        self.pad = int(pw * 0.42)      # room on the right for the dust

    def render(self, amount_of_t, t):
        """luminance image (float 0..1) of the logo at time t; amount_of_t(t) gives the dust amount"""
        A = amount_of_t(t)
        ph, pw = self.ph, self.pw
        mask = self.alpha.copy()
        dust = np.zeros((ph, pw + self.pad), np.float32)
        born = np.where(self.thr <= A)[0]
        H = ph
        for i in born:
            # when did this grain leave? search back in time (amount grows monotonically)
            tb = self.birth.get(i)
            if tb is None: tb = self.birth[i] = t
            age = t - tb
            front = 1.0 - (0.2 + 0.55 * A)
            kk = max(0.0, (self.u[i] - front) / (1.0 - front))
            g = min(1.0, age / 0.25)
            cv2.circle(mask, (int(self.hx[i] * 16), int(self.hy[i] * 16)), int(self.step * (0.35 + 0.45 * self.r2[i] * (0.4 + 0.6 * kk)) * g * 16) + 1, 0.0, -1, cv2.LINE_AA, 4)
            fly = ease(age / 1.8)
            travel = (0.02 + 0.55 * kk * kk + 0.3 * self.r2[i]) * (0.35 + 0.65 * A) * H * 0.9 * (0.4 + 0.6 * self.r3[i]) * fly
            travel += age * H * 0.025 * (0.5 + self.r2[i])                         # keeps drifting slowly
            gx = self.hx[i] + travel
            gy = self.hy[i] - travel * (0.12 + 0.25 * (self.r3[i] - 0.5)) + self.jit[i] * fly + math.sin(t * 1.3 + self.r2[i] * 9) * 1.5
            size = max(0.6, self.step * (0.45 + 0.35 * self.r1[i]) * (1.0 - 0.6 * min(1.0, travel / (H * 0.8)))) * 0.45
            op = max(0.08, (1.0 - 0.75 * min(1.0, travel / (H * 0.9))) * (1.0 - 0.4 * kk))
            if 0 <= gx < pw + self.pad and 0 <= gy < ph:
                cv2.circle(dust, (int(gx * 16), int(gy * 16)), max(20, int(size * 2.0 * 16)), float(min(1.0, op * 1.25)), -1, cv2.LINE_AA, 4)
        out = np.zeros((ph, pw + self.pad), np.float32)
        out[:, :pw] = mask
        out = np.maximum(out, dust)
        out = cv2.resize(out, ((pw + self.pad) // self.SS, ph // self.SS), interpolation=cv2.INTER_AREA)
        canvas = np.zeros((OH, OW), np.float32)
        x0 = OW // 2 - pw // self.SS // 2 - 30; y0 = OH // 2 - out.shape[0] // 2
        hh, ww = out.shape
        ww = min(ww, OW - x0)
        canvas[y0:y0 + hh, x0:x0 + ww] = out[:, :ww]
        return canvas
    birth = {}

DUST = None
def intro_amount(t): return 0.42 * ease((t - 1.7) / 2.6)
def end_amount(t): return 0.42 * ease((t - 44.7) / 2.2)
def load_logo(f):
    global DUST
    t = f / FPS
    if DUST is None or (t < 5.2) != DUST[0]:
        DUST = (t < 5.2, DustLogo())
        DUST[1].birth = {}
        # replay the frames before this one so every grain knows when it left
        t0 = 0.0 if t < 5.2 else 43.5
        for ff in range(int(t0 * FPS), f):
            DUST[1].render(intro_amount if t < 5.2 else end_amount, ff / FPS) if (intro_amount if t < 5.2 else end_amount)(ff / FPS) > 0 else None
    return DUST[1].render(intro_amount if t < 5.2 else end_amount, t)

# ----------------------------------------------------------------------------- grade, depth of field, VHS
yy, xx = np.mgrid[0:OH, 0:OW].astype(np.float32)
rr = np.sqrt(((xx - OW / 2) / OW) ** 2 + ((yy - OH / 2) / OH) ** 2)
VIG = np.clip(1.15 - rr * 1.2, 0.3, 1.0)[..., None]
GRAIN = [np.random.default_rng(i).normal(0, 1, (OH // 2, OW // 2)).astype(np.float32) for i in range(8)]

def grade(img, f):
    # daylight: gentle contrast, a little warmth, soft bloom on the bright sky and highlights
    gray = cv2.cvtColor(np.clip(img, 0, 255).astype(np.uint8), cv2.COLOR_BGR2GRAY).astype(np.float32)[..., None]
    img = gray + (img - gray) * 0.95
    img = img * (0.82 + 0.18 * VIG)
    x = np.clip(img / 255.0, 0, 1)
    x = x * x * (3 - 2 * x) * 0.3 + x * 0.7
    img = x * 255
    img[..., 2] *= 1.03; img[..., 0] *= 0.97
    small = cv2.resize(img, (OW // 4, OH // 4), interpolation=cv2.INTER_AREA)
    bloom = cv2.resize(cv2.GaussianBlur(np.clip(small - 205, 0, None), (0, 0), 8), (OW, OH))
    img = img + bloom * 0.45
    g = cv2.resize(GRAIN[f % 8], (OW, OH), interpolation=cv2.INTER_NEAREST)[..., None]
    return img + g * 2.2

def dof(img, dist, focus, ap):
    d = cv2.resize(dist, (OW, OH), interpolation=cv2.INTER_NEAREST)
    coc = np.clip(np.abs(d - focus) / np.maximum(d, 1) * ap * 4.0, 0, 1)[..., None]
    small = cv2.resize(img, (OW // 4, OH // 4), interpolation=cv2.INTER_AREA)
    b1 = cv2.resize(cv2.GaussianBlur(small, (0, 0), 1.6), (OW, OH))
    b2 = cv2.resize(cv2.GaussianBlur(small, (0, 0), 5.0), (OW, OH))
    w1 = np.clip(coc * 2.0, 0, 1); w2 = np.clip(coc * 2.0 - 1.0, 0, 1)
    out = img * (1 - w1) + b1 * w1
    return out * (1 - w2) + b2 * w2

# ----------------------------------------------------------------------------- logo
INK = np.array([24, 26, 27], np.float32)   # BGR, the dark logo ink
def logo_over(img, f, t, a, y_shift):
    L = load_logo(f)
    k = t / 5.0
    M = cv2.getRotationMatrix2D((OW / 2, OH / 2), 0, 1.0 + 0.03 * k)
    M[1, 2] += y_shift
    L = cv2.warpAffine(L, M, (OW, OH)) * a
    shadow = cv2.resize(cv2.GaussianBlur(cv2.resize(L, (OW // 4, OH // 4), interpolation=cv2.INTER_AREA), (0, 0), 3), (OW, OH))
    img = img * (1 - 0.18 * shadow[..., None])
    return img * (1 - L[..., None]) + INK * L[..., None]

# ----------------------------------------------------------------------------- frame
R = None
def render_shot(shot, t, f):
    global R
    if R is None: R = m3.Renderer(OW, OH)
    for kind in set(p[0] for p in shot["place"]):
        img, sc = load(kind, f); R.update(kind, img, sc)
    tgt, az, el, d = cam_at(shot["cam"], t)
    cam = m3.make_camera(tgt, az, el, d, fov=30)
    saz, sel, cover = shot["sun"]
    L = m3.make_sun(tgt, saz, sel, cover, power=1.0, time=t)
    col, dist = R.render(cam, L, shot["place"])
    img = np.clip(np.nan_to_num(col, nan=0.0, posinf=8.0, neginf=0.0), 0, 8) ** (1 / 2.2) * 255
    img = cv2.cvtColor(img.astype(np.float32), cv2.COLOR_RGB2BGR)
    img = dof(img, dist, d, shot.get("ap", 1.0))
    return img

def frame_at(i, f):
    shot = SHOTS[i]; t = f / FPS
    img = grade(render_shot(shot, t, f), f)
    if shot.get("logo"):
        a = min(1.0, t / 0.9) * min(1.0, (shot["t1"] - t) / 0.45)
        img = logo_over(img, f, t, max(0.0, a), -250)
    if shot.get("end_logo") and t > 44.2:
        a = ease((t - 44.2) / 1.0)
        img = img * (1 - 0.55 * a) + np.array([232, 236, 236], np.float32) * 0.55 * a     # haze rises
        img = logo_over(img, f, (t - 43.5) * 0.9, a, 0)
    fade = 1.0
    if t < 0.6: fade = ease(t / 0.6)
    if t > TOTAL - 1.6: fade = 1 - ease((t - (TOTAL - 1.6)) / 1.6)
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
            cv2.imwrite(os.path.join(OUT, "still_%05.2f.jpg" % t), frame_at(shot_index(t), int(round(t * FPS))), [cv2.IMWRITE_JPEG_QUALITY, 88])
            print("still", t, flush=True)
    else:
        names = a or [s["name"] for s in SHOTS]
        for i, s in enumerate(SHOTS):
            if s["name"] in names: render_scene(i)
