"""Promo still, fuller version: all four plugins on the windy meadow, rolling hills with trees and a soft sky
behind them, out-of-focus grass, flowers, drifting seeds and butterflies in front, the dust logo with a
headline, and a one-line description under every plugin.
usage: VIZ_W=3840 VIZ_H=2160 python3 promo2.py <export_dir> <out.png> [frame]
"""
import os, sys, math
import numpy as np, cv2
from PIL import Image, ImageDraw, ImageFont, ImageFilter
EXP, OUTF = sys.argv[1], sys.argv[2]
FRAME = int(sys.argv[3]) if len(sys.argv) > 3 else 1290
sys.argv = [sys.argv[0], EXP, os.path.dirname(os.path.abspath(OUTF))]
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import viz2 as V
import model3d_v2 as m3

OW, OH = V.OW, V.OH
S = OW / 1920.0                                   # scale of all 2D elements
place = V.place
rng = np.random.default_rng(11)
FONT = "/usr/share/fonts/truetype/google-fonts/ofl/firasans/FiraSans-%s.ttf"

PL = [("synth", place(-40, 0, 5, 480, 400)), ("fx", place(1010, 50, -5, 480, 335)),
      ("slite", place(-600, 560, 12, 260, 200)), ("flite", place(2010, 600, -12, 260, 200))]
EYE, PITCH, FOV = np.array([925.0, 1330.0, 2950.0], np.float32), 20.0, 44.0
t = FRAME / V.FPS

# ------------------------------------------------------------------ 3D render
R = m3.Renderer(OW, OH, samples=4)
R.meadow.flower_rate = 0.075
for kind, _ in PL:
    img, sc = V.load(kind, FRAME); R.update(kind, img, sc)
fwd = np.array([0.0, -math.sin(math.radians(PITCH)), -math.cos(math.radians(PITCH))], np.float32)
Vw = m3.look_at(EYE, EYE + fwd * 1000.0)
Pm = m3.perspective(FOV, OW / OH, 40.0, 80000.0)
DIST = float(np.linalg.norm(EYE - np.array([925.0, 0.0, 420.0], np.float32)))
cam = dict(eye=EYE, vp=Pm @ Vw, dist=DIST, target=EYE + fwd * DIST, view=Vw)
L = m3.make_sun((700, 0, 450), -42, 40, 3800, power=1.1, time=t + 7.0, clouds=0.3, fog=0.000022)
col, dist = R.render(cam, L, PL)
img = np.clip(np.nan_to_num(col, nan=0.0, posinf=8.0, neginf=0.0), 0, 8) ** (1 / 2.2) * 255
img = cv2.cvtColor(img.astype(np.float32), cv2.COLOR_RGB2BGR)
dfull = cv2.resize(dist, (OW, OH), interpolation=cv2.INTER_NEAREST)
focus = DIST
img = V.dof(img, dist, focus, 0.16)
img = V.grade(img, 3)

# ------------------------------------------------------------------ sky with soft clouds and the sun's glow
sky = (dfull > 1e5).astype(np.float32)
sky = cv2.GaussianBlur(sky, (0, 0), 2 * S)[..., None]
yy, xx = np.mgrid[0:OH, 0:OW].astype(np.float32)
horizon_row = int(np.argmax(sky[:, OW // 2, 0] < 0.5)) or int(OH * 0.2)
g = np.clip(yy / max(1, horizon_row), 0, 1)[..., None]
top = np.array([214, 190, 160], np.float32); hz = np.array([238, 240, 238], np.float32)   # BGR
skycol = top * (1 - g) ** 1.3 + hz * (1 - (1 - g) ** 1.3)
def fbm(w, h, oct=5, seed=3):
    r = np.random.default_rng(seed); out = np.zeros((h, w), np.float32); a = 1.0
    for o in range(oct):
        n = r.random((max(2, h // (64 >> o)), max(2, w // (64 >> o)))).astype(np.float32)
        out += cv2.resize(n, (w, h), interpolation=cv2.INTER_CUBIC) * a; a *= 0.5
    return out / 1.9
cl = fbm(OW, OH, 5, 4)
cl = np.clip((cl - 0.52) * 3.2, 0, 1) * np.clip(1.15 - g[..., 0] * 1.1, 0, 1)
cl = cv2.GaussianBlur(cl, (0, 0), 6 * S)[..., None]
skycol = skycol * (1 - 0.85 * cl) + np.array([250, 250, 248], np.float32) * 0.85 * cl
sun = np.exp(-(((xx - OW * 0.12) / (OW * 0.22)) ** 2 + ((yy + OH * 0.05) / (OH * 0.35)) ** 2))[..., None]
skycol = skycol + np.array([40, 60, 70], np.float32) * sun
img = img * (1 - sky) + skycol * sky
ang = np.arctan2(yy + OH * 0.1, xx + OW * 0.05)
rays = (0.5 + 0.5 * np.sin(ang * 46.0)) * (0.5 + 0.5 * np.sin(ang * 17.0 + 1.3))
rays = cv2.GaussianBlur(rays.astype(np.float32), (0, 0), 3 * S) * np.exp(-np.hypot(xx + OW * 0.05, yy + OH * 0.1) / (OW * 0.55))
img = img + rays[..., None] * np.array([18, 24, 27], np.float32)

# ------------------------------------------------------------------ trees on the far hills
pil = Image.fromarray(cv2.cvtColor(np.clip(img, 0, 255).astype(np.uint8), cv2.COLOR_BGR2RGB)).convert("RGBA")
skym = (dfull > 1e5)
hor = np.array([int(np.argmax(~skym[:, x])) if (~skym[:, x]).any() else OH for x in range(OW)])
trees = Image.new("RGBA", (OW, OH), (0, 0, 0, 0)); td = ImageDraw.Draw(trees)
x = int(rng.integers(0, 60 * S))
while x < OW:
    if hor[min(OW - 1, x)] < 3 or not skym[:, min(OW - 1, x)].any():
        x += int(40 * S); continue
    if rng.random() < 0.55:
        n = int(rng.integers(1, 5))
        for k in range(n):
            cx = x + k * rng.uniform(8, 18) * S
            if cx >= OW: break
            base = hor[int(cx)] + 6 * S
            hgt = rng.uniform(14, 34) * S; wid = hgt * rng.uniform(0.55, 0.8)
            haze = rng.uniform(0.62, 0.8)
            c = tuple(int(v) for v in np.array([52, 78, 44]) * (1 - haze) + np.array([222, 228, 222]) * haze) + (255,)
            td.rectangle([cx - 1.2 * S, base - hgt * 0.35, cx + 1.2 * S, base], fill=c)
            for b in range(7):
                ox, oy = rng.uniform(-0.35, 0.35) * wid, rng.uniform(0.35, 0.95) * hgt
                r = rng.uniform(0.22, 0.36) * wid
                td.ellipse([cx + ox - r, base - oy - r, cx + ox + r, base - oy + r], fill=c)
        x += int(rng.uniform(40, 140) * S)
    else:
        x += int(rng.uniform(80, 260) * S)
# two bigger groups that frame the picture
for fxp, n_ in ((0.06, 4), (0.9, 5)):
    for k in range(n_):
        cx = OW * fxp + k * rng.uniform(16, 30) * S
        base = hor[min(OW - 1, int(cx))] + 14 * S
        hgt = rng.uniform(36, 58) * S; wid = hgt * rng.uniform(0.6, 0.8)
        c = tuple(int(v) for v in np.array([46, 72, 40]) * 0.42 + np.array([222, 228, 222]) * 0.58) + (255,)
        td.rectangle([cx - 2 * S, base - hgt * 0.35, cx + 2 * S, base], fill=c)
        for b in range(9):
            ox, oy = rng.uniform(-0.35, 0.35) * wid, rng.uniform(0.35, 0.95) * hgt
            r = rng.uniform(0.2, 0.34) * wid
            td.ellipse([cx + ox - r, base - oy - r, cx + ox + r, base - oy + r], fill=c)
trees = trees.filter(ImageFilter.GaussianBlur(0.8 * S))
pil = Image.alpha_composite(pil, trees)

# ------------------------------------------------------------------ logo + headline
img = cv2.cvtColor(np.array(pil.convert("RGB")), cv2.COLOR_RGB2BGR).astype(np.float32)
logo = V.DustLogo(width_px=int(1060 * S))
logo.birth = {}
amt = lambda tt: 0.42
logo.render(amt, 0.0)
Lm = logo.render(amt, 7.0)
M = cv2.getRotationMatrix2D((OW / 2, OH / 2), 0, 0.5); M[0, 2] += OW * 0.04; M[1, 2] -= OH * 0.385
Lm = cv2.warpAffine(Lm, M, (OW, OH))
img = img * (1 - 0.14 * cv2.GaussianBlur(Lm, (0, 0), 3 * S)[..., None])
img = img * (1 - Lm[..., None]) + np.array([24, 26, 27], np.float32) * Lm[..., None]
pil = Image.fromarray(cv2.cvtColor(np.clip(img, 0, 255).astype(np.uint8), cv2.COLOR_BGR2RGB)).convert("RGBA")
d = ImageDraw.Draw(pil)
ys = np.where(Lm.max(1) > 0.3)[0]; ly = int(ys.max()) if len(ys) else int(OH * 0.2)
def centred(text, y, font, fill):
    w = d.textlength(text, font=font); d.text(((OW - w) / 2, y), text, font=font, fill=fill); return y + font.size * 1.25
f1 = ImageFont.truetype(FONT % "Regular", int(30 * S))
f2 = ImageFont.truetype(FONT % "Light", int(21 * S))
y = centred("Vom rohen Klang zur schwebenden Drone-Atmosphäre", ly + 18 * S, f1, (32, 36, 30))
centred("Ambient-Instrument und Effekt  ·  VST3  ·  jeweils auch als Lite-Version mit einem Regler", y + 2 * S, f2, (62, 68, 58))

# ------------------------------------------------------------------ floating seeds, pollen and butterflies
def project(p):
    v = cam["vp"] @ np.array([p[0], p[1], p[2], 1.0], np.float32)
    return ((v[0] / v[3]) * 0.5 + 0.5) * OW, (1 - ((v[1] / v[3]) * 0.5 + 0.5)) * OH
fx = Image.new("RGBA", (OW, OH), (0, 0, 0, 0)); fd = ImageDraw.Draw(fx)
for i in range(34):                                      # dandelion seeds drifting like the dust of the logo
    px, py = rng.uniform(0, OW), rng.uniform(OH * 0.28, OH * 0.82)
    r = rng.uniform(3.5, 7) * S; a = int(rng.uniform(80, 170))
    for k in range(12):
        ang = k / 12 * 2 * math.pi + rng.uniform(-0.1, 0.1)
        fd.line([px, py, px + math.cos(ang) * r, py + math.sin(ang) * r], fill=(255, 255, 250, a), width=max(1, int(0.8 * S)))
    fd.line([px, py, px - 0.4 * r, py + 1.6 * r], fill=(240, 236, 220, a), width=max(1, int(S)))
for i in range(140):                                     # pollen
    px, py = rng.uniform(0, OW), rng.uniform(OH * 0.25, OH * 0.9); r = rng.uniform(1, 2.6) * S
    fd.ellipse([px - r, py - r, px + r, py + r], fill=(255, 250, 225, int(rng.uniform(90, 200))))
def butterfly(cx, cy, s, colr, ang):
    b = Image.new("RGBA", (int(60 * s), int(60 * s)), (0, 0, 0, 0)); bd = ImageDraw.Draw(b); c = 30 * s
    for sx in (-1, 1):
        bd.ellipse([c + sx * 2 * s - (16 * s if sx < 0 else 0), c - 15 * s, c + sx * 2 * s + (16 * s if sx > 0 else 0), c + 1 * s], fill=colr)
        bd.ellipse([c + sx * 2 * s - (11 * s if sx < 0 else 0), c - 1 * s, c + sx * 2 * s + (11 * s if sx > 0 else 0), c + 11 * s], fill=colr)
    bd.line([c, c - 13 * s, c, c + 9 * s], fill=(40, 36, 30, 255), width=max(1, int(1.6 * s)))
    b = b.rotate(ang, resample=Image.BICUBIC, expand=False)
    fx.alpha_composite(b, (int(cx - 30 * s), int(cy - 30 * s)))
for p, col_, ang in (((260, 160, 980), (252, 246, 232, 240), 18), ((1480, 220, -120), (246, 214, 92, 240), -24), ((2320, 140, 1060), (252, 248, 236, 235), 8)):
    bx, by = project(p); butterfly(bx, by, rng.uniform(0.75, 1.0) * S, col_, ang)
pil = Image.alpha_composite(pil, fx)

# ------------------------------------------------------------------ out-of-focus grass and flowers in the foreground
fg = Image.new("RGBA", (OW, OH), (0, 0, 0, 0)); gd = ImageDraw.Draw(fg)
for i in range(420):
    side = rng.random()
    bx = rng.uniform(-0.04, 0.16) * OW if side < 0.5 else rng.uniform(0.84, 1.04) * OW
    edge = min(abs(bx / OW), abs(1 - bx / OW))
    h = rng.uniform(0.08, 0.30) * OH * max(0.2, 1.0 - edge * 5.0)
    lean = rng.uniform(-0.25, 0.35) * h
    w = rng.uniform(5, 13) * S
    shade = rng.uniform(0.55, 1.0)
    c = (int(46 * shade), int(92 * shade), int(26 * shade), 255)
    pts = []
    for k in range(9):
        v = k / 8
        pts.append((bx + lean * v * v - w * (1 - v) * 0.5, OH - h * v))
    for k in range(8, -1, -1):
        v = k / 8
        pts.append((bx + lean * v * v + w * (1 - v) * 0.5, OH - h * v))
    gd.polygon(pts, fill=c)
for i in range(8):                                        # a few big blurry flowers
    side = rng.random()
    cx = rng.uniform(0.0, 0.1) * OW if side < 0.5 else rng.uniform(0.9, 1.0) * OW
    cy = OH - rng.uniform(0.06, 0.24) * OH; r = rng.uniform(10, 20) * S
    colf = (250, 244, 228, 255) if rng.random() < 0.6 else (246, 206, 70, 255)
    for k in range(6):
        a = k / 6 * 2 * math.pi
        gd.ellipse([cx + math.cos(a) * r * 0.9 - r * 0.6, cy + math.sin(a) * r * 0.9 - r * 0.6,
                    cx + math.cos(a) * r * 0.9 + r * 0.6, cy + math.sin(a) * r * 0.9 + r * 0.6], fill=colf)
    gd.ellipse([cx - r * 0.45, cy - r * 0.45, cx + r * 0.45, cy + r * 0.45], fill=(236, 170, 40, 255))
fg = fg.filter(ImageFilter.GaussianBlur(9 * S))
pil = Image.alpha_composite(pil, fg)

# ------------------------------------------------------------------ one line under each plugin
cap = Image.new("RGBA", (OW, OH), (0, 0, 0, 0)); cd = ImageDraw.Draw(cap)
fn = ImageFont.truetype(FONT % "SemiBold", int(22 * S)); fd2 = ImageFont.truetype(FONT % "Regular", int(16.5 * S))
CAPS = {"synth": ("drONE", "Ambient-Drone-Synthesizer: macht aus Akkorden", "schwebende, granulare Klangflächen"),
        "fx": ("drONE FX", "Effekt für jede Spur: Granular-Wolke, Raum,", "Shimmer, Spectral Freeze und Tape"),
        "slite": ("drONE Lite", "Ein Regler: vom rohen Synth-Ton", "zur Drone-Atmosphäre"),
        "flite": ("drONE FX Lite", "Ein Regler: jede Spur", "wird zur Drone-Atmosphäre")}
DIMS = {"synth": (960, 798), "fx": (960, 670), "slite": (520, 400), "flite": (520, 400)}
CAP_Y = max(project((Mp @ np.array([DIMS[k][0] / 2, 0, DIMS[k][1] + 30, 1], np.float32))[:3])[1] for k, Mp in PL) + 22 * S
for kind, Mp in PL:
    w_, h_ = DIMS[kind]
    c = Mp @ np.array([w_ / 2, 0, h_ + 40, 1], np.float32)
    px, py = project(c[:3])
    py = CAP_Y
    name, l1, l2 = CAPS[kind]
    lines = [(name, fn), (l1, fd2), (l2, fd2)]
    widths = [cd.textlength(s_, font=f_) for s_, f_ in lines]
    bw = max(widths) + 30 * S; bh = (fn.size + 2 * fd2.size) * 1.32 + 18 * S
    cd.rounded_rectangle([px - bw / 2, py, px + bw / 2, py + bh], radius=10 * S, fill=(18, 22, 14, 150))
    yy0 = py + 9 * S
    for (s_, f_), w__ in zip(lines, widths):
        cd.text((px - w__ / 2, yy0), s_, font=f_, fill=(244, 242, 232, 255) if f_ is fn else (214, 220, 204, 255))
        yy0 += f_.size * 1.32
pil = Image.alpha_composite(pil, cap)

out = pil.convert("RGB")
out.save(OUTF)
print("wrote", OUTF, out.size)
