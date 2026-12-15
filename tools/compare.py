"""Plugin vs. 3D model, side by side.
usage: VIZ_W=3840 VIZ_H=2160 python3 compare.py <export_dir with fullui/> <out_dir> [frame]
needs <out_dir>/cover_flat.png and cover_topdown.png from cover_topdown.py (same export) for the split image.
writes compare_split.png (cover layout, plugin left / 3D right, diagonal cut)
       compare_synth.png (drONE as plugin and as 3D model, next to each other)
"""
import os, sys, math
import numpy as np, cv2
from PIL import Image, ImageDraw, ImageFont
EXP, OUTD = sys.argv[1], sys.argv[2]
FRAME = int(sys.argv[3]) if len(sys.argv) > 3 else 1290
sys.argv = [sys.argv[0], EXP, OUTD]
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import viz2 as V
import model3d_v2 as m3

OW, OH = V.OW, V.OH
S = OW / 3840.0
FONT = "/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf"
for f in ("/home/claude/drONE/Resources/fonts/Inter-SemiBold.ttf", "/usr/share/fonts/truetype/inter/Inter-SemiBold.ttf"):
    if os.path.exists(f): FONT = f; break

def colour_match(src8, ref, valid):
    """per-channel monotone tone curve render -> flat artwork, fitted where both show the same flat surface"""
    sel = valid[::3, ::3] > 0
    out = np.empty_like(src8)
    for c in range(3):
        a_ = src8[::3, ::3, c][sel].astype(np.int32); b_ = ref[::3, ::3, c][sel].astype(np.float32)
        order = np.argsort(a_); a_s, b_s = a_[order], b_[order]
        edges = np.searchsorted(a_s, np.arange(257))
        vals, wts, xs = [], [], []
        for v in range(256):
            n = edges[v + 1] - edges[v]
            if n >= 40:
                vals.append(float(np.median(b_s[edges[v]:edges[v + 1]]))); wts.append(float(n)); xs.append([v])
        i = 0
        while i < len(vals) - 1:
            if vals[i] > vals[i + 1]:
                w = wts[i] + wts[i + 1]
                vals[i] = (vals[i] * wts[i] + vals[i + 1] * wts[i + 1]) / w; wts[i] = w; xs[i] += xs[i + 1]
                del vals[i + 1], wts[i + 1], xs[i + 1]; i = max(i - 1, 0)
            else:
                i += 1
        lut = np.interp(np.arange(256), [float(np.mean(x)) for x in xs], vals)
        k_ = np.exp(-np.arange(-12, 13) ** 2 / 18.0); k_ /= k_.sum()
        lut = np.convolve(np.pad(lut, 12, mode='edge'), k_, 'valid')
        out[..., c] = np.clip(lut, 0, 255).astype(np.uint8)[src8[..., c]]
    return out

def flat_mask(kind, sc, shape):
    pw, ph = float(sc["w"]), float(sc["h"])
    fm = np.full(shape[:2], 255, np.uint8)
    kx, ky = shape[1] / pw, shape[0] / ph
    for k in sc.get("knobs", []):
        cv2.circle(fm, (int(k["x"] * kx), int(k["y"] * ky)), int(k["size"] * 0.85 * kx), 0, -1)
    for b in sc.get("buttons", []) + sc.get("keys", []):
        cv2.rectangle(fm, (int((b["x"] - 4) * kx), int((b["y"] - 4) * ky)), (int((b["x"] + b["w"] + 8) * kx), int((b["y"] + b["h"] + 8) * ky)), 0, -1)
    for sct in sc.get("sections", []):
        if sct["name"] == "KEYBOARD":
            cv2.rectangle(fm, (int(sct["x"] * kx), int((sct["y"] + 15) * ky)), (int((sct["x"] + sct["w"]) * kx), int((sct["y"] + sct["h"]) * ky)), 0, -1)
    for (cx0, cy0), (cx1, cy1) in m3.CABLES.get(kind, []):
        cv2.rectangle(fm, (int((min(cx0, cx1) - 20) * kx), int((min(cy0, cy1) - 10) * ky)), (int((max(cx0, cx1) + 20) * kx), int((max(cy0, cy1) + 45) * ky)), 0, -1)
    return cv2.erode(fm, np.ones((9, 9), np.uint8))

def label(img, text, x, y, anchor="lt", size=46):
    """small dark pill with light text; x,y = corner given by anchor"""
    im = Image.fromarray(cv2.cvtColor(img, cv2.COLOR_BGR2RGB)).convert("RGBA")
    ov = Image.new("RGBA", im.size, (0, 0, 0, 0)); d = ImageDraw.Draw(ov)
    font = ImageFont.truetype(FONT, int(size * S))
    tb = d.textbbox((0, 0), text, font=font)
    tw, th = tb[2] - tb[0], tb[3] - tb[1]
    px, py = int(30 * S), int(18 * S)
    w, h = tw + 2 * px, th + 2 * py
    if anchor[0] == "r": x -= w
    if anchor[1] == "b": y -= h
    d.rounded_rectangle((x, y, x + w, y + h), radius=h // 2, fill=(14, 14, 13, 215), outline=(235, 228, 210, 90), width=max(1, int(2 * S)))
    d.text((x + px - tb[0], y + py - tb[1]), text, font=font, fill=(240, 234, 218, 255))
    im = Image.alpha_composite(im, ov)
    return cv2.cvtColor(np.array(im.convert("RGB")), cv2.COLOR_RGB2BGR)

# ------------------------------------------------------------------ 1) the cover layout, cut diagonally
fl = cv2.imread(os.path.join(OUTD, "cover_flat.png")); td = cv2.imread(os.path.join(OUTD, "cover_topdown.png"))
fl = cv2.resize(fl, (OW, OH), interpolation=cv2.INTER_AREA); td = cv2.resize(td, (OW, OH), interpolation=cv2.INTER_AREA)
yy, xx = np.mgrid[0:OH, 0:OW].astype(np.float32)
tilt = 0.16                                            # the cut leans a little to the right
line = OW * 0.31 + (yy - OH / 2) * -tilt
dx = (xx - line) / math.sqrt(1 + tilt * tilt)
a = np.clip(dx / 1.5 + 0.5, 0, 1)[..., None]            # antialiased edge
img = fl.astype(np.float32) * (1 - a) + td.astype(np.float32) * a
img *= (1 - (np.exp(-np.abs(dx) / (22 * S)) * 0.35))[..., None]
glow = np.exp(-(dx / (2.2 * S)) ** 2)[..., None]
img = img * (1 - glow * 0.9) + np.array([215, 228, 236], np.float32) * glow * 0.9
img = np.clip(img, 0, 255).astype(np.uint8)
m = int(48 * S)
img = label(img, "Plugin", m, OH - m, "lb")
img = label(img, "3D-Modell", OW - m, OH - m, "rb")
cv2.imwrite(os.path.join(OUTD, "compare_split.png"), img)

# ------------------------------------------------------------------ 2) drONE alone: plugin | 3D model
full = cv2.imread(os.path.join(EXP, "fullui", "synth.jpg"))
dec, sc = V.load("synth", FRAME)
PW, PH = float(sc["w"]), float(sc["h"])
pad = int(110 * S); gap = int(90 * S)
cw = (OW - 2 * pad - gap) // 2
chh = int(cw * PH / PW)
if chh > OH - 2 * pad - int(90 * S):
    chh = OH - 2 * pad - int(90 * S); cw = int(chh * PW / PH)
R = m3.Renderer(cw, chh, samples=4)
R.meadow = None
R.update("synth", dec, sc)
FOV = 6.0
cx, cz = PW / 2, PH / 2
dist = (PH / 2) / math.tan(math.radians(FOV / 2))
eye = np.array([cx, dist, cz], np.float32); tgt = np.array([cx, 0, cz], np.float32)
Vw = m3.look_at(eye, tgt, up=(0, 0, -1))
cam = dict(eye=eye, vp=m3.perspective(FOV, cw / chh, dist * 0.8, dist * 1.2) @ Vw, dist=dist, target=tgt, view=Vw)
L = m3.make_light((cx - 1500, 3600, cz - 1300), (cx, 0, cz), inner=40, outer=62, power=1.25,
                  fillCol=(0.10, 0.10, 0.11), ambient=0.06, envBox=0.9)
col, _ = R.render(cam, L, [("synth", np.eye(4, dtype=np.float32))])
r3 = np.clip(np.nan_to_num(col, nan=0.0, posinf=8.0, neginf=0.0), 0, 8) ** (1 / 2.2) * 255
r3 = cv2.cvtColor(r3.astype(np.float32), cv2.COLOR_RGB2BGR)
r3 = np.clip(r3, 0, 255).astype(np.uint8)
decr = cv2.resize(dec, (cw, chh), interpolation=cv2.INTER_AREA)
r3 = colour_match(r3, decr, cv2.resize(flat_mask("synth", sc, dec.shape), (cw, chh), interpolation=cv2.INTER_NEAREST))
fullr = cv2.resize(full, (cw, chh), interpolation=cv2.INTER_AREA)

bg = np.zeros((OH, OW, 3), np.float32)
g = np.exp(-(((xx - OW / 2) / (OW * 0.6)) ** 2 + ((yy - OH * 0.45) / (OH * 0.7)) ** 2))
bg[:] = (np.array([16, 17, 16], np.float32) + np.array([20, 22, 22], np.float32) * g[..., None])
top = (OH - chh - int(90 * S)) // 2
lx = (OW - 2 * cw - gap) // 2
for i, (pic, name) in enumerate(((fullr, "Plugin"), (r3, "3D-Modell"))):
    x = lx + i * (cw + gap)
    sh = np.zeros((OH, OW), np.float32); sh[top + int(14 * S):top + chh + int(14 * S), x:x + cw] = 1
    sh = cv2.GaussianBlur(sh, (0, 0), 22 * S) * 0.7
    bg *= (1 - sh[..., None])
    bg[top:top + chh, x:x + cw] = pic
bg = np.clip(bg, 0, 255).astype(np.uint8)
for i, name in enumerate(("Plugin", "3D-Modell")):
    x = lx + i * (cw + gap)
    bg = label(bg, name, x + cw // 2 - int(len(name) * 14 * S) - int(30 * S), top + chh + int(36 * S), "lt")
cv2.imwrite(os.path.join(OUTD, "compare_synth.png"), bg)
print("ok", cw, chh)
