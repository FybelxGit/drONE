"""Gumroad cover: the four plugins as 3D models seen straight from above (90 degrees), edge to edge,
filling the whole frame. Synth on the left at full height, FX top right, the two Lite versions below it.
usage: VIZ_W=3840 VIZ_H=2160 python3 cover_topdown.py <export_dir> <out_dir> [frame]
writes cover_topdown.png (no text, no logo) and cover_topdown_logo.png (dust logo, no text)
"""
import os, sys, math, subprocess, tempfile
import numpy as np, cv2
EXP, OUTD = sys.argv[1], sys.argv[2]
FRAME = int(sys.argv[3]) if len(sys.argv) > 3 else 1290
sys.argv = [sys.argv[0], EXP, OUTD]
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import viz2 as V
import model3d_v2 as m3

OW, OH = V.OW, V.OH

def put(x, z, s):
    return m3.translate(x, 0, z) @ m3.scale(s, s, s)

# real panel sizes (px = mm): synth 960x798, fx 960x670, lite 520x400
R_COL = 1000.0                       # width of the right column
S_FX = R_COL / 960.0                 # fx spans the column
S_LT = (R_COL / 2) / 520.0           # the two lites side by side below it
H = 670 * S_FX + 400 * S_LT          # full height
S_SY = H / 798.0                     # synth fills the height on the left
W_SY = 960 * S_SY
OV = 1.0                             # tiny overlap so no seam of floor shows through
PL = [("synth", put(0, 0, S_SY)),
      ("fx", put(W_SY - OV, 0, S_FX)),
      ("slite", put(W_SY - OV, 670 * S_FX - OV, S_LT)),
      ("flite", put(W_SY - OV + R_COL / 2 - OV, 670 * S_FX - OV, S_LT))]
TOTAL_W = W_SY + R_COL

# 16:9 window: the arrangement is wider than 16:9, crop more of the big synth than of the Lite FX
win_h = H * 0.985                    # hide the outermost chassis edge top and bottom
win_w = win_h * OW / OH
cut = TOTAL_W - win_w
x0 = cut * 0.72
cx, cz = x0 + win_w / 2, H / 2

R = m3.Renderer(OW, OH, samples=4)
R.meadow = None
for kind, _ in PL:
    img, sc = V.load(kind, FRAME); R.update(kind, img, sc)

# near-orthographic top view: narrow lens from far above, -z is "up" in the picture
FOV = 6.0
dist = (win_h / 2) / math.tan(math.radians(FOV / 2))
eye = np.array([cx, dist, cz], np.float32); tgt = np.array([cx, 0, cz], np.float32)
Vw = m3.look_at(eye, tgt, up=(0, 0, -1))
Pm = m3.perspective(FOV, OW / OH, dist * 0.8, dist * 1.2)
cam = dict(eye=eye, vp=Pm @ Vw, dist=dist, target=tgt, view=Vw)

# soft studio key light from the upper left, slightly raking so knobs, keys and plates throw short shadows
L = m3.make_light((cx - 1500, 3600, cz - 1300), (cx, 0, cz), inner=40, outer=62, power=1.25,
                  fillCol=(0.10, 0.10, 0.11), ambient=0.06, envBox=0.9)
col, dist_px = R.render(cam, L, PL)
img = np.clip(np.nan_to_num(col, nan=0.0, posinf=8.0, neginf=0.0), 0, 8) ** (1 / 2.2) * 255
img = cv2.cvtColor(img.astype(np.float32), cv2.COLOR_RGB2BGR)

# ------------------------------------------------------------------ colour match to the real plugin
# The lit render is flatter and greyer than the plugin itself. Lay the plugins' own flat artwork into the same
# frame (top view = plain 2D placement) and fit, per channel, a tone curve render -> artwork from the pixels that
# correspond. Knob bodies and keys are not in the artwork; the robust median per bin ignores them.
ref = np.zeros((OH, OW, 3), np.uint8); valid = np.zeros((OH, OW), np.uint8)
flat = np.zeros((OH, OW, 3), np.uint8)          # the real plugin UI in the same layout (if the export has it)
HAVE_FULL = os.path.isdir(os.path.join(EXP, "fullui"))
z0w = cz - win_h / 2
px = OW / win_w                                                     # output px per world unit
for (kind, M) in PL:
    dec, sc = V.load(kind, FRAME)
    pw, ph = float(sc["w"]), float(sc["h"])
    s_ = M[0, 0]; tx, tz = M[0, 3], M[2, 3]
    A = np.float32([[s_ * pw / dec.shape[1] * px, 0, (tx - x0) * px], [0, s_ * ph / dec.shape[0] * px, (tz - z0w) * px]])
    cv2.warpAffine(dec, A, (OW, OH), dst=ref, flags=cv2.INTER_AREA, borderMode=cv2.BORDER_TRANSPARENT)
    if HAVE_FULL:
        cv2.warpAffine(cv2.imread(os.path.join(EXP, "fullui", kind + ".jpg")), A, (OW, OH), dst=flat, flags=cv2.INTER_AREA, borderMode=cv2.BORDER_TRANSPARENT)
    # only flat artwork counts: knob bodies (and their shadows), keys, buttons and cables are 3D-only
    fm = np.full(dec.shape[:2], 255, np.uint8)
    kx, ky = dec.shape[1] / pw, dec.shape[0] / ph
    for k in sc.get("knobs", []):
        cv2.circle(fm, (int(k["x"] * kx), int(k["y"] * ky)), int(k["size"] * 0.85 * kx), 0, -1)
    for b in sc.get("buttons", []) + sc.get("keys", []):
        cv2.rectangle(fm, (int((b["x"] - 4) * kx), int((b["y"] - 4) * ky)), (int((b["x"] + b["w"] + 8) * kx), int((b["y"] + b["h"] + 8) * ky)), 0, -1)
    for sct in sc.get("sections", []):
        if sct["name"] == "KEYBOARD":
            cv2.rectangle(fm, (int(sct["x"] * kx), int((sct["y"] + 15) * ky)), (int((sct["x"] + sct["w"]) * kx), int((sct["y"] + sct["h"]) * ky)), 0, -1)
    for (cx0, cy0), (cx1, cy1) in m3.CABLES.get(kind, []):
        cv2.rectangle(fm, (int((min(cx0, cx1) - 20) * kx), int((min(cy0, cy1) - 10) * ky)), (int((max(cx0, cx1) + 20) * kx), int((max(cy0, cy1) + 45) * ky)), 0, -1)
    m = cv2.warpAffine(fm, A, (OW, OH), flags=cv2.INTER_NEAREST)
    valid = np.maximum(valid, cv2.erode(m, np.ones((9, 9), np.uint8)))
cv2.imwrite(os.path.join(OUTD, "_ref.jpg"), ref); cv2.imwrite(os.path.join(OUTD, "_valid.png"), valid)
src8 = np.clip(img, 0, 255).astype(np.uint8)
sel = valid[::3, ::3] > 0
out = np.empty_like(src8)
for c in range(3):
    a_ = src8[::3, ::3, c][sel].astype(np.int32); b_ = ref[::3, ::3, c][sel].astype(np.float32)
    # isotonic (monotone) fit of the median artwork value per render value, weighted by pixel count
    order = np.argsort(a_); a_s, b_s = a_[order], b_[order]
    edges = np.searchsorted(a_s, np.arange(257))
    vals, wts, xs = [], [], []
    for v in range(256):
        n = edges[v + 1] - edges[v]
        if n >= 40:
            vals.append(float(np.median(b_s[edges[v]:edges[v + 1]]))); wts.append(float(n)); xs.append([v])
    i = 0
    while i < len(vals) - 1:                                       # pool adjacent violators
        if vals[i] > vals[i + 1]:
            w = wts[i] + wts[i + 1]
            vals[i] = (vals[i] * wts[i] + vals[i + 1] * wts[i + 1]) / w; wts[i] = w; xs[i] += xs[i + 1]
            del vals[i + 1], wts[i + 1], xs[i + 1]
            i = max(i - 1, 0)
        else:
            i += 1
    px_, py_ = [], []
    for v_, x_ in zip(vals, xs):
        px_.append(float(np.mean(x_))); py_.append(v_)
    lut = np.interp(np.arange(256), px_, py_)
    k_ = np.exp(-np.arange(-12, 13) ** 2 / 18.0); k_ /= k_.sum()
    lut = np.convolve(np.pad(lut, 12, mode='edge'), k_, 'valid')
    out[..., c] = np.clip(lut, 0, 255).astype(np.uint8)[src8[..., c]]
img = out.astype(np.float32)

# gentle grade and vignette
yy, xx = np.mgrid[0:OH, 0:OW].astype(np.float32)
r = np.hypot((xx - OW / 2) / (OW / 2), (yy - OH / 2) / (OH / 2))
img *= (1.0 - 0.22 * np.clip(r - 0.55, 0, 1) ** 1.6)[..., None]
img = np.clip(img, 0, 255).astype(np.uint8)
cv2.imwrite(os.path.join(OUTD, "cover_topdown.png"), img)
if HAVE_FULL:
    vg = (1.0 - 0.22 * np.clip(r - 0.55, 0, 1) ** 1.6)[..., None]
    cv2.imwrite(os.path.join(OUTD, "cover_flat.png"), np.clip(flat.astype(np.float32) * vg, 0, 255).astype(np.uint8))

# ------------------------------------------------------------------ dust logo, centred, on a soft dark halo
LOGO = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "docs", "logo", "drONE_logo_dust_light.svg")
lw = int(OW * 0.46)
with tempfile.TemporaryDirectory() as td:
    p = os.path.join(td, "l.png")
    subprocess.run(["rsvg-convert", "-w", str(lw), LOGO, "-o", p], check=True)
    lg = cv2.imread(p, cv2.IMREAD_UNCHANGED)
lh = lg.shape[0]
lx, ly = (OW - lw) // 2, (OH - lh) // 2
a = lg[..., 3].astype(np.float32) / 255.0
halo = np.zeros((OH, OW), np.float32)
halo[ly:ly + lh, lx:lx + lw] = a
small = cv2.resize(halo, (OW // 4, OH // 4), interpolation=cv2.INTER_AREA)
small = cv2.GaussianBlur(small, (0, 0), OW / 4 * 0.05)
halo = cv2.resize(small, (OW, OH), interpolation=cv2.INTER_CUBIC)
halo = np.clip(halo / max(1e-6, halo.max()) * 2.2, 0, 1) ** 0.8 * 0.82
out = img.astype(np.float32) * (1 - halo[..., None]) + np.array([12, 13, 12], np.float32) * halo[..., None]
# drop shadow + logo
sh = np.zeros((OH, OW), np.float32); off = int(OW * 0.003)
sh[ly + off:ly + lh + off, lx + off:lx + lw + off] = a
sh = cv2.GaussianBlur(sh, (0, 0), OW * 0.002) * 0.6
out = out * (1 - sh[..., None])
reg = out[ly:ly + lh, lx:lx + lw]
reg[:] = reg * (1 - a[..., None]) + lg[..., :3].astype(np.float32) * a[..., None]
cv2.imwrite(os.path.join(OUTD, "cover_topdown_logo.png"), np.clip(out, 0, 255).astype(np.uint8))
print("ok", TOTAL_W, H, S_SY, S_FX, S_LT)
