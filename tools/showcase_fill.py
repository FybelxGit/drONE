"""Full-frame stills from the real plugin UI (no backdrop visible).
usage: python3 showcase_fill.py <fullui_dir> <out_dir> [width height]
  showcase_fill_all.png   all four edge to edge: drONE left at full height, drONE FX top right, the two Lites below
  showcase_fill_<kind>.png  one plugin each, cropped to 16:9 around its most telling part
"""
import os, sys
import numpy as np, cv2
SRC, OUTD = sys.argv[1], sys.argv[2]
OW, OH = (int(sys.argv[3]), int(sys.argv[4])) if len(sys.argv) > 4 else (3840, 2160)
SIZE = {"synth": (960, 798), "fx": (960, 670), "slite": (520, 400), "flite": (520, 400)}
ui = {k: cv2.imread(os.path.join(SRC, k + ".jpg")) for k in SIZE}

def place(dst, img, x, y, w, h, ox, oy):
    """draw img scaled to w x h at (x, y) in a canvas whose window starts at (ox, oy); everything in output px"""
    X0, Y0 = int(round(x - ox)), int(round(y - oy))
    W, H = int(round(w)), int(round(h))
    s = cv2.resize(img, (W, H), interpolation=cv2.INTER_AREA)
    a0, b0 = max(0, -X0), max(0, -Y0)
    a1, b1 = min(W, dst.shape[1] - X0), min(H, dst.shape[0] - Y0)
    if a1 > a0 and b1 > b0:
        dst[Y0 + b0:Y0 + b1, X0 + a0:X0 + a1] = s[b0:b1, a0:a1]

# ------------------------------------------------------------------ all four
R_COL = 1000.0
s_fx = R_COL / 960; s_lt = R_COL / 2 / 520
H = 670 * s_fx + 400 * s_lt
s_sy = H / 798; W_SY = 960 * s_sy
TOTAL_W = W_SY + R_COL
win_h = H * 0.985; win_w = win_h * OW / OH
x0 = (TOTAL_W - win_w) * 0.72; y0 = (H - win_h) / 2
k = OW / win_w                                          # output px per layout unit
out = np.zeros((OH, OW, 3), np.uint8)
OV = 1.0
for kind, x, y, s in (("synth", 0, 0, s_sy), ("fx", W_SY - OV, 0, s_fx),
                      ("slite", W_SY - OV, 670 * s_fx - OV, s_lt), ("flite", W_SY - OV + R_COL / 2 - OV, 670 * s_fx - OV, s_lt)):
    w, h = SIZE[kind]
    place(out, ui[kind], x * k, y * k, (w * s + OV) * k, (h * s + OV) * k, x0 * k, y0 * k)
cv2.imwrite(os.path.join(OUTD, "showcase_fill_all.png"), out)

# ------------------------------------------------------------------ one each (full width, 16:9 band; y0 in editor px)
BAND = {"synth": 198, "fx": 90, "slite": 30, "flite": 30}
for kind, top in BAND.items():
    w, h = SIZE[kind]
    k = OW / w
    out = np.zeros((OH, OW, 3), np.uint8)
    place(out, ui[kind], 0, 0, OW, h * k, 0, top * k)
    cv2.imwrite(os.path.join(OUTD, "showcase_fill_%s.png" % kind), out)
print("ok")
