# Concept A  "NEBELWALD"  - thin white calligraphic sigils over a misty drowned forest
import sys; import os; sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from common import *

def background(seed=3):
    rng = np.random.default_rng(seed)
    yy = np.linspace(0, 1, H, dtype=np.float32)[:, None]
    top = np.array([200, 204, 199], np.float32); bot = np.array([150, 162, 154], np.float32)   # BGR, pale fog to wet green
    img = (top * (1 - yy[..., None]) + bot * yy[..., None]) * np.ones((1, W, 1), np.float32)
    horizon = int(H * 0.80)
    fogn = noise(H, W, 300, seed + 1, 4)
    # few trunks, mostly far and pale; a handful of near dark ones toward the edges
    layers = [(0.10, 10), (0.28, 7), (0.5, 5), (0.85, 4)]
    for depth, n in layers:
        layer = np.zeros((H, W), np.float32)
        for k in range(n):
            if depth > 0.6:
                x = (rng.uniform(-0.02, 0.13) if k % 2 == 0 else rng.uniform(0.87, 1.02)) * W
            else:
                x = rng.uniform(0.0, 1.0) * W
            wdt = (5 + depth * 40) * S * rng.uniform(0.7, 1.2)
            base = horizon + depth * 0.05 * H
            lean = rng.uniform(-0.015, 0.015) * W
            pts = np.array([[x - wdt / 2, base], [x + wdt / 2, base], [x + wdt * 0.36 + lean, -10], [x - wdt * 0.36 + lean, -10]], np.int32)
            cv2.fillPoly(layer, [pts], 1.0, lineType=cv2.LINE_AA)
            if depth > 0.4 and rng.random() < 0.6:
                by = rng.uniform(0.2, 0.5) * base; d = rng.choice([-1, 1])
                cv2.line(layer, (int(x), int(by)), (int(x + d * wdt * 1.4), int(by - wdt * 1.6)), 1.0, max(1, int(wdt * 0.12)), cv2.LINE_AA)
        k = int((1 - depth) * 22 * S) | 1
        layer = cv2.GaussianBlur(layer, (k, k), 0)
        tone = np.array([170, 176, 170], np.float32) * (1 - depth) + np.array([58, 66, 62], np.float32) * depth
        # fog thickens towards the bottom of each trunk (low mist)
        mist = np.clip(1.0 - 0.5 * np.clip((yy - 0.45) / 0.4, 0, 1), 0.4, 1.0)
        op = (0.22 + 0.75 * depth) * (1 - 0.5 * fogn * (1 - depth)) * mist
        img = img * (1 - (layer * op)[..., None]) + tone * (layer * op)[..., None]
    # still water: soft reflection, darker
    wh = H - horizon
    refl = cv2.GaussianBlur(img[horizon - wh:horizon][::-1].copy(), (1, 9), 0)
    img[horizon:] = refl * 0.7 + np.array([70, 84, 74], np.float32) * 0.3
    img = img * 0.9 + 255 * 0.1 * fogn[..., None]
    # soft vignette and grain
    xx = np.linspace(-1, 1, W, dtype=np.float32)[None, :]
    vig = 1 - 0.18 * (xx ** 2 + (yy * 2 - 1) ** 2)
    img *= vig[..., None]
    img += rng.standard_normal((H, W, 1)).astype(np.float32) * 2.5
    return np.clip(img, 0, 255).astype(np.uint8)

WHITE = (1, 1, 1, 0.95); DIM = (1, 1, 1, 0.45); INK = (0.13, 0.16, 0.15, 0.85)

def knob(c, x, y, r, name, val, v, seed):
    # faint ring, bright value arc, calligraphic spike pointer, small curls on both sides
    a0, a1 = math.radians(135), math.radians(405)
    c.new_path(); c.set_line_width(0.6); c.set_source_rgba(*DIM); c.arc(x, y, r, a0, a1); c.stroke()
    c.set_line_width(1.3); c.set_source_rgba(*WHITE); c.arc(x, y, r, a0, a0 + (a1 - a0) * v); c.stroke()
    ang = a0 + (a1 - a0) * v
    px, py = x + math.cos(ang) * r * 0.95, y + math.sin(ang) * r * 0.95
    nx, ny = -math.sin(ang), math.cos(ang)
    c.move_to(x + nx * 2.2, y + ny * 2.2); c.curve_to(x + math.cos(ang) * r * .5 + nx * 1.4, y + math.sin(ang) * r * .5 + ny * 1.4, px, py, px, py)
    c.curve_to(px, py, x + math.cos(ang) * r * .5 - nx * 1.4, y + math.sin(ang) * r * .5 - ny * 1.4, x - nx * 2.2, y - ny * 2.2)
    c.close_path(); c.set_source_rgba(*WHITE); c.fill()
    text(c, name, x, y + r + 17, 7.6, "Cardo", WHITE, "center", track=1.6)
    text(c, val, x, y + r + 28, 8.5, "Cardo", DIM, "center", slant=True)

def render():
    img = background()
    surf, c = ctx_on(img)
    # top line: logo sigil + name, preset in the middle, quiet icons right
    draw_sigil2(c, 62, 27, 62, 30, 4, (1, 1, 1, 0.95), 0.6)
    text(c, "dr", 101, 32, 15, "Cardo", WHITE, "left", slant=True)
    text(c, "ONE", 117, 32, 15, "Cardo", WHITE, "left", track=2.5)
    text(c, PRESET[0], 480, 28, 17, "Cardo", WHITE, "center", slant=True)
    text(c, PRESET[1].upper() + "  \u00b7  412 / 1014", 480, 41, 7, "Cardo", DIM, "center", track=2)
    c.set_line_width(0.6); c.set_source_rgba(*DIM)
    for x in (385, 575): c.move_to(x, 24); c.line_to(x + (12 if x < 480 else -12), 24); c.stroke()
    for i, k in enumerate(["dice", "lock", "undo", "redo", "AB", "stop", "save"]):
        if k == "AB": text(c, "A\u2009/\u2009B", 700 + i * 34, 30, 10, "Cardo", WHITE, "center")
        else: icon(c, k, 700 + i * 34, 26, 13, WHITE, 0.8)
    c.set_line_width(0.5); c.set_source_rgba(*DIM); c.move_to(24, 54); c.line_to(936, 54); c.stroke()

    # SOURCE / TEXTURE columns
    for col, (title, ks, x0) in enumerate((("Source", SOURCE, 48), ("Texture", TEXTURE, 744))):
        text(c, title, x0 + 84, 86, 15, "Cardo", WHITE, "center", slant=True)
        c.set_line_width(0.5); c.set_source_rgba(*DIM); c.move_to(x0 + 40, 94); c.line_to(x0 + 128, 94); c.stroke()
        for i, (n, val, v) in enumerate(ks):
            knob(c, x0 + 34 + (i % 2) * 100, 140 + (i // 2) * 108, 21, n, val, v, 100 + col * 10 + i)
    # centre: the sound as a breathing sigil (the scope), ONE below
    draw_sigil2(c, 480, 236, 400, 270, 3, (1, 1, 1, 0.92), 1.0)
    c.new_path(); c.set_line_width(0.6); c.set_source_rgba(1, 1, 1, 0.5); c.arc(480, 230, 116, 0, 2 * math.pi); c.stroke()
    c.set_source_rgba(1, 1, 1, 0.25); c.arc(480, 230, 122, 0, 2 * math.pi); c.stroke()
    knob(c, 480, 404, 26, "ONE", "0.64", .64, 5)

    # page index: a line of small serif words, the active one in italic with a tick
    y = 478
    c.set_line_width(0.5); c.set_source_rgba(*DIM); c.move_to(24, y - 14); c.line_to(936, y - 14); c.stroke()
    x = 30
    for i, p in enumerate(PAGES):
        act = p == "GRAIN"
        wdt = text(c, p.title() if act else p, x, y + (0 if i < 10 else 14), 7.2 if not act else 9.5, "Cardo",
                   WHITE if act else DIM, slant=act, track=0 if act else 1.1)
        if i == 9: x = 30 - 0; 
        x = 30 if i == 9 else x + wdt + 16
    # deck page: GRAIN with seven knobs inside a thin ornamental frame
    fx, fy, fw, fh = 24, 508, 912, 146
    c.new_path(); c.set_line_width(0.6); c.set_source_rgba(1, 1, 1, 0.55); c.rectangle(fx, fy, fw, fh); c.stroke()
    for cx in (fx, fx + fw):
        draw_sigil2(c, cx, fy + fh / 2, 36, fh * 0.7, 8, (1, 1, 1, 0.6), 0.5, double=False)
    text(c, "Grain", fx + 18, fy + 22, 14, "Cardo", WHITE, slant=True)
    text(c, "THE CLOUD OF SMALL PIECES", fx + 18, fy + 34, 6.5, "Cardo", DIM, track=1.6)
    icon(c, "lock", fx + fw - 44, fy + 17, 11, WHITE, 0.8); icon(c, "copy", fx + fw - 22, fy + 18, 11, WHITE, 0.8)
    for i, (n, val, v) in enumerate(DECK):
        knob(c, fx + 230 + i * 98, fy + 58, 19, n, val, v, 300 + i)
    # keyboard: outlines only, pressed keys glow
    kx, ky, kw, kh = 24, 668, 912, 92
    wh, bl = keyboard_keys(kx, kw)
    pressed = {14, 16, 18}
    for i, (x, w) in enumerate(wh):
        c.new_path(); c.rectangle(x + 0.5, ky, w - 1, kh)
        c.set_source_rgba(1, 1, 1, 0.38 if i in pressed else 0.07); c.fill_preserve()
        c.set_source_rgba(1, 1, 1, 0.55); c.set_line_width(0.5); c.stroke()
    for x, w in bl:
        c.new_path(); c.rectangle(x, ky, w, kh * 0.6); c.set_source_rgba(0.12, 0.15, 0.14, 0.55); c.fill_preserve()
        c.set_source_rgba(1, 1, 1, 0.5); c.set_line_width(0.5); c.stroke()
    # info line
    text(c, "Size  \u2014  length of each grain. Short grains shimmer, long grains smear into a cloud.", 26, 787, 8.5, "Cardo", WHITE, slant=True)
    text(c, "VOICES \u00b7\u00b7\u00b7\u00b7\u00b7     LIMIT \u25cb     CPU 12 %", 934, 787, 7, "Cardo", DIM, "right", track=1.3)
    return to_bgr(surf)

if __name__ == "__main__":
    cv2.imwrite("/tmp/des/A_nebelwald.png", render())
