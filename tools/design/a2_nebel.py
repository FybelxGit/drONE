# A2  "NEBELWALD" refined: frosted-glass backings for every control, larger type, glowing sigil, fireflies = grains
import sys; import os; sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from common import *
from a_nebel import background

WHITE = (1, 1, 1, 1); DIM = (1, 1, 1, 0.78); FAINT = (1, 1, 1, 0.35)

def knob(c, x, y, r, name, val, v):
    a0, a1 = math.radians(135), math.radians(405)
    c.new_path(); c.set_line_width(2.2); c.set_source_rgba(1, 1, 1, 0.22); c.arc(x, y, r, a0, a1); c.stroke()
    c.new_path(); c.set_line_width(2.4); c.set_source_rgba(*WHITE); c.arc(x, y, r, a0, a0 + (a1 - a0) * v); c.stroke()
    ang = a0 + (a1 - a0) * v
    px, py = x + math.cos(ang) * (r - 5), y + math.sin(ang) * (r - 5)
    nx, ny = -math.sin(ang), math.cos(ang)
    c.new_path(); c.move_to(x + nx * 2.6, y + ny * 2.6); c.line_to(px, py); c.line_to(x - nx * 2.6, y - ny * 2.6)
    c.arc(x, y, 2.6, ang + math.pi / 2, ang + 3 * math.pi / 2); c.close_path(); c.set_source_rgba(*WHITE); c.fill()
    text(c, name, x, y + r + 17, 9, "Cardo", WHITE, "center", bold=True, track=1.4)
    text(c, val, x, y + r + 30, 10.5, "Cardo", DIM, "center", slant=True)

def sigil_mask(seed, cx, cy, w, h, **kw):
    surf = cairo.ImageSurface(cairo.FORMAT_A8, W, H); c = cairo.Context(surf); c.scale(S, S)
    draw_sigil2_dyn(c, cx, cy, w, h, seed, (1, 1, 1, 1), 2.0, double=False, **kw)
    surf.flush(); return np.ndarray((H, surf.get_stride()), np.uint8, buffer=surf.get_data())[:, :W].astype(np.float32) / 255

def render(level=0.7, bright=0.6, release=0.8, grains=26, seed_ff=3, fog=0.0, out="/tmp/des/A2_nebelwald.png", ui=True):
    img = background()
    if fog: img = np.clip(img.astype(np.float32) * (1 - fog) + 228 * fog, 0, 255).astype(np.uint8)
    SK = [(x0 + 34 + (i % 2) * 100, 140 + (i // 2) * 108) for x0 in (48, 744) for i in range(6)]
    if ui:
        shapes = [('c', x, y, 34) for x, y in SK] + [('c', 480, 404, 38)]
        shapes += [('r', 24, 462, 912, 38), ('r', 24, 508, 912, 146), ('r', 24, 668, 912, 92), ('r', 0, 772, 960, 28), ('r', 0, 0, 960, 52)]
        shapes += [('r', 48 + 44, 70, 80, 26), ('r', 744 + 44, 70, 80, 26)]
        img = frost(img, shapes, blur=7, tint=(52, 62, 56), amount=0.42)
    open_ = 0.6 + 0.8 * level; curl = 0.6 + 0.8 * bright; tend = 0.6 + 0.8 * release
    m = sigil_mask(3, 480, 226, 380, 240, open_=open_, curl=curl, tendril=tend)
    img = glow(img, m, radius=7, strength=0.25 + 0.45 * level)
    # fireflies: every grain is a small glowing point drifting around the sigil
    rng = random.Random(seed_ff)
    ff = np.zeros((H, W), np.float32)
    pts = []
    for k in range(grains):
        a = rng.uniform(0, 2 * math.pi); rr = rng.uniform(60, 190) * (0.7 + 0.5 * level)
        x, y = 480 + math.cos(a) * rr * 1.25, 236 + math.sin(a) * rr * 0.75
        pts.append((x, y, rng.uniform(0.6, 1.6)))
        cv2.circle(ff, (int(x * S), int(y * S)), int(2 * S), 1.0, -1, cv2.LINE_AA)
    img = glow(img, ff, radius=5, strength=0.9)
    surf, c = ctx_on(img)
    for x, y, s in pts:
        c.new_path(); c.arc(x, y, s, 0, 2 * math.pi); c.set_source_rgba(1, 0.98, 0.86, 1); c.fill()
    draw_sigil2_dyn(c, 480, 226, 380, 240, 3, (1, 1, 1, 0.96), 1.1, open_=open_, curl=curl, tendril=tend)
    if not ui:
        return to_bgr(surf)
    c.new_path(); c.set_line_width(0.7); c.set_source_rgba(1, 1, 1, 0.45); c.arc(480, 236, 118 + 14 * level, 0, 2 * math.pi); c.stroke()
    # top bar
    draw_sigil2(c, 50, 26, 50, 26, 4, (1, 1, 1, 1), 0.7)
    text(c, "dr", 84, 32, 16, "Cardo", WHITE, slant=True); text(c, "ONE", 100, 32, 16, "Cardo", WHITE, track=2.5)
    text(c, PRESET[0], 480, 28, 18, "Cardo", WHITE, "center", slant=True)
    text(c, "PADS  \u00b7  412 / 1014", 480, 43, 8, "Cardo", DIM, "center", bold=True, track=2)
    for i, k in enumerate(["dice", "lock", "undo", "redo", "AB", "stop", "save"]):
        if k == "AB": text(c, "A/B", 720 + i * 32, 31, 11, "Cardo", WHITE, "center", bold=True)
        else: icon(c, k, 720 + i * 32, 26, 14, WHITE, 1.2)
    for col, (title, ks, x0) in enumerate((("Source", SOURCE, 48), ("Texture", TEXTURE, 744))):
        text(c, title, x0 + 84, 89, 16, "Cardo", WHITE, "center", slant=True)
        for i, (n, val, v) in enumerate(ks):
            knob(c, x0 + 34 + (i % 2) * 100, 140 + (i // 2) * 108, 20, n, val, v)
    knob(c, 480, 404, 24, "ONE", "0.64", .64)
    # page index on a frosted strip, two rows, readable size
    x = 36
    for i, p in enumerate(PAGES):
        act = p == "GRAIN"; row = i // 10
        if i == 10: x = 36
        wdt = text_width(c, p, 8.5, "Cardo", track=1.2)
        if act:
            c.new_path(); c.rectangle(x - 6, 466 + row * 16, wdt + 12, 15); c.set_source_rgba(1, 1, 1, 0.92); c.fill()
        text(c, p, x, 477 + row * 16, 8.5, "Cardo", (0.15, 0.19, 0.17, 1) if act else DIM, bold=act, track=1.2)
        x += wdt + 22
    fx, fy, fw, fh = 24, 508, 912, 146
    text(c, "Grain", fx + 18, fy + 26, 17, "Cardo", WHITE, slant=True)
    text(c, "the cloud of small pieces", fx + 18, fy + 42, 10, "Cardo", DIM, slant=True)
    icon(c, "lock", fx + 26, fy + 64, 13, WHITE, 1.1); icon(c, "copy", fx + 50, fy + 65, 13, WHITE, 1.1)
    for i, (n, val, v) in enumerate(DECK):
        knob(c, fx + 236 + i * 98, fy + 62, 19, n, val, v)
    kx, ky, kw, kh = 24, 668, 912, 92
    wh, bl = keyboard_keys(kx, kw)
    for i, (x, w) in enumerate(wh):
        c.new_path(); c.rectangle(x + 0.6, ky, w - 1.2, kh)
        c.set_source_rgba(1, 1, 1, 0.92 if i in (14, 16, 18) else 0.16); c.fill_preserve()
        c.set_source_rgba(1, 1, 1, 0.6); c.set_line_width(0.6); c.stroke()
    for x, w in bl:
        c.new_path(); c.rectangle(x, ky, w, kh * 0.6); c.set_source_rgba(0.1, 0.13, 0.12, 0.9); c.fill()
    text(c, "Size \u2014 length of each grain. Short grains shimmer, long grains smear into a cloud.", 24, 790, 10, "Cardo", WHITE, slant=True)
    text(c, "VOICES 4/8    LIMIT \u25cb    CPU 12 %", 936, 790, 8.5, "Cardo", DIM, "right", bold=True, track=1.2)
    img = to_bgr(surf)
    if out: cv2.imwrite(out, img)
    return img

if __name__ == "__main__":
    render()
