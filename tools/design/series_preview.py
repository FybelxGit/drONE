# Preview pictures of a series (like the one of the Analog series): the four plug-ins side by side under the logo.
# Input: screenshots from drone_snapshot (SERIES=1 SCALE=2), output: 4K PNG + 1080p JPEG per look.
#   python3 series_preview.py <shots dir> <out dir>
import os, sys
import numpy as np, cv2

HERE = os.path.dirname(os.path.abspath(__file__))
LOGO = os.path.join(HERE, "..", "..", "docs", "logo", "drONE_logo_dust_light.png")

def compose(items, out, bg=(22, 22, 22), title=None):
    CW, CH = 3840, 2160
    yy = np.linspace(0, 1, CH, dtype=np.float32)[:, None]; xx = np.linspace(0, 1, CW, dtype=np.float32)[None, :]
    canvas = np.array(bg, np.float32) * (1.15 - 0.35 * (((xx - 0.5) * 1.6) ** 2 + ((yy - 0.42) * 1.3) ** 2))[..., None]
    canvas = canvas + np.random.default_rng(1).standard_normal((CH, CW, 1)).astype(np.float32) * 1.5
    logo = cv2.imread(LOGO, cv2.IMREAD_UNCHANGED)
    lw = 1250; logo = cv2.resize(logo, (lw, int(logo.shape[0] * lw / logo.shape[1])), interpolation=cv2.INTER_CUBIC)
    lx, ly = (CW - lw) // 2, 200
    a = logo[..., 3:4].astype(np.float32) / 255
    canvas[ly:ly + logo.shape[0], lx:lx + lw] = canvas[ly:ly + logo.shape[0], lx:lx + lw] * (1 - a) + logo[..., :3] * a
    if title:   # the series name under the logo, spaced capitals
        import cairocffi as cairo
        surf = cairo.ImageSurface(cairo.FORMAT_A8, CW, 160); c = cairo.Context(surf)
        c.select_font_face("Inter", cairo.FONT_SLANT_NORMAL, cairo.FONT_WEIGHT_NORMAL); c.set_font_size(54)
        t = " ".join(title.replace(" · ", "·"))
        ext = c.text_extents(t); c.move_to((CW - ext[4]) / 2, 100); c.set_source_rgba(1, 1, 1, 1); c.show_text(t)
        surf.flush()
        m = np.ndarray((160, surf.get_stride()), np.uint8, buffer=surf.get_data())[:, :CW].astype(np.float32)[..., None] / 255 * 0.8
        y0 = ly + logo.shape[0] + 10
        canvas[y0:y0 + 160] = canvas[y0:y0 + 160] * (1 - m) + 225 * m
    widths = [1060, 1060, 570, 570]; gap = 72
    total = sum(widths) + gap * 3; x = (CW - total) // 2; bottom = 1900
    for img, w in zip(items, widths):
        h = int(img.shape[0] * w / img.shape[1])
        im = cv2.resize(img, (w, h), interpolation=cv2.INTER_AREA).astype(np.float32)
        y = bottom - h
        sh = np.zeros((CH, CW), np.float32); cv2.rectangle(sh, (x + 10, y + 26), (x + w + 10, y + h + 26), 1.0, -1)
        canvas *= (1 - 0.55 * cv2.GaussianBlur(sh, (0, 0), 28))[..., None]
        canvas[y:y + h, x:x + w] = im
        rh = min(160, CH - bottom - 4)                                 # faint reflection on the floor
        k = np.linspace(0.14, 0, rh, dtype=np.float32)[:, None, None]
        canvas[bottom + 4:bottom + 4 + rh, x:x + w] = canvas[bottom + 4:bottom + 4 + rh, x:x + w] * (1 - k) + im[::-1][:rh] * k
        x += w + gap
    img = np.clip(canvas, 0, 255).astype(np.uint8)
    cv2.imwrite(out + "_4K.jpg", img, [cv2.IMWRITE_JPEG_QUALITY, 93])
    cv2.imwrite(out + "_1080p.jpg", cv2.resize(img, (1920, 1080), interpolation=cv2.INTER_AREA), [cv2.IMWRITE_JPEG_QUALITY, 92])

if __name__ == "__main__":
    shots, outdir = sys.argv[1], sys.argv[2]
    os.makedirs(outdir, exist_ok=True)
    for tag, title, bg in (("ink_day", "INK SERIES · DAY", (24, 24, 24)), ("ink_night", "INK SERIES · NIGHT", (20, 20, 20)),
                           ("mythic", "MYTHIC SERIES", (20, 22, 21))):
        files = [os.path.join(shots, f"series_{tag}_{n}.png") for n in ("synth", "fx", "lite", "fx_lite")]
        if not all(os.path.exists(f) for f in files): continue
        name = {"ink_day": "drONE_Ink_Series_Day", "ink_night": "drONE_Ink_Series_Night", "mythic": "drONE_Mythic_Series"}[tag]
        compose([cv2.imread(f) for f in files], os.path.join(outdir, name), bg, title)
        print("wrote", name)
