"""drONE visualizer: the real plugin UI (frames from drone_trailer) as a 3D object under dramatic light.
No text, only the logo at the start and the end.
usage: python3 visualizer_comp.py <trailer_dir> <out_dir> [scene ...] [--still t1,t2,...]
"""
import sys, os, math, subprocess
import numpy as np, cv2
from PIL import Image, ImageDraw, ImageFont

SRC = sys.argv[1]; OUT = sys.argv[2]
OW, OH, FPS = 1920, 1080, 30
FOCAL = 1700.0
XF = 4          # short dissolve at cuts (most cuts are hard, on the beat)

def P(yaw=0, pitch=0, roll=0, d=3, u=.5, v=.5, ox=0, oy=0):
    return dict(yaw=yaw, pitch=pitch, roll=roll, d=d, u=u, v=v, ox=ox, oy=oy)

# light: spot centre path in screen fractions (x0,y0)->(x1,y1), radius fraction, ambient level, cyclorama on/off
SHOTS = [
  dict(name="v01", t0=0.0, t1=3.0, planes=[("synth", [(0, P(-38, -22, 6, 0.62, .50, .46)), (3, P(-30, -18, 5, 0.55, .50, .45))])],
       light=((.75, .1), (.45, .45), .30, .04), dof=(.5, .5, .10), xf=False),
  dict(name="v02", t0=3.0, t1=6.0, planes=[], logo=True, light=((.3, .5), (.7, .5), .45, .0)),
  dict(name="v03", t0=6.0, t1=9.0, planes=[("synth", [(6, P(34, 24, -6, 3.6, ox=0.15, oy=0.05)), (9, P(24, 20, -4, 3.2, ox=0.12, oy=0.05))])],
       light=((.25, .2), (.45, .3), .55, .10), cyc=(.30, .62, .55)),
  dict(name="v04", t0=9.0, t1=12.0, planes=[("synth", [(9, P(24, 30, -4, 0.80, .12, .20)), (12, P(14, 28, -3, 0.78, .30, .20))])],
       light=((.2, .3), (.7, .45), .35, .05), dof=(.5, .48, .14)),
  dict(name="v05", t0=12.0, t1=15.0, planes=[("synth", [(12, P(-10, 42, 2, 0.85, .40, .70)), (15, P(-2, 38, 1, 0.80, .58, .70))])],
       light=((.6, .2), (.4, .5), .32, .04), dof=(.5, .52, .12)),
  dict(name="v06", t0=15.0, t1=18.0, planes=[("synth", [(15, P(-42, 8, 3, 1.0, .50, .28)), (15.5, P(-16, 5, 1, 0.92, .50, .28)), (18, P(-10, 3, 0, 0.80, .50, .27))])],
       light=((.1, .2), (.55, .4), .40, .05), dof=(.5, .45, .16)),
  dict(name="v07", t0=18.0, t1=21.0, planes=[("synth", [(18, P(-28, -24, 4, 0.85, .40, .70)), (21, P(-18, -20, 3, 0.78, .62, .70))])],
       light=((.3, .7), (.7, .5), .35, .05), dof=(.5, .5, .13)),
  dict(name="v08", t0=21.0, t1=24.0, planes=[("synth", [(21, P(4, 62, 0, 0.75, .20, .555)), (24, P(2, 60, 0, 0.72, .80, .555))])],
       light=((.0, .5), (1.0, .5), .30, .03), dof=(.5, .5, .10)),
  dict(name="v09", t0=24.0, t1=27.0, planes=[("synth", [(24, P(48, 34, -6, 0.62, .20, .90)), (27, P(42, 30, -5, 0.60, .52, .90))])],
       light=((.8, .3), (.4, .5), .35, .04), dof=(.5, .55, .12)),
  dict(name="v10", t0=27.0, t1=30.0, planes=[("synth", [(27, P(18, 30, -2, 1.30, .55, .80)), (30, P(10, 26, -1, 1.15, .52, .80))])],
       light=((.3, .25), (.6, .35), .40, .06), dof=(.5, .5, .22)),
  dict(name="v11", t0=30.0, t1=33.0, planes=[("synth", [(30, P(-62, 12, 4, 3.0, ox=-0.1)), (33, P(-52, 10, 3, 2.8, ox=-0.1))])],
       light=((.7, .2), (.6, .3), .45, .06), cyc=(.70, .55, .50)),
  dict(name="v12", t0=33.0, t1=36.0, planes=[("synth", [(33, P(28, 18, -4, 3.4, ox=0.1)), (36, P(20, 15, -3, 3.1, ox=0.1))])],
       light=((.5, .15), (.45, .25), .45, .03), cyc=(.45, .60, .45)),
  dict(name="v13", t0=36.0, t1=39.0, planes=[("synth", [(36, P(12, 36, -2, 0.80, .66, .69)), (39, P(4, 32, -1, 0.74, .74, .69))])],
       light=((.2, .4), (.6, .5), .33, .03), dof=(.5, .5, .12)),
  dict(name="v14", t0=39.0, t1=42.0, planes=[("synth", [(39, P(-20, 10, 2, 0.78, .50, .26)), (42, P(-12, 6, 1, 0.66, .52, .25))])],
       light=((.5, .2), (.5, .5), .35, .03), dof=(.5, .45, .14), glitch_in=True),
  dict(name="v15", t0=42.0, t1=45.0, planes=[("fx", [(42, P(-30, 22, 4, 3.2, ox=-0.1, oy=0.05)), (45, P(-20, 18, 3, 2.9, ox=-0.1, oy=0.05))])],
       light=((.3, .2), (.5, .3), .55, .10), cyc=(.55, .60, .55), glitch_in=True),
  dict(name="v16", t0=45.0, t1=48.0, planes=[("fx", [(45, P(22, 30, -3, 0.85, .22, .84)), (48, P(14, 28, -2, 0.80, .36, .84))])],
       light=((.2, .4), (.5, .4), .35, .04), dof=(.5, .5, .14)),
  dict(name="v17", t0=48.0, t1=56.0, planes=[("synth", [(48, P(20, 16, -2, 5.6, ox=-1.10, oy=0.05)), (56, P(14, 12, -1, 5.0, ox=-1.02, oy=0.05))]),
                                             ("fx", [(48, P(-20, 16, 2, 5.6, ox=1.10, oy=0.15)), (56, P(-14, 12, 1, 5.0, ox=1.02, oy=0.15))])],
       light=((.5, .2), (.5, .3), .55, .08), cyc=(.50, .58, .70), end_logo=True),
]

def ease(x):
    x = min(1.0, max(0.0, x)); return x * x * (3 - 2 * x)

def pose_at(keys, t):
    if t <= keys[0][0]: return keys[0][1]
    for (ta, a), (tb, b) in zip(keys, keys[1:]):
        if t <= tb:
            k = (t - ta) / (tb - ta)
            k = k if len(keys) == 2 else ease(k)   # two-key shots drift linearly (constant slow move), longer ones ease
            return {n: a[n] + (b[n] - a[n]) * k for n in a}
    (ta, a), (tb, b) = keys[-2], keys[-1]
    k = 1 + (t - tb) / (tb - ta)
    return {n: a[n] + (b[n] - a[n]) * k for n in a}

def rot(yaw, pitch, roll):
    y, p, r = map(math.radians, (yaw, pitch, roll))
    Ry = np.array([[math.cos(y), 0, math.sin(y)], [0, 1, 0], [-math.sin(y), 0, math.cos(y)]])
    Rx = np.array([[1, 0, 0], [0, math.cos(p), -math.sin(p)], [0, math.sin(p), math.cos(p)]])
    Rz = np.array([[math.cos(r), -math.sin(r), 0], [math.sin(r), math.cos(r), 0], [0, 0, 1]])
    return Ry @ Rx @ Rz

_cache = {}
def tex(src, f):
    if src == "synth" and 1254 <= f < 1290: f = 1253
    key = (src, f)
    if key not in _cache:
        g = f
        p = os.path.join(SRC, src, "%05d.jpg" % g)
        while not os.path.exists(p) and g > 0:
            g -= 1; p = os.path.join(SRC, src, "%05d.jpg" % g)
        if len(_cache) > 6: _cache.clear()
        _cache[key] = cv2.imread(p)
    return _cache[key]

yy, xx = np.mgrid[0:OH, 0:OW].astype(np.float32)

def project(pts):
    z = pts[:, 2]
    return np.stack([OW / 2 + FOCAL * pts[:, 0] / z, OH / 2 - FOCAL * pts[:, 1] / z], 1).astype(np.float32)

def plane_geo(texshape, pose, win=(0.0, 1.0, 0.0, 1.0)):
    th, tw = texshape[:2]
    Wd = 2.0; Hd = Wd * th / tw
    R = rot(pose["yaw"], pose["pitch"], pose["roll"])
    u, v = pose["u"], pose["v"]
    a0, a1, b0, b1 = win
    loc = np.array([[(a0 - u) * Wd, (v - b0) * Hd, 0], [(a1 - u) * Wd, (v - b0) * Hd, 0],
                    [(a1 - u) * Wd, (v - b1) * Hd, 0], [(a0 - u) * Wd, (v - b1) * Hd, 0]], np.float32)
    back = loc + np.array([0, 0, 0.085 * Wd], np.float32)
    off = np.array([pose["ox"], pose["oy"], pose["d"]], np.float32)
    F = (R @ loc.T).T + off; B = (R @ back.T).T + off
    return F, B, R

def draw_plane(frame, mask_acc, tx, pose, spot):
    th, tw = tx.shape[:2]
    # close-ups: only the part of the panel in front of the lens is drawn (shrink the window until it clears the near plane)
    win = (0.0, 1.0, 0.0, 1.0); full = True
    F, B, R = plane_geo(tx.shape, pose, win)
    hw = 0.5
    while F[:, 2].min() < 0.12 and hw > 0.05:
        full = False
        hw *= 0.85
        u, v = pose["u"], pose["v"]
        win = (max(0.0, u - hw), min(1.0, u + hw), max(0.0, v - hw * tw / th), min(1.0, v + hw * tw / th))
        F, B, R = plane_geo(tx.shape, pose, win)
    if F[:, 2].min() < 0.05: return None
    f2 = project(F); b2 = project(B)
    def lit(p):
        dx = (p[0] / OW - spot[0]); dy = (p[1] / OH - spot[1])
        return 0.25 + 1.0 * math.exp(-(dx * dx + dy * dy) / (2 * spot[2] ** 2))
    if full and B[:, 2].min() > 0.05:
        sides = [(0, 1, np.array([48, 48, 50.])), (1, 2, np.array([22, 36, 58.])), (2, 3, np.array([10, 10, 11.])), (3, 0, np.array([26, 42, 66.]))]
        order = sorted(sides, key=lambda s: -(B[s[0], 2] + B[s[1], 2]))
        for i, j, col in order:
            quad = np.array([f2[i], f2[j], b2[j], b2[i]])
            c = col * lit((f2[i] + f2[j]) / 2)
            cv2.fillConvexPoly(frame, quad.astype(np.int32), tuple(float(x) for x in c), cv2.LINE_AA)
    x0, x1 = int(win[0] * tw), int(win[1] * tw); y0, y1 = int(win[2] * th), int(win[3] * th)
    src = tx[y0:y1, x0:x1]
    scale = np.linalg.norm(f2[1] - f2[0]) / max(1, (x1 - x0))
    if scale < 0.5: src = cv2.resize(src, (max(1, (x1 - x0) // 2), max(1, (y1 - y0) // 2)), interpolation=cv2.INTER_AREA)
    sh, sw = src.shape[:2]
    M = cv2.getPerspectiveTransform(np.float32([[0, 0], [sw, 0], [sw, sh], [0, sh]]), f2)
    warped = cv2.warpPerspective(src, M, (OW, OH), flags=cv2.INTER_LINEAR)
    mask = np.zeros((OH, OW), np.float32)
    cv2.fillConvexPoly(mask, np.clip(f2, -30000, 30000).astype(np.int32), 1.0, cv2.LINE_AA)
    m3 = mask[..., None]
    frame[:] = frame * (1 - m3) + warped.astype(np.float32) * m3
    mask_acc[:] = np.maximum(mask_acc, mask)
    if full: cv2.line(frame, tuple(f2[0].astype(int)), tuple(f2[1].astype(int)), (150, 155, 160), 1, cv2.LINE_AA)
    return f2

# ----------------------------------------------------------------------------- logo
FONT_L = "/usr/share/fonts/truetype/google-fonts/ofl/firasans/FiraSans-Light.ttf"
FONT_M = "/usr/share/fonts/truetype/google-fonts/ofl/firasans/FiraSans-Medium.ttf"
def make_logo(size):
    img = Image.new("L", (OW, OH), 0); d = ImageDraw.Draw(img)
    fT = ImageFont.truetype(FONT_L, size); fM = ImageFont.truetype(FONT_M, size)
    wdr = d.textlength("dr", font=fT); wne = d.textlength("NE", font=fM) + 3 * size * 0.06
    r = size * 0.27
    w = wdr + 6 + 2 * r + 10 + wne
    x = OW / 2 - w / 2; y = OH / 2 - size * 0.62
    d.text((x, y), "dr", font=fT, fill=255)
    cx = x + wdr + 6 + r; cy = y + size * 0.62
    d.ellipse([cx - r, cy - r, cx + r, cy + r], outline=255, width=max(3, size // 26))
    d.ellipse([cx - r * .2, cy - r * .2, cx + r * .2, cy + r * .2], fill=255)
    xx2 = cx + r + 10
    for ch in "NE":
        d.text((xx2, y), ch, font=fM, fill=255); xx2 += d.textlength(ch, font=fM) + size * 0.06
    return np.array(img).astype(np.float32) / 255.0
LOGO = make_logo(170)
LOGO_GLOW = cv2.GaussianBlur(LOGO, (0, 0), 22)

# ----------------------------------------------------------------------------- grade
GRAIN = [np.random.default_rng(i).normal(0, 1, (OH // 2, OW // 2)).astype(np.float32) for i in range(8)]
rr = np.sqrt(((xx - OW / 2) / OW) ** 2 + ((yy - OH / 2) / OH) ** 2)
VIG = np.clip(1.15 - rr * 1.25, 0.25, 1.0)[..., None]

def grade(img, f):
    # mostly monochrome, a little colour left (LEDs, scope traces), crushed blacks, soft bloom
    gray = cv2.cvtColor(np.clip(img, 0, 255).astype(np.uint8), cv2.COLOR_BGR2GRAY).astype(np.float32)[..., None]
    img = gray + (img - gray) * 0.32
    img = img * VIG
    x = np.clip(img / 255.0, 0, 1)
    x = np.clip((x - 0.03) / 0.97, 0, 1)
    x = x * x * (3 - 2 * x) * 0.55 + x * 0.45          # S-curve
    img = x * 255
    small = cv2.resize(img, (OW // 4, OH // 4), interpolation=cv2.INTER_AREA)
    hi = np.clip(small - 195, 0, None)
    bloom = cv2.resize(cv2.GaussianBlur(hi, (0, 0), 6), (OW, OH))
    img = img + bloom * 0.55
    g = cv2.resize(GRAIN[f % 8], (OW, OH), interpolation=cv2.INTER_NEAREST)[..., None]
    img = img + g * (4.0 + 0.02 * img)
    return img

def glitch(img, f, strength):
    rng = np.random.default_rng(f)
    out = img.copy()
    s = int(14 * strength)
    out[..., 2] = np.roll(img[..., 2], s, axis=1)
    out[..., 0] = np.roll(img[..., 0], -s, axis=1)
    for _ in range(int(8 * strength)):
        y0 = rng.integers(0, OH - 40); h = rng.integers(4, 40); dx = int(rng.integers(-80, 80) * strength)
        out[y0:y0 + h] = np.roll(out[y0:y0 + h], dx, axis=1)
    return out

# ----------------------------------------------------------------------------- frame
def render_shot(shot, t, f):
    k = (t - shot["t0"]) / (shot["t1"] - shot["t0"])
    (x0, y0), (x1, y1), rad, amb = shot["light"]
    sx, sy = x0 + (x1 - x0) * ease(k), y0 + (y1 - y0) * ease(k)
    spot = (sx, sy, rad)
    frame = np.zeros((OH, OW, 3), np.float32) + 3.0
    if shot.get("cyc"):     # studio backdrop: one bright pool on a seamless background, the rest falls to black
        cx, cy, cr = shot["cyc"]
        d2 = ((xx / OW - cx) / cr) ** 2 + ((yy / OH - cy) / (cr * 0.85)) ** 2
        pool = np.exp(-d2 * 1.6)[..., None]
        frame += pool * np.array([150, 152, 156], np.float32)
    mask = np.zeros((OH, OW), np.float32)
    planes = [(src, pose_at(keys, t)) for src, keys in shot["planes"]]
    planes.sort(key=lambda p: -p[1]["d"])
    if shot.get("cyc") and planes:
        # contact shadow of the instrument on the backdrop
        tmp = np.zeros_like(frame); sm = np.zeros_like(mask)
        for src, pose in planes: draw_plane(tmp, sm, tex(src, f), pose, spot)
        sh = cv2.GaussianBlur(cv2.resize(sm, (OW // 4, OH // 4)), (0, 0), 10)
        sh = cv2.resize(np.roll(np.roll(sh, 18, axis=0), 14, axis=1), (OW, OH))[..., None]
        frame *= (1 - 0.85 * sh)
    face = np.zeros((OH, OW), np.float32)
    for src, pose in planes:
        draw_plane(frame, face, tex(src, f), pose, spot)
    # dramatic key light on the instrument: a moving spot, strong fall-off, ambient almost black
    if planes:
        d2 = ((xx / OW - sx) ** 2 + ((yy / OH - sy) * 0.75) ** 2) / (2 * rad * rad)
        L = max(amb, 0.10) + (1.15 - max(amb, 0.10)) * np.exp(-d2)
        Lm = (1 - face) + face * L
        frame *= Lm[..., None]
    if shot.get("dof"):
        fx, fy, fr = shot["dof"]
        small = cv2.resize(frame, (OW // 4, OH // 4), interpolation=cv2.INTER_AREA)
        b1 = cv2.resize(cv2.GaussianBlur(small, (0, 0), 2.0), (OW, OH))
        b2 = cv2.resize(cv2.GaussianBlur(small, (0, 0), 6.0), (OW, OH))
        dd = np.abs(yy / OH - fy) * 1.0 + np.abs(xx / OW - fx) * 0.25
        w1 = np.clip((dd - fr) / 0.10, 0, 1)[..., None]
        w2 = np.clip((dd - fr - 0.12) / 0.15, 0, 1)[..., None]
        frame = frame * (1 - w1) + b1 * w1
        frame = frame * (1 - w2) + b2 * w2
    # motion blur for the fast camera moves (screen speed of the focus point)
    if planes:
        p_now = planes[0][1]; p_prev = pose_at(dict(shot["planes"])[planes[0][0]], t - 1 / FPS)
        dyaw = (p_now["yaw"] - p_prev["yaw"]) * 28 + (p_now["u"] - p_prev["u"]) * 900
        if abs(dyaw) > 6:
            n = int(min(61, abs(dyaw))) | 1
            k_ = np.zeros((1, n), np.float32); k_[0, :] = 1.0 / n
            small = cv2.resize(frame, (OW // 2, OH // 2), interpolation=cv2.INTER_AREA)
            frame = cv2.resize(cv2.filter2D(small, -1, cv2.resize(k_, (max(1, n // 2) | 1, 1))), (OW, OH))
    if shot.get("logo"):
        a = min(1.0, (t - shot["t0"]) / 0.8, (shot["t1"] - t) / 0.5)
        sweep = np.exp(-((xx - OW * (0.15 + 0.7 * k)) / 260.0) ** 2)
        lum = LOGO * (0.55 + 0.6 * sweep) * 235 + LOGO_GLOW * 60 * a
        frame += (lum * max(0.0, a))[..., None]
    if shot.get("end_logo"):
        a = ease((t - 51.0) / 1.2)
        if a > 0:
            frame *= (1 - 0.82 * a)
            lum = LOGO * 235 + LOGO_GLOW * 70
            frame += (lum * a)[..., None]
    return frame

def frame_at(i, f):
    shot = SHOTS[i]; t = f / FPS
    img = render_shot(shot, t, f)
    k = f - int(round(shot["t0"] * FPS))
    if i > 0 and k < XF and shot.get("xf", True) and not shot.get("glitch_in"):
        prev = render_shot(SHOTS[i - 1], t, f)
        a = (k + 1) / (XF + 1)
        img = prev * (1 - a) + img * a
    img = grade(img, f)
    if shot.get("glitch_in") and k < 5:
        img = glitch(img, f, 1.0 - k / 5)
    fade = 1.0
    if t < 1.2: fade = ease(t / 1.2)
    if t > 54.3: fade = 1 - ease((t - 54.3) / 1.7)
    return np.clip(img * fade, 0, 255).astype(np.uint8)

def render_scene(i):
    shot = SHOTS[i]
    f0, f1 = int(round(shot["t0"] * FPS)), int(round(shot["t1"] * FPS))
    tmp = os.path.join(OUT, shot["name"] + ".part.mp4")
    cmd = ["ffmpeg", "-y", "-loglevel", "error", "-f", "rawvideo", "-pix_fmt", "bgr24", "-s", f"{OW}x{OH}", "-r", str(FPS), "-i", "-",
           "-c:v", "libx264", "-preset", "veryfast", "-crf", "17", "-pix_fmt", "yuv420p", tmp]
    p = subprocess.Popen(cmd, stdin=subprocess.PIPE)
    for f in range(f0, f1): p.stdin.write(frame_at(i, f).tobytes())
    p.stdin.close()
    if p.wait() == 0:
        os.replace(tmp, os.path.join(OUT, shot["name"] + ".mp4")); print("scene", shot["name"], flush=True)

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
    else:
        names = a or [s["name"] for s in SHOTS]
        for i, s in enumerate(SHOTS):
            if s["name"] in names: render_scene(i)
