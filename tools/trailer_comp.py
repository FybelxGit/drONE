"""3D compositor for the drONE preview video.
Reads the editor frames written by drone_trailer (2x JPEGs) and renders scenes as MP4 files.
usage: python3 trailer_comp.py <trailer_dir> <out_dir> [scene ...] [--still t1,t2,...]
"""
import sys, os, math, subprocess
import numpy as np, cv2
from PIL import Image, ImageDraw, ImageFont

SRC = sys.argv[1]; OUT = sys.argv[2]
OW, OH, FPS = 1920, 1080, 30
FOCAL = 1650.0
XF = 9   # crossfade frames at each cut

FONT_L = "/usr/share/fonts/truetype/google-fonts/ofl/firasans/FiraSans-Light.ttf"
FONT_T = "/usr/share/fonts/truetype/google-fonts/ofl/firasans/FiraSans-Thin.ttf"
FONT_M = "/usr/share/fonts/truetype/google-fonts/ofl/firasans/FiraSans-Medium.ttf"

# ----------------------------------------------------------------------------- shots
def P(yaw=0, pitch=0, roll=0, d=3, u=.5, v=.5, ox=0, oy=0):
    return dict(yaw=yaw, pitch=pitch, roll=roll, d=d, u=u, v=v, ox=ox, oy=oy)

SHOTS = [
    dict(name="s01", t0=0.0, t1=5.5, planes=[("synth", [(0, P(36, 18, -4, 4.6, ox=-0.95)), (5.5, P(27, 12, -2, 3.6, ox=-0.85))])], fadein=2.2),
    dict(name="s02", t0=5.5, t1=12.0, planes=[("synth", [(5.5, P(-15, 9, 1, 1.30, .5, .32)), (12, P(-6, 4, 0, 0.98, .5, .30))])], dof=(960, 560, 330)),
    dict(name="s03", t0=12.0, t1=18.0, planes=[("synth", [(12, P(13, 36, -2, 1.15, .5, .70)), (18, P(3, 30, 0, 0.95, .48, .70))])], dof=(960, 560, 300)),
    dict(name="s04", t0=18.0, t1=24.0, planes=[("synth", [(18, P(-26, -18, 3, 1.05, .44, .70)), (24, P(-12, -12, 1, 0.92, .52, .70))])], dof=(960, 540, 320)),
    dict(name="s05", t0=24.0, t1=32.5, planes=[("synth", [(24, P(34, 30, -3, 0.95, .28, .91)), (28.5, P(26, 26, -2, 0.92, .70, .91)), (32.5, P(14, 22, -1, 1.75, .55, .78))])], dof=(960, 560, 380)),
    dict(name="s06", t0=32.5, t1=37.0, planes=[("synth", [(32.5, P(-26, 12, 2, 3.7, ox=0.42)), (37, P(-17, 9, 1, 3.3, ox=0.40))])]),
    dict(name="s07", t0=37.0, t1=42.0, planes=[("synth", [(37, P(9, 32, -1, 1.10, .62, .68)), (42, P(-4, 27, 0, 0.92, .60, .68))])], dof=(960, 560, 300)),
    dict(name="s08", t0=42.0, t1=48.0, planes=[("fx", [(42, P(30, 16, -3, 3.0)), (44.5, P(18, 18, -2, 1.7, .45, .70)), (48, P(8, 24, 0, 1.05, .33, .84))])]),
    dict(name="s09", t0=48.0, t1=56.0, planes=[("synth", [(48, P(17, 8, 0, 5.4, ox=-1.12, oy=-0.22)), (56, P(13, 6, 0, 5.0, ox=-1.08, oy=-0.22))]),
                                               ("fx", [(48, P(-17, 8, 0, 5.4, ox=1.12, oy=-0.12)), (56, P(-13, 6, 0, 5.0, ox=1.08, oy=-0.12))])],
         fadeout=(54.0, 56.0)),
]

CAPTIONS = [  # (t_in, t_out, kind, text, sub)
    (1.3, 5.3, "title", "drONE", "AMBIENT DRONE INSTRUMENT"),
    (6.5, 11.2, "cap", "ONE KNOB. ENDLESS SPACE.", "Oscilloscope view, live grain cloud"),
    (12.6, 17.4, "cap", "4 MACROS  ·  16 MOD SLOTS", "Drag any LFO onto any knob"),
    (18.6, 23.4, "cap", "GRANULAR  ·  HARMONY  ·  SHIMMER", "Every sound becomes a texture"),
    (25.0, 31.6, "cap", "ARPEGGIATOR + CHORD MODE", "One key, whole progressions"),
    (33.5, 36.6, "cap", "NIGHT MODE", "Same hardware, lights down"),
    (37.6, 41.6, "cap", "SPECTRAL FREEZE", "Hold a moment forever"),
    (42.6, 47.4, "cap", "drONE FX", "Tape, echo and space for any track"),
    (49.2, 55.0, "logo", "drONE", "INSTRUMENT  +  EFFECT   ·   VST3  ·  AU  ·  STANDALONE"),
]

# ----------------------------------------------------------------------------- helpers
def ease(x):
    x = min(1.0, max(0.0, x)); return x * x * (3 - 2 * x)

def pose_at(keys, t):
    if t <= keys[0][0]: return keys[0][1]
    for (ta, a), (tb, b) in zip(keys, keys[1:]):
        if t <= tb:
            k = ease((t - ta) / (tb - ta))
            return {n: a[n] + (b[n] - a[n]) * k for n in a}
    # past the end: keep drifting at the last segment's speed (used during crossfades)
    (ta, a), (tb, b) = keys[-2], keys[-1]
    k = 1 + (t - tb) / (tb - ta) * 0.0
    return b

def rot(yaw, pitch, roll):
    y, p, r = map(math.radians, (yaw, pitch, roll))
    Ry = np.array([[math.cos(y), 0, math.sin(y)], [0, 1, 0], [-math.sin(y), 0, math.cos(y)]])
    Rx = np.array([[1, 0, 0], [0, math.cos(p), -math.sin(p)], [0, math.sin(p), math.cos(p)]])
    Rz = np.array([[math.cos(r), -math.sin(r), 0], [math.sin(r), math.cos(r), 0], [0, 0, 1]])
    return Ry @ Rx @ Rz

_tex_cache = {}
def load_tex(src, f):
    key = (src, f)
    if key in _tex_cache: return _tex_cache[key]
    if src == "synth" and 1254 <= f < 1290: f = 1253          # hold the night frame while the panel is switched back
    p = os.path.join(SRC, src, "%05d.jpg" % f)
    while not os.path.exists(p) and f > 0:
        f -= 1; p = os.path.join(SRC, src, "%05d.jpg" % f)
    img = cv2.imread(p)
    _tex_cache.clear(); _tex_cache[key] = img
    return img

def tex_for(src, f):
    return load_tex(src, f)

# background: warm dark radial gradient + dust
yy, xx = np.mgrid[0:OH, 0:OW].astype(np.float32)
rr = np.sqrt(((xx - OW * 0.5) / OW) ** 2 + ((yy - OH * 0.42) / OH) ** 2)
base = np.clip(1.0 - rr * 1.35, 0, 1) ** 1.6
BG = np.dstack([10 + 26 * base, 11 + 30 * base, 13 + 38 * base]).astype(np.float32)   # BGR: slightly warm
VIGNETTE = (0.55 + 0.45 * np.clip(1.0 - rr * 1.1, 0, 1) ** 0.8)[..., None].astype(np.float32)
rng = np.random.default_rng(3)
DUST = [(rng.uniform(0, OW), rng.uniform(0, OH), rng.uniform(1.5, 5), rng.uniform(-9, 9), rng.uniform(-14, -3), rng.uniform(0.15, 0.6)) for _ in range(70)]

def background(t):
    bg = BG.copy()
    q = np.zeros((OH // 4, OW // 4), np.float32)
    for x, y, r, vx, vy, a in DUST:
        px = ((x + vx * t) % OW) / 4; py = ((y + vy * t) % OH) / 4
        cv2.circle(q, (int(px), int(py)), max(1, int(r / 2)), a, -1, cv2.LINE_AA)
    q = cv2.GaussianBlur(q, (0, 0), 1.6)
    q = cv2.resize(q, (OW, OH), interpolation=cv2.INTER_LINEAR)
    bg += q[..., None] * np.array([70, 90, 110], np.float32) * 0.35
    return bg

SIDE_TOP = np.array([30, 30, 32], np.float32)
WOOD = np.array([24, 44, 70], np.float32)

def project(pts):
    z = pts[:, 2]
    return np.stack([OW / 2 + FOCAL * pts[:, 0] / z, OH / 2 - FOCAL * pts[:, 1] / z], 1).astype(np.float32), z

def render_plane(frame, shadow, tex, pose, t):
    th, tw = tex.shape[:2]
    Wd = 2.0; Hd = Wd * th / tw
    R = rot(pose["yaw"], pose["pitch"], pose["roll"])
    # local corners (x right, y up), origin at the texture point of interest
    u, v = pose["u"], pose["v"]
    loc = np.array([[(0 - u) * Wd, (v - 0) * Hd, 0], [(1 - u) * Wd, (v - 0) * Hd, 0],
                    [(1 - u) * Wd, (v - 1) * Hd, 0], [(0 - u) * Wd, (v - 1) * Hd, 0]], np.float32)
    depth = 0.075 * Wd
    back = loc + np.array([0, 0, depth], np.float32)
    off = np.array([pose["ox"], pose["oy"], pose["d"]], np.float32)
    F = (R @ loc.T).T + off
    B = (R @ back.T).T + off
    if F[:, 2].min() < 0.08 or B[:, 2].min() < 0.08:
        return
    f2, _ = project(F); b2, _ = project(B)
    # soft shadow on the "wall" behind (quarter res)
    sq = np.zeros((OH // 4, OW // 4), np.float32)
    cv2.fillConvexPoly(sq, ((f2 + np.array([40, 70])) / 4).astype(np.int32), 1.0, cv2.LINE_AA)
    shadow[:] = np.maximum(shadow, cv2.GaussianBlur(sq, (0, 0), 14))
    # sides (cabinet depth): top/bottom black steel, left/right walnut
    sides = [(0, 1, SIDE_TOP * 1.5), (1, 2, WOOD * 0.9), (2, 3, SIDE_TOP * 0.6), (3, 0, WOOD * 1.25)]
    order = sorted(sides, key=lambda s: -(B[s[0], 2] + B[s[1], 2]))
    for i, j, col in order:
        quad = np.array([f2[i], f2[j], b2[j], b2[i]])
        cv2.fillConvexPoly(frame, quad.astype(np.int32), tuple(float(c) for c in col), cv2.LINE_AA)
    # face
    scale = np.linalg.norm(f2[1] - f2[0]) / tw
    src_img = tex
    sx = 1.0
    if scale < 0.55:
        src_img = cv2.resize(tex, (tw // 2, th // 2), interpolation=cv2.INTER_AREA); sx = 0.5
    sh, sw = src_img.shape[:2]
    srcq = np.float32([[0, 0], [sw, 0], [sw, sh], [0, sh]])
    M = cv2.getPerspectiveTransform(srcq, f2)
    warped = cv2.warpPerspective(src_img, M, (OW, OH), flags=cv2.INTER_LINEAR, borderMode=cv2.BORDER_CONSTANT)
    mask = np.zeros((OH, OW), np.float32)
    cv2.fillConvexPoly(mask, f2.astype(np.int32), 1.0, cv2.LINE_AA)
    # light: key light from top-left, slow specular sweep across the face
    n = R @ np.array([0, 0, -1.0])
    L = np.array([-0.45, 0.6, -0.65]); L /= np.linalg.norm(L)
    lam = 0.72 + 0.38 * max(0.0, float(n @ L))
    sweep_x = (t * 140) % (OW * 2.2) - OW * 0.6
    band = np.exp(-(((xx - sweep_x) + (yy - OH / 2) * 0.55) / 210.0) ** 2) * 0.10
    face = warped.astype(np.float32) * lam + 255 * band[..., None]
    m3 = mask[..., None]
    frame[:] = frame * (1 - m3) + face * m3
    # thin highlight on the upper front edge
    cv2.line(frame, tuple(f2[0].astype(int)), tuple(f2[1].astype(int)), (120, 125, 130), 1, cv2.LINE_AA)

def apply_dof(frame, dof):
    fx, fy, r = dof
    small = cv2.resize(frame, (OW // 4, OH // 4), interpolation=cv2.INTER_AREA)
    blur = cv2.resize(cv2.GaussianBlur(small, (0, 0), 3.2), (OW, OH), interpolation=cv2.INTER_LINEAR)
    d = np.sqrt(((xx - fx) * 0.55) ** 2 + (yy - fy) ** 2)
    w = np.clip((d - r) / 420.0, 0, 1)[..., None]
    return frame * (1 - w) + blur * w

# ----------------------------------------------------------------------------- text
def tracked(draw, xy, text, font, fill, track):
    x, y = xy
    for ch in text:
        draw.text((x, y), ch, font=font, fill=fill)
        x += draw.textlength(ch, font=font) + track
    return x

def text_width(text, font, track):
    d = ImageDraw.Draw(Image.new("L", (1, 1)))
    return sum(d.textlength(c, font=font) + track for c in text) - track

def logo_layer(main, sub, size, cxr=0.5):
    img = Image.new("RGBA", (OW, OH), (0, 0, 0, 0)); d = ImageDraw.Draw(img)
    fT = ImageFont.truetype(FONT_L, size); fM = ImageFont.truetype(FONT_M, size)
    col = (236, 229, 212, 255)
    w = text_width("dr", fT, 4) + size * 0.62 + 8 + text_width("NE", fM, 10)
    x0 = OW * cxr - w / 2; y0 = OH * 0.10 if size < 150 else OH * 0.36
    x = tracked(d, (x0, y0), "dr", fT, col, 4) + 4
    r = size * 0.27; cx = x + r; cy = y0 + size * 0.62
    d.ellipse([cx - r, cy - r, cx + r, cy + r], outline=col, width=max(3, size // 26))
    d.ellipse([cx - r * 0.2, cy - r * 0.2, cx + r * 0.2, cy + r * 0.2], fill=col)
    tracked(d, (cx + r + 8, y0), "NE", fM, col, 10)
    fs = ImageFont.truetype(FONT_L, 22)
    sw = text_width(sub, fs, 6)
    tracked(d, (OW * cxr - sw / 2, y0 + size * 1.28), sub, fs, (200, 194, 180, 230), 6)
    return np.array(img).astype(np.float32)

def caption_layer(main, sub):
    img = Image.new("RGBA", (OW, OH), (0, 0, 0, 0)); d = ImageDraw.Draw(img)
    f1 = ImageFont.truetype(FONT_L, 44); f2 = ImageFont.truetype(FONT_L, 24)
    x, y = 118, OH - 210
    d.rectangle([x, y - 22, x + 46, y - 18], fill=(196, 52, 48, 255))
    tracked(d, (x, y), main, f1, (238, 232, 218, 255), 7)
    tracked(d, (x, y + 62), sub, f2, (190, 184, 170, 220), 2)
    return np.array(img).astype(np.float32)

LAYERS = []
for t_in, t_out, kind, main, sub in CAPTIONS:
    if kind == "title": L = logo_layer(main, sub, 170, 0.70)
    elif kind == "logo": L = logo_layer(main, sub, 120)
    else: L = caption_layer(main, sub)
    LAYERS.append((t_in, t_out, kind, L))

def apply_text(frame, t):
    for t_in, t_out, kind, L in LAYERS:
        if t < t_in or t > t_out: continue
        a = min(1.0, (t - t_in) / 0.6, (t_out - t) / 0.5)
        a = ease(a)
        dy = int((1 - a) * 14)
        Ls = np.roll(L, dy, axis=0) if dy else L
        rgb = Ls[..., [2, 1, 0]]; al = (Ls[..., 3:4] / 255.0) * a
        if kind != "logo":   # dark halo behind the text for legibility
            halo = cv2.GaussianBlur(al[..., 0], (0, 0), 18)[..., None] * 0.55
            frame[:] = frame * (1 - halo)
        frame[:] = frame * (1 - al) + rgb * al

# ----------------------------------------------------------------------------- frame
GRAIN = [np.random.default_rng(i).normal(0, 3.2, (OH // 2, OW // 2)).astype(np.float32) for i in range(6)]

def render_shot(shot, t, f):
    frame = background(t)
    shadow = np.zeros((OH // 4, OW // 4), np.float32)
    planes = []
    for src, keys in shot["planes"]:
        planes.append((src, pose_at(keys, t)))
    planes.sort(key=lambda p: -p[1]["d"])
    # shadows first
    tmp = frame.copy()
    for src, pose in planes:
        render_plane(tmp, shadow, tex_for(src, f), pose, t)
    s = cv2.resize(shadow, (OW, OH), interpolation=cv2.INTER_LINEAR)[..., None]
    frame = frame * (1 - 0.75 * s)
    sh2 = np.zeros_like(shadow)
    for src, pose in planes:
        render_plane(frame, sh2, tex_for(src, f), pose, t)
    if shot.get("dof"): frame = apply_dof(frame, shot["dof"])
    return frame

def finish(frame, t, f):
    frame = frame * VIGNETTE
    g = cv2.resize(GRAIN[f % 6], (OW, OH), interpolation=cv2.INTER_NEAREST)
    frame += g[..., None]
    apply_text(frame, t)
    fade = 1.0
    if t < 2.2: fade = ease(t / 2.2)
    if t > 54.0: fade = 1 - ease((t - 54.0) / 2.0)
    frame *= fade
    return np.clip(frame, 0, 255).astype(np.uint8)

def frame_at(i, f):
    shot = SHOTS[i]; t = f / FPS
    img = render_shot(shot, t, f)
    k = f - int(round(shot["t0"] * FPS))
    if i > 0 and k < XF:
        prev = render_shot(SHOTS[i - 1], t, f)
        a = ease((k + 1) / (XF + 1))
        img = prev * (1 - a) + img * a
    return finish(img, t, f)

def render_scene(i):
    shot = SHOTS[i]
    f0, f1 = int(round(shot["t0"] * FPS)), int(round(shot["t1"] * FPS))
    tmp = os.path.join(OUT, shot["name"] + ".part.mp4")
    cmd = ["ffmpeg", "-y", "-loglevel", "error", "-f", "rawvideo", "-pix_fmt", "bgr24", "-s", f"{OW}x{OH}", "-r", str(FPS), "-i", "-",
           "-c:v", "libx264", "-preset", "veryfast", "-crf", "17", "-pix_fmt", "yuv420p", tmp]
    p = subprocess.Popen(cmd, stdin=subprocess.PIPE)
    for f in range(f0, f1):
        p.stdin.write(frame_at(i, f).tobytes())
    p.stdin.close()
    if p.wait() == 0:
        os.replace(tmp, os.path.join(OUT, shot["name"] + ".mp4"))
        print("scene", shot["name"], "done", flush=True)

def shot_index(t):
    for i, s in enumerate(SHOTS):
        if s["t0"] <= t < s["t1"]: return i
    return len(SHOTS) - 1

if __name__ == "__main__":
    os.makedirs(OUT, exist_ok=True)
    args = sys.argv[3:]
    if args and args[0] == "--still":
        for ts in args[1].split(","):
            t = float(ts); f = int(round(t * FPS))
            cv2.imwrite(os.path.join(OUT, "still_%05.1f.jpg" % t), frame_at(shot_index(t), f), [cv2.IMWRITE_JPEG_QUALITY, 90])
            print("still", t, flush=True)
    else:
        names = args or [s["name"] for s in SHOTS]
        for i, s in enumerate(SHOTS):
            if s["name"] in names: render_scene(i)
