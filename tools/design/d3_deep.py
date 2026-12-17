# D3  "ABDRUCK" with depth: ghost prints and stains under the ink, wet sheen on the ink, the paper lifted
# off the moss (shadow), paper controls casting shadows, tape, in-focus ferns and seed fluff in front.
import sys; import os; sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from common import *
from d_ink import plate, TEAR
from d3_ui import draw_ui
from a3_deep import shape_mask

def fern_mask(fronds, width=2.2):
    surf = cairo.ImageSurface(cairo.FORMAT_A8, W, H); c = cairo.Context(surf); c.scale(S, S)
    for (x0, y0, ang, L, side) in fronds:
        pts = []; x, y, a = x0, y0, ang
        for i in range(60):
            pts.append((x, y, a)); a += 0.02 * side; x += math.cos(a) * L / 60; y += math.sin(a) * L / 60
        c.set_line_width(width); c.move_to(*pts[0][:2])
        for p in pts[1:]: c.line_to(*p[:2])
        c.stroke()
        for i in range(2, 58, 2):
            x, y, a = pts[i]; t = i / 60; ln = (1 - t) * L * 0.2 + 3
            for s in (1, -1):
                c.save(); c.translate(x, y); c.rotate(a + s * 1.1); c.scale(1, 0.3)
                c.arc(ln / 2, 0, ln / 2, 0, 2 * math.pi); c.restore(); c.fill()
    surf.flush()
    return np.ndarray((H, surf.get_stride()), np.uint8, buffer=surf.get_data())[:, :W].astype(np.float32) / 255

def render(t=0.0, pre=None, ui=None, post=None, tape=False, ferns=True, plate_rect=(392, 14, 176, 38), kb_rect=(24, 668, 912, 92), dark=None, shapes=None, ghost=True, fluff=True, edge_line=True, **kw):
    base = plate(**kw).astype(np.float32)
    _b0 = base
    ghost_on = ghost
    moss_geo = cv2.GaussianBlur(np.clip((_b0[..., 1] - _b0[..., 2] - 6) / 10, 0, 1), (0, 0), 1.0)
    moss_geo = cv2.morphologyEx(moss_geo, cv2.MORPH_CLOSE, np.ones((15, 15), np.uint8))
    if pre: base = pre(base)
    b, g, r = base[..., 0], base[..., 1], base[..., 2]
    moss = np.clip((g - r - 6) / 10, 0, 1); moss = cv2.GaussianBlur(moss, (0, 0), 1.0)
    moss = moss_geo              # geometry from the bare plate (green ink must not count as moss)
    paper = 1 - moss
    gray = base.mean(2)
    ink = ((gray < 80) * paper).astype(np.float32)
    bright = np.clip((gray - 150) / 80, 0, 1) * paper
    img = base.copy()
    # --- below the ink: an older, offset print and tea stains (paper has a history)
    ghost_src = plate(seed=29, level=0.6).astype(np.float32).mean(2)
    ghost = (ghost_src < 80).astype(np.float32)
    ghost = cv2.warpAffine(ghost, np.float32([[1, 0, 16 * S], [0, 1, 12 * S]]), (W, H))
    ghost = cv2.GaussianBlur(ghost, (0, 0), 2.5 * S)
    img = img * (1 - (0.10 * ghost * bright * (1 if ghost_on else 0))[..., None] * np.array([0.9, 0.92, 0.85], np.float32))
    st = np.zeros((H, W), np.float32)
    rr = random.Random(4)
    for k in range(5):
        cx, cy, rad = rr.uniform(80, 880), rr.uniform(60, 420), rr.uniform(30, 70)
        pts = [(cx + math.cos(a) * rad * (1 + 0.08 * math.sin(a * 5 + k)), cy + math.sin(a) * rad * (1 + 0.08 * math.cos(a * 3 + k))) for a in np.linspace(0, 2 * math.pi, 90)]
        cv2.polylines(st, [np.array([[x * S, y * S] for x, y in pts], np.int32)], True, 1.0, int(2 * S), cv2.LINE_AA)
    st = cv2.GaussianBlur(st, (0, 0), 1.5 * S)
    img = img * (1 - (0.10 * st * bright)[..., None] * np.array([1.0, 0.75, 0.45], np.float32))
    # --- the ink: bleed halo into the paper and a wet sheen on the blots (light from the upper left)
    halo = np.clip(cv2.GaussianBlur(ink, (0, 0), 3 * S) - ink, 0, 1)
    img = img * (1 - (0.28 * halo * paper)[..., None] * np.array([0.7, 0.85, 1.0], np.float32))
    # wet sheen: a soft highlight just inside the upper-left rim of each blot
    inner = cv2.erode(ink, np.ones((int(3 * S), int(3 * S)), np.uint8))
    ib = cv2.GaussianBlur(ink, (0, 0), 4 * S)
    gx = cv2.Sobel(ib, cv2.CV_32F, 1, 0, ksize=5); gy = cv2.Sobel(ib, cv2.CV_32F, 0, 1, ksize=5)
    sheen = cv2.GaussianBlur(np.clip((gx + gy) * 0.9, 0, 1) * inner, (0, 0), 1.5 * S)
    img += (70 * sheen)[..., None] * np.array([1.0, 0.98, 0.95], np.float32)
    if dark:   # dark skin: black paper, light ink (luminance inverted, then tinted)
        lum = img.mean(2, keepdims=True) / 255.0
        ti = np.clip((0.97 - lum) / 0.90, 0, 1) ** 0.9           # 0 = bare paper, 1 = full ink
        inv = np.array(dark[0], np.float32) * (1 - ti) + np.array(dark[1], np.float32) * ti
        inv = inv + (img - img.mean(2, keepdims=True)) * 0.0 + 6 * (noise(H, W, 5, 33, 2)[..., None] - 0.5)
        img = img * moss[..., None] + inv * paper[..., None]
    # --- the paper lifts off the moss: shadow under the torn edge
    pl = cv2.warpAffine(paper, np.float32([[1, 0, 2 * S], [0, 1, 11 * S]]), (W, H))
    sh = cv2.GaussianBlur(pl, (0, 0), 6 * S)
    img = img * (1 - (0.62 * sh * moss)[..., None])
    # moss depth: darker hollows, lighter tips
    tips = noise(H, W, 3, 61, 2); hol = noise(H, W, 26, 62, 3)
    img = img * (1 + moss[..., None] * (0.35 * (tips[..., None] - 0.5) - 0.35 * (hol[..., None] - 0.5)))
    # --- shadows of the paper controls lying on top
    if shapes is None:
        shapes = [('r', 18, 482, 924, 40), ('r',) + tuple(kb_rect), ('r',) + tuple(plate_rect), ('c', 480, 396, 34)]
        shapes += [('c', 236 + i * 100, 580, 19) for i in range(7)]
        shapes += [('c', x0 + 38 + (i % 2) * 92, 140 + (i // 2) * 104, 19) for x0 in (40, 752) for i in range(6)]
    sm = cv2.GaussianBlur(shape_mask(shapes, 3, 6), (0, 0), 4.5 * S)
    img = img * (1 - (sm * (0.20 + 0.40 * moss))[..., None])
    surf, c = ctx_on(np.clip(img, 0, 255).astype(np.uint8))
    (ui or draw_ui)(c)
    # tape holding the strip and the preset label
    for (x, y, a) in (((14, 476, -0.3), (930, 478, 0.25), (386, 12, -0.2), (562, 14, 0.3)) if tape else ()):
        c.save(); c.translate(x, y); c.rotate(a); c.new_path(); c.rectangle(-16, -7, 32, 14)
        c.set_source_rgba(0.93, 0.90, 0.80, 0.55); c.fill(); c.restore()
    # paper edge highlight on the keys (they are cut-outs, lifted)
    if edge_line: c.new_path(); c.set_line_width(0.8); c.set_source_rgba(1, 1, 1, 0.8); c.move_to(24, 668); c.line_to(936, 668); c.stroke()
    if post: post(c)
    out = to_bgr(surf).astype(np.float32)
    # --- foreground: sharp ferns growing over the bottom corners (with their own shadow), fluff and a soft leaf
    fr = fern_mask([(-6, 812, -1.35, 230, 1), (14, 812, -1.6, 170, 1), (-12, 790, -0.95, 160, 1),
                    (966, 812, -1.8, 230, -1), (946, 812, -1.55, 170, -1), (972, 790, -2.2, 160, -1)], width=2.6)
    frsh = cv2.GaussianBlur(cv2.warpAffine(fr, np.float32([[1, 0, 4 * S], [0, 1, 7 * S]]), (W, H)), (0, 0), 4 * S)
    if not ferns: fr = fr * 0; frsh = frsh * 0
    out = out * (1 - 0.45 * frsh[..., None])
    vein = noise(H, W, 5, 70, 2)
    fcol = np.array([58, 128, 82], np.float32) * (0.8 + 0.4 * vein[..., None])
    out = out * (1 - fr[..., None]) + fcol * fr[..., None]
    leaf = np.zeros((H, W), np.float32)
    cv2.ellipse(leaf, (int(1010 * S), int(-10 * S)), (int(150 * S), int(60 * S)), 35, 0, 360, 1.0, -1, cv2.LINE_AA)
    cv2.ellipse(leaf, (int(-40 * S), int(500 * S)), (int(110 * S), int(40 * S)), -20, 0, 360, 1.0, -1, cv2.LINE_AA)
    leaf = cv2.GaussianBlur(leaf, (0, 0), 9 * S)
    if not ferns: leaf *= 0
    out = out * (1 - 0.85 * leaf[..., None]) + np.array([40, 80, 52], np.float32) * 0.85 * leaf[..., None]
    rr = random.Random(9); fl = np.zeros((H, W), np.float32)
    for k in range(26):
        x = (rr.uniform(0, 960) + t * rr.uniform(-8, 8)) % 960; y = (rr.uniform(440, 800) - t * rr.uniform(3, 9)) % 800
        cv2.circle(fl, (int(x * S), int(y * S)), int(rr.uniform(1.0, 2.6) * S), 1.0, -1, cv2.LINE_AA)
    if fluff: out += 255 * 0.75 * cv2.GaussianBlur(fl, (0, 0), 0.8 * S)[..., None]
    yy = np.linspace(0, 1, H, dtype=np.float32)[:, None]; xx = np.linspace(0, 1, W, dtype=np.float32)[None, :]
    out *= (1 - 0.22 * (((xx - 0.5) * 2) ** 2 * 0.6 + ((yy - 0.5) * 2) ** 2 * 0.5))[..., None]
    return np.clip(out, 0, 255).astype(np.uint8)

if __name__ == "__main__":
    cv2.imwrite("/tmp/des/D3_abdruck_tiefe.png", render())
