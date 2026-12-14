"""Promo still without text: the four plugins in an old, overgrown greenhouse. Weathered wooden trusses and a
glazed roof frame, ivy and hanging vines, tall grass with blue and white flower bushes, warm sun streaming
through the roof in beams, monarch butterflies and dust in the light.
usage: VIZ_W=3840 VIZ_H=2160 python3 promo3.py <export_dir> <out.png> [frame]
"""
import os, sys, math
import numpy as np, cv2
from PIL import Image, ImageDraw, ImageFilter
EXP, OUTF = sys.argv[1], sys.argv[2]
FRAME = int(sys.argv[3]) if len(sys.argv) > 3 else 1290
sys.argv = [sys.argv[0], EXP, os.path.dirname(os.path.abspath(OUTF))]
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import viz2 as V
import model3d_v2 as m3

OW, OH = V.OW, V.OH
S = OW / 1920.0
place = V.place
rng = np.random.default_rng(21)

PL = [("synth", place(-40, 0, 5, 480, 400)), ("fx", place(1010, 50, -5, 480, 335)),
      ("slite", place(-600, 560, 12, 260, 200)), ("flite", place(2010, 600, -12, 260, 200))]
t = FRAME / V.FPS

# ------------------------------------------------------------------ the greenhouse (boxes)
X0, X1, XM = -1900.0, 3800.0, 950.0          # side walls, ridge
YE, YR = 2000.0, 4100.0                       # eaves, ridge height
Z0, Z1, BAY = -4200.0, 4400.0, 950.0          # back wall, front, truss spacing
WOOD = (0.20, 0.15, 0.10); IRON = (0.13, 0.14, 0.13); MOSS = (0.16, 0.20, 0.09)
def beam(p0, p1, w, h, col, ro=0.75, me=0.0):
    p0 = np.array(p0, np.float32); p1 = np.array(p1, np.float32)
    d = p1 - p0; L = float(np.linalg.norm(d)); x = d / L
    up = np.array([0, 1, 0], np.float32) if abs(x[1]) < 0.95 else np.array([1, 0, 0], np.float32)
    z = np.cross(x, up); z /= np.linalg.norm(z); y = np.cross(z, x)
    B = np.eye(4, dtype=np.float32); B[:3, 0] = x; B[:3, 1] = y; B[:3, 2] = z; B[:3, 3] = p0
    return (B @ m3.scale(L, h, w) @ m3.translate(0, -0.5, -0.5), col, ro, me)
E = []
zs = np.arange(Z0, Z1 + 1, BAY)
for z in zs:                                                        # trusses
    E.append(beam((X0, -61, z), (X0, YE, z), 110, 110, WOOD))        # posts
    E.append(beam((X1, -61, z), (X1, YE, z), 110, 110, WOOD))
    E.append(beam((X0, YE, z), (XM, YR, z), 90, 130, WOOD))          # rafters
    E.append(beam((X1, YE, z), (XM, YR, z), 90, 130, WOOD))
    E.append(beam((X0 + 500, YE + 410, z), (X1 - 500, YE + 410, z), 70, 80, WOOD))   # collar tie
    E.append(beam((XM, YE + 410, z), (XM, YR, z), 60, 60, IRON))     # king post
for k in range(1, 6):                                               # purlins along the roof
    f = k / 6
    for xa in (X0, X1):
        p = (xa + (XM - xa) * f, YE + (YR - YE) * f)
        E.append(beam((p[0], p[1] + 40, Z0), (p[0], p[1] + 40, Z1), 55, 55, IRON, 0.6, 0.3))
E.append(beam((XM, YR + 40, Z0), (XM, YR + 40, Z1), 80, 80, WOOD))                     # ridge beam
for z in zs[:-1]:                                                   # glazing bars between the rafters
    for k in (1, 2):
        zz = z + BAY * k / 3
        for xa in (X0, X1):
            E.append(beam((xa, YE + 30, zz), (XM, YR + 30, zz), 30, 30, IRON, 0.55, 0.3))
for xa in (X0, X1):                                                 # side walls: rails and mullions
    for y in (650, 1350, YE):
        E.append(beam((xa, y, Z0), (xa, y, Z1), 70, 70, WOOD))
    for z in zs[:-1]:
        for k in (1, 2):
            E.append(beam((xa, -61, z + BAY * k / 3), (xa, YE, z + BAY * k / 3), 30, 30, IRON, 0.55, 0.3))
for x in np.linspace(X0, X1, 9):                                    # back wall
    E.append(beam((x, -61, Z0), (x, YE + (YR - YE) * (1 - abs(x - XM) / (XM - X0)), Z0), 45, 45, IRON, 0.55, 0.3))
for y in (650, 1350, YE):
    E.append(beam((X0, y, Z0), (X1, y, Z0), 60, 60, WOOD))
E.append(beam((X0, 260, Z0 - 40), (X1, 260, Z0 - 40), 60, 600, MOSS, 0.9))               # low brick/mossy base

# ------------------------------------------------------------------ render
R = m3.Renderer(OW, OH, samples=4)
R.extras = E
R.meadow.flower_rate = 0.03
R.meadow.fpal = 1
R.meadow.fscale = 1.7
R.meadow.umbel_scale = 1.6
R.meadow.lush = 0.9
R.meadow.clusters = [(-1250, 1000, 8), (-700, -300, 6), (250, -700, 5), (1600, -900, 7), (2700, -300, 6),
                     (3150, 1200, 8), (-1350, -1700, 6), (2500, -2300, 7), (900, -2600, 5), (3250, 1900, 5), (-1150, 1800, 6),
                     (-300, -1500, 5), (3000, -1500, 6)]
for kind, _ in PL:
    img, sc = V.load(kind, FRAME); R.update(kind, img, sc)
EYE, PITCH, YAW, FOV = np.array([960.0, 1150.0, 2500.0], np.float32), 19.0, 0.0, 60.0
fwd = np.array([math.sin(math.radians(YAW)) * math.cos(math.radians(PITCH)), -math.sin(math.radians(PITCH)),
                -math.cos(math.radians(YAW)) * math.cos(math.radians(PITCH))], np.float32)
Vw = m3.look_at(EYE, EYE + fwd * 1000.0)
Pm = m3.perspective(FOV, OW / OH, 40.0, 80000.0)
DIST = float(np.linalg.norm(EYE - np.array([925.0, 0.0, 420.0], np.float32)))
cam = dict(eye=EYE, vp=Pm @ Vw, dist=DIST, target=EYE + fwd * DIST, view=Vw)
SUN_AZ, SUN_EL = 174.0, 9.0
L = m3.make_sun((900, 0, 0), SUN_AZ, SUN_EL, 6200, power=1.25, time=t + 3.0, clouds=0.0, fog=0.00003)
L["col"] = np.array([1.0, 0.86, 0.62]) * 3.6          # warm late sun
L["ambient"] = 0.55; L["fogCol"] = (0.86, 0.84, 0.76); L["skyCol"] = (0.80, 0.80, 0.74); L["gndCol"] = (0.07, 0.12, 0.03)
col, dist = R.render(cam, L, PL)
img = np.clip(np.nan_to_num(col, nan=0.0, posinf=8.0, neginf=0.0), 0, 8) ** (1 / 2.2) * 255
img = cv2.cvtColor(img.astype(np.float32), cv2.COLOR_RGB2BGR)
img = V.dof(img, dist, DIST, 0.12)
dfull = cv2.resize(dist, (OW, OH), interpolation=cv2.INTER_NEAREST)
yy, xx = np.mgrid[0:OH, 0:OW].astype(np.float32)

def project(p):
    v = cam["vp"] @ np.array([p[0], p[1], p[2], 1.0], np.float32)
    return ((v[0] / v[3]) * 0.5 + 0.5) * OW, (1 - ((v[1] / v[3]) * 0.5 + 0.5)) * OH, v[3]

# ------------------------------------------------------------------ bright sky through the glass, a little dirty
sky = (dfull > 1e5).astype(np.float32)
sd = np.array([math.sin(math.radians(SUN_AZ)) * math.cos(math.radians(SUN_EL)), math.sin(math.radians(SUN_EL)),
               math.cos(math.radians(SUN_AZ)) * math.cos(math.radians(SUN_EL))], np.float32)
sx, sy, sw = project(EYE + sd * 60000.0)
if sw < 0: sx, sy = OW * 0.62, -OH * 0.15
glow = np.exp(-np.hypot((xx - sx) / OW, (yy - sy) / OH) * 2.4)
skycol = np.stack([200 + 50 * glow, 228 + 25 * glow, 236 + 18 * glow], -1)            # BGR warm white
grime = cv2.GaussianBlur(np.random.default_rng(2).random((OH // 6, OW // 6)).astype(np.float32), (0, 0), 6)
grime = cv2.resize(grime, (OW, OH), interpolation=cv2.INTER_CUBIC)
skycol = skycol * (0.94 + 0.12 * (grime[..., None] - 0.5))
img = img * (1 - sky[..., None]) + skycol * sky[..., None]

# ------------------------------------------------------------------ ivy on posts and rafters, vines hanging from the roof
leafimg = Image.new("RGBA", (OW, OH), (0, 0, 0, 0)); ld = ImageDraw.Draw(leafimg)
def leaf(x, y, r, a, colr):
    pts = []
    for k in range(10):
        th = k / 10 * 2 * math.pi
        rr = r * (1.0 if k % 5 in (0, 2, 3) else 0.6)
        pts.append((x + math.cos(th + a) * rr, y + math.sin(th + a) * rr * 0.8))
    ld.polygon(pts, fill=colr)
def leafcol(lit):
    base = np.array([34, 70, 22]) * (0.6 + 0.4 * rng.random())
    hi = np.array([150, 190, 70])
    c = base * (1 - lit) + hi * lit
    return tuple(int(v) for v in c) + (255,)
def ivy_along(p0, p1, n, spread, size, lit=0.25):
    for i in range(n):
        f = rng.random()
        p = np.array(p0) + (np.array(p1) - np.array(p0)) * f
        x, y, w = project(p)
        if w <= 0 or not (-50 < x < OW + 50 and -50 < y < OH + 50): continue
        sc = 2600.0 / max(300.0, w)
        x += rng.normal(0, spread * sc * S); y += rng.normal(0, spread * sc * S)
        leaf(x, y, size * sc * S * rng.uniform(0.6, 1.2), rng.uniform(0, 6.28), leafcol(lit * rng.random()))
for z in zs:
    if z > EYE[2] - 200: continue
    for xa in (X0, X1):
        ivy_along((xa, -61, z), (xa, YE * rng.uniform(0.5, 1.0), z), 260, 7, 5.5, 0.35)     # climbing the posts
        ivy_along((xa, YE, z), ((xa + XM) / 2, (YE + YR) / 2, z), 160, 6, 4.5, 0.5)       # onto the rafters
for xa in (X0, X1):                                                  # ivy along the low walls and rails
    ivy_along((xa, 0, Z0), (xa, 0, EYE[2] - 600), 900, 14, 6, 0.3)
    ivy_along((xa, 650, Z0), (xa, 650, EYE[2] - 600), 500, 9, 5, 0.3)
ivy_along((X0, 260, Z0), (X1, 260, Z0), 600, 10, 4.5, 0.3)
# hanging vines
for i in range(46):
    z = rng.uniform(Z0 + 300, EYE[2] - 900)
    side = X0 if rng.random() < 0.5 else X1
    f = rng.uniform(0.05, 0.75)
    top = np.array([side + (XM - side) * f, YE + (YR - YE) * f, z])
    length = rng.uniform(500, 1500)
    pts = []
    for k in range(24):
        v = k / 23
        p = top + np.array([math.sin(v * 3 + i) * 40, -length * v, 0.0])
        x, y, w = project(p)
        if w > 0: pts.append((x, y, w))
    if len(pts) < 4: continue
    ld.line([(p[0], p[1]) for p in pts], fill=(40, 60, 28, 230), width=max(1, int(1.2 * S)))
    for x, y, w in pts[1:]:
        sc = 2600.0 / max(300.0, w)
        for _ in range(2):
            leaf(x + rng.normal(0, 4 * sc * S), y + rng.normal(0, 3 * sc * S), 4.2 * sc * S * rng.uniform(0.6, 1.1),
                 rng.uniform(0, 6.28), leafcol(rng.random() * 0.8))
leafimg = leafimg.filter(ImageFilter.GaussianBlur(0.6 * S))
pil = Image.fromarray(cv2.cvtColor(np.clip(img, 0, 255).astype(np.uint8), cv2.COLOR_BGR2RGB)).convert("RGBA")
pil = Image.alpha_composite(pil, leafimg)
img = cv2.cvtColor(np.array(pil.convert("RGB")), cv2.COLOR_RGB2BGR).astype(np.float32)

# ------------------------------------------------------------------ light shafts through the roof (radial blur of the open sky)
bright = (sky * glow ** 1.5).astype(np.float32)
small = cv2.resize(bright, (OW // 4, OH // 4), interpolation=cv2.INTER_AREA)
cxs, cys = sx / 4, sy / 4
acc = np.zeros_like(small)
for k in range(48):
    s_ = 1.0 - k * 0.018
    M = np.float32([[s_, 0, cxs * (1 - s_)], [0, s_, cys * (1 - s_)]])
    acc += cv2.warpAffine(small, M, (small.shape[1], small.shape[0]), flags=cv2.INTER_LINEAR) * (0.97 ** k)
acc = acc / max(1e-3, float(acc.max())) * 0.85
shafts = cv2.resize(cv2.GaussianBlur(acc, (0, 0), 1.5), (OW, OH))
img = img + shafts[..., None] ** 1.3 * np.array([70, 130, 175], np.float32)
img = V.grade(img, 3)
img = img * np.array([0.93, 1.0, 1.04], np.float32)                  # warm

# ------------------------------------------------------------------ butterflies and dust in the light
fx = Image.new("RGBA", (OW, OH), (0, 0, 0, 0)); fd = ImageDraw.Draw(fx)
for i in range(260):
    px, py = rng.uniform(0, OW), rng.uniform(0, OH * 0.85); r = rng.uniform(0.8, 2.4) * S
    a = int(min(255, 60 + 200 * float(shafts[min(OH - 1, int(py)), min(OW - 1, int(px))])))
    fd.ellipse([px - r, py - r, px + r, py + r], fill=(255, 236, 190, a))
def monarch(cx, cy, s, ang, open_):
    b = Image.new("RGBA", (int(80 * s), int(80 * s)), (0, 0, 0, 0)); bd = ImageDraw.Draw(b); c = 40 * s
    for sx_ in (-1, 1):
        fw = [(c, c - 2 * s), (c + sx_ * 28 * s * open_, c - 20 * s), (c + sx_ * 34 * s * open_, c - 8 * s), (c + sx_ * 20 * s * open_, c + 2 * s)]
        hw = [(c, c), (c + sx_ * 20 * s * open_, c + 4 * s), (c + sx_ * 18 * s * open_, c + 16 * s), (c + sx_ * 6 * s * open_, c + 14 * s)]
        bd.polygon(fw, fill=(232, 128, 30, 255), outline=(30, 20, 14, 255)); bd.polygon(hw, fill=(222, 116, 26, 255), outline=(30, 20, 14, 255))
        bd.line([fw[0], fw[2]], fill=(40, 24, 14, 255), width=max(1, int(1.2 * s)))
        for k in range(4):
            px_ = c + sx_ * (30 - k * 5) * s * open_; py_ = c - (16 - k * 4) * s
            bd.ellipse([px_ - 1.4 * s, py_ - 1.4 * s, px_ + 1.4 * s, py_ + 1.4 * s], fill=(245, 240, 230, 255))
    bd.line([c, c - 10 * s, c, c + 12 * s], fill=(25, 18, 12, 255), width=max(1, int(2.4 * s)))
    b = b.rotate(ang, resample=Image.BICUBIC)
    fx.alpha_composite(b, (int(cx - 40 * s), int(cy - 40 * s)))
for p, ang, op in (((-500, 900, 300), 20, 1.0), ((300, 1300, -600), -30, 0.6), ((1650, 700, -200), 10, 0.85),
                   ((2600, 1100, 400), -15, 1.0), ((820, 420, 900), 35, 0.7), ((2100, 1600, -1600), 5, 0.5), ((-1100, 1500, -1200), -25, 0.9)):
    x, y, w = project(p)
    if w > 0: monarch(x, y, S * 1700.0 / w * rng.uniform(0.8, 1.1), ang, op)
fx = fx.filter(ImageFilter.GaussianBlur(0.4 * S))
pil = Image.fromarray(cv2.cvtColor(np.clip(img, 0, 255).astype(np.uint8), cv2.COLOR_BGR2RGB)).convert("RGBA")
pil = Image.alpha_composite(pil, fx)

# ------------------------------------------------------------------ soft out-of-focus leaves and grass at the edges of the frame
fg = Image.new("RGBA", (OW, OH), (0, 0, 0, 0)); gd = ImageDraw.Draw(fg)
for i in range(300):
    side = rng.random()
    bx = rng.uniform(-0.03, 0.12) * OW if side < 0.5 else rng.uniform(0.88, 1.03) * OW
    h = rng.uniform(0.08, 0.28) * OH; lean = rng.uniform(-0.3, 0.3) * h; w = rng.uniform(6, 14) * S
    sh = rng.uniform(0.35, 0.8)
    pts = [(bx + lean * (k / 8) ** 2 - w * (1 - k / 8) * 0.5, OH - h * k / 8) for k in range(9)]
    pts += [(bx + lean * (k / 8) ** 2 + w * (1 - k / 8) * 0.5, OH - h * k / 8) for k in range(8, -1, -1)]
    gd.polygon(pts, fill=(int(40 * sh), int(84 * sh), int(22 * sh), 255))
for i in range(10):                                     # big ferns / leaves hanging into the top corners
    cx = rng.uniform(-0.02, 0.1) * OW if i % 2 == 0 else rng.uniform(0.9, 1.02) * OW
    cy = rng.uniform(-0.02, 0.12) * OH; r = rng.uniform(26, 48) * S
    sh = rng.uniform(0.25, 0.5)
    for k in range(7):
        leaf_x = cx + rng.normal(0, r); leaf_y = cy + rng.normal(0, r * 0.7)
        pts = []
        for j in range(12):
            th = j / 12 * 2 * math.pi
            pts.append((leaf_x + math.cos(th) * r * 0.9, leaf_y + math.sin(th) * r * 0.45))
        gd.polygon(pts, fill=(int(30 * sh), int(64 * sh), int(20 * sh), 255))
fg = fg.filter(ImageFilter.GaussianBlur(8 * S))
pil = Image.alpha_composite(pil, fg)
pil.convert("RGB").save(OUTF)
print("wrote", OUTF, pil.size)
