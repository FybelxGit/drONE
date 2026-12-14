"""Promo still: all four plugins on the windy meadow, the dust logo in the hazy sky above them.
usage: VIZ_W=3840 VIZ_H=2160 python3 promo.py <export_dir> <out.png> [frame] [variant]
"""
import os, sys, math
import numpy as np, cv2
from PIL import Image, ImageDraw, ImageFont
EXP, OUTF = sys.argv[1], sys.argv[2]
FRAME = int(sys.argv[3]) if len(sys.argv) > 3 else 1290
sys.argv = [sys.argv[0], EXP, os.path.dirname(os.path.abspath(OUTF))]
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import viz2 as V
import model3d_v2 as m3

OW, OH = V.OW, V.OH
place = V.place
I4 = np.eye(4, dtype=np.float32)
# an overview: the two big plug-ins in the middle, the Lite versions in front of them at the sides
PL = [("synth", place(-40, 0, 5, 480, 400)), ("fx", place(1010, 50, -5, 480, 335)),
      ("slite", place(-600, 560, 12, 260, 200)), ("flite", place(2010, 600, -12, 260, 200))]
TGT, AZ, EL, DIST = (925, 0, 130), 0.0, 35.0, 4150.0
t = FRAME / V.FPS

R = m3.Renderer(OW, OH, samples=4)
for kind, _ in PL:
    img, sc = V.load(kind, FRAME); R.update(kind, img, sc)
cam = m3.make_camera(TGT, AZ, EL, DIST, fov=30)
L = m3.make_sun((700, 0, 450), -42, 40, 3800, power=1.1, time=t + 7.0, clouds=0.35, fog=0.00004)
col, dist = R.render(cam, L, PL)
img = np.clip(np.nan_to_num(col, nan=0.0, posinf=8.0, neginf=0.0), 0, 8) ** (1 / 2.2) * 255
img = cv2.cvtColor(img.astype(np.float32), cv2.COLOR_RGB2BGR)
img = V.dof(img, dist, DIST, 0.22)
img = V.grade(img, 3)

# hazy sky over the top of the picture
yy = np.linspace(0, 1, OH, dtype=np.float32)[:, None, None]
haze = np.clip(1.0 - yy / 0.30, 0, 1) ** 1.5
sky = np.array([238, 240, 238], np.float32)
img = img * (1 - haze) + sky * haze

# the logo, turned to dust like its final version
logo = V.DustLogo(width_px=int(1060 * OW / 1920))
logo.birth = {}
amt = lambda tt: 0.42
logo.render(amt, 0.0)
Lm = logo.render(amt, 7.0)
M = cv2.getRotationMatrix2D((OW / 2, OH / 2), 0, 0.56); M[0, 2] += OW * 0.045; M[1, 2] -= OH * 0.375
Lm = cv2.warpAffine(Lm, M, (OW, OH))
shadow = cv2.GaussianBlur(Lm, (0, 0), OW / 640)
img = img * (1 - 0.15 * shadow[..., None])
ink = np.array([24, 26, 27], np.float32)
img = img * (1 - Lm[..., None]) + ink * Lm[..., None]

# a quiet line under the logo
out = Image.fromarray(cv2.cvtColor(np.clip(img, 0, 255).astype(np.uint8), cv2.COLOR_BGR2RGB))
d = ImageDraw.Draw(out)
font = ImageFont.truetype("/usr/share/fonts/truetype/google-fonts/ofl/firasans/FiraSans-Medium.ttf", int(OH * 0.019))
txt = "drONE   ·   drONE FX   ·   drONE Lite   ·   drONE FX Lite"
w = d.textlength(txt, font=font)
ys = np.where(Lm.max(1) > 0.3)[0]
y = int(ys.max() + OH * 0.025) if len(ys) else int(OH * 0.25)
d.text(((OW - w) / 2, y), txt, font=font, fill=(60, 64, 58))
out.save(OUTF)
print("wrote", OUTF, out.size)
