# A3  "NEBELWALD" with depth: sky + light, far ridge, four tree planes with drifting mist between them,
# god rays, near framing trunks, UI glass with shadows, out-of-focus ferns / branches / spores in front.
import sys; import os; sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from common import *
from a2_nebel import knob, WHITE, DIM

def fcol(bgr): return np.array(bgr, np.float32)

def over(img, col, alpha):
    """composite a flat colour (or colour image) with alpha (HxW) over img (float)"""
    a = alpha[..., None]
    return img * (1 - a) + (col if np.ndim(col) == 3 else np.array(col, np.float32)) * a

class Scene:
    """static parts built once; animated parts drawn per frame with time t (seconds)"""
    def __init__(self, seed=5):
        self.rng = np.random.default_rng(seed)
        rng = self.rng
        yy = np.linspace(0, 1, H, dtype=np.float32)[:, None]
        xx = np.linspace(0, 1, W, dtype=np.float32)[None, :]
        self.yy, self.xx = yy, xx
        # 0 sky: cool grey-green with a soft sun behind the canopy (upper right)
        sky = fcol((192, 198, 192)) * (1 - yy[..., None]) + fcol((160, 172, 164)) * yy[..., None]
        sun = np.exp(-(((xx - 0.97) / 0.30) ** 2 + ((yy + 0.05) / 0.40) ** 2))
        self.sky = sky + 40 * sun[..., None] * np.ones((1, 1, 3), np.float32) * fcol((0.9, 1.0, 1.05))
        # 1 far ridge, barely there
        r = np.random.default_rng(seed + 1)
        xs = np.arange(W, dtype=np.float32); n = np.zeros(W, np.float32); a = 1
        for o in range(5):
            k = max(2, int(W / 500 * 2 ** o)); n += np.interp(xs, np.linspace(0, W, k + 1), r.random(k + 1)) * a; a *= 0.5
        top = (0.50 - 0.12 * n / 1.9) * H
        self.ridge = cv2.GaussianBlur((np.arange(H)[:, None] > top[None, :]).astype(np.float32), (0, 0), 3 * S) * 0.35
        # 2..5 tree planes (alpha + tone), built as masks
        self.planes = []
        horizon = int(H * 0.80)
        for depth, n_tr, xr in ((0.12, 12, (0, 1)), (0.30, 8, (0, 1)), (0.52, 6, (0, 1)), (0.78, 4, None)):
            m = np.zeros((H, W), np.float32)
            for k in range(n_tr):
                if xr is None:
                    x = (rng.uniform(0.02, 0.16) if k % 2 == 0 else rng.uniform(0.84, 0.98)) * W
                else:
                    x = rng.uniform(*xr) * W
                w = (5 + depth * 44) * S * rng.uniform(0.7, 1.2)
                base = horizon + depth * 0.06 * H; lean = rng.uniform(-0.012, 0.012) * W
                pts = np.array([[x - w / 2, base], [x + w / 2, base], [x + w * 0.36 + lean, -10], [x - w * 0.36 + lean, -10]], np.int32)
                cv2.fillPoly(m, [pts], 1.0, lineType=cv2.LINE_AA)
                for _ in range(rng.integers(0, 3)):
                    by = rng.uniform(0.15, 0.55) * base; d = rng.choice([-1, 1])
                    cv2.line(m, (int(x), int(by)), (int(x + d * w * 1.5), int(by - w * 1.4)), 1.0, max(1, int(w * 0.12)), cv2.LINE_AA)
            m = cv2.GaussianBlur(m, (0, 0), max(0.5, (1 - depth) * 9 * S))
            bark = noise(H, W, 6 + 10 * depth, seed + int(depth * 100), 3)
            tone = fcol((150, 158, 152)) * (1 - depth) + fcol((40, 48, 44)) * depth
            tone = tone * (0.85 + 0.3 * bark[..., None] * depth)
            self.planes.append((depth, m, tone))
        # 6 near framing trunks: big, dark, sharp, partly out of frame
        nm = np.zeros((H, W), np.float32)
        for x, w in ((-0.015, 0.06), (1.01, 0.07)):
            X = x * W; Wd = w * W
            pts = np.array([[X - Wd / 2, H], [X + Wd / 2, H], [X + Wd * 0.42, -10], [X - Wd * 0.42, -10]], np.int32)
            cv2.fillPoly(nm, [pts], 1.0, lineType=cv2.LINE_AA)
        self.near = cv2.GaussianBlur(nm, (0, 0), 1.0)
        bark = noise(H, W, 4, seed + 70, 4)
        self.near_tone = fcol((38, 44, 42)) * (0.6 + 0.8 * bark[..., None])
        self.horizon = horizon
        # god rays: angular noise from the sun
        yy2, xx2 = np.mgrid[0:H, 0:W].astype(np.float32)
        ang = np.arctan2(yy2 - (-0.08 * H), xx2 - 0.97 * W)
        self.ray_ang = ang
        self.ray_dist = np.sqrt((yy2 + 0.08 * H) ** 2 + (xx2 - 0.97 * W) ** 2) / H
        # foreground: ferns and a hanging branch (masks, out of focus)
        self.fern = self._ferns(); self.branch = self._branch()
        self.spore_seed = seed + 90

    def _ferns(self):
        surf = cairo.ImageSurface(cairo.FORMAT_A8, W, H); c = cairo.Context(surf); c.scale(S, S)
        def frond(x0, y0, ang, L, side, seed):
            r = random.Random(seed); pts = []; x, y = x0, y0; a = ang
            for i in range(60):
                pts.append((x, y, a)); a += 0.018 * side; x += math.cos(a) * L / 60; y += math.sin(a) * L / 60
            c.set_line_width(2.6); c.move_to(*pts[0][:2])
            for p in pts[1:]: c.line_to(*p[:2])
            c.stroke()
            for i in range(2, 58, 2):
                x, y, a = pts[i]; t = i / 60; ln = (1 - t) * L * 0.22 + 4
                for s in (1, -1):
                    pa = a + s * 1.15
                    c.save(); c.translate(x, y); c.rotate(pa); c.scale(1, 0.28)
                    c.arc(ln / 2, 0, ln / 2, 0, 2 * math.pi); c.restore(); c.fill()
        frond(-50, 800, -0.85, 190, 1, 1); frond(-40, 830, -1.2, 150, 1, 2); frond(-70, 720, -0.45, 150, 1, 3)
        frond(1010, 800, -2.3, 190, -1, 4); frond(1000, 830, -1.95, 150, -1, 5); frond(1030, 720, -2.7, 150, -1, 6)
        surf.flush()
        m = np.ndarray((H, surf.get_stride()), np.uint8, buffer=surf.get_data())[:, :W].astype(np.float32) / 255
        return m

    def _branch(self):
        surf = cairo.ImageSurface(cairo.FORMAT_A8, W, H); c = cairo.Context(surf); c.scale(S, S)
        r = random.Random(8)
        for (x0, y0, x1, y1) in ((-20, 70, 130, 0), (980, 120, 840, -10)):
            c.set_line_width(4); c.move_to(x0, y0); c.curve_to((x0 + x1) / 2, y0 + 10, (x0 + x1) / 2, y1 + 30, x1, y1); c.stroke()
            for i in range(26):     # hanging lichen strands
                t = i / 25; x = x0 + (x1 - x0) * t; y = y0 + (y1 - y0) * t + 12
                ln = r.uniform(20, 70); c.set_line_width(r.uniform(1, 2.2))
                c.move_to(x, y); c.curve_to(x + r.uniform(-6, 6), y + ln * 0.4, x + r.uniform(-8, 8), y + ln * 0.7, x + r.uniform(-5, 5), y + ln); c.stroke()
        surf.flush()
        return np.ndarray((H, surf.get_stride()), np.uint8, buffer=surf.get_data())[:, :W].astype(np.float32) / 255

    def background(self, t=0.0, fog_amt=0.0):
        img = self.sky.copy()
        img = over(img, fcol((170, 176, 168)), self.ridge)
        yy = self.yy
        for i, (depth, m, tone) in enumerate(self.planes):
            # a mist band drifts in front of every plane (slower further back): depth between the layers
            band_y = 0.45 + 0.12 * i
            bn = noise(H // 4, W // 4 + 40, 30, 200 + i, 3)
            shift = int((t * (6 + 10 * depth)) % 40)
            bn = cv2.resize(bn[:, shift:shift + W // 4], (W, H), interpolation=cv2.INTER_LINEAR)
            band = np.clip(1 - np.abs(yy - band_y) / 0.16, 0, 1) * (0.15 + 0.55 * bn) * (0.45 + fog_amt)
            img = over(img, fcol((214, 220, 214)), np.clip(band, 0, 0.9))
            op = (0.40 + 0.60 * depth)
            px = int(round(depth * 7 * S * math.sin(t * 0.45)))        # parallax: near planes move more
            img = over(img, np.roll(tone, px, 1), np.roll(m, px, 1) * op)
        # god rays through the trees
        rays = (0.5 + 0.5 * np.sin(self.ray_ang * 46 + 0.3 * math.sin(t * 0.4))) * (0.5 + 0.5 * np.sin(self.ray_ang * 17 + 1.3))
        rays = np.clip(rays - 0.45, 0, 1) * np.exp(-self.ray_dist * 1.3) * (1 - yy * 0.6)
        img += 55 * rays[..., None]
        # water: reflection of everything above
        h0 = self.horizon; wh = H - h0
        refl = cv2.GaussianBlur(img[h0 - wh:h0][::-1].copy(), (1, 0), sigmaX=0.1, sigmaY=4 * S)
        rip = noise(wh, W, 24, 300, 2)
        mx = (np.arange(W, dtype=np.float32)[None, :] + (rip - 0.5) * 8 * S * (1 + 0.3 * math.sin(t))).astype(np.float32)
        my = np.repeat(np.arange(wh, dtype=np.float32)[:, None], W, 1)
        refl = cv2.remap(refl.astype(np.float32), mx, my, cv2.INTER_LINEAR)
        img[h0:] = refl * 0.72 + fcol((70, 84, 74)) * 0.28
        # near framing trunks
        img = over(img, self.near_tone, self.near)
        return img

    def foreground(self, img, t=0.0):
        # out-of-focus ferns and lichen (strong blur = very close to the lens), gently swaying
        sway = 3 * S * math.sin(t * 0.7)
        M = np.float32([[1, 0, sway], [0, 1, 0]])
        fern = cv2.warpAffine(self.fern, M, (W, H))
        fern = cv2.GaussianBlur(fern, (0, 0), 4.5 * S)
        img = over(img, fcol((20, 34, 26)), np.clip(fern * 1.4, 0, 0.92))
        br = cv2.warpAffine(self.branch, np.float32([[1, 0, -sway * 0.6], [0, 1, sway * 0.3]]), (W, H))
        br = cv2.GaussianBlur(br, (0, 0), 3.5 * S)
        img = over(img, fcol((30, 40, 36)), np.clip(br * 1.2, 0, 0.85))
        # spores / dust in three depths: tiny sharp, soft, big bokeh
        r = random.Random(self.spore_seed)
        layers = [(22, 1.1, 1.2, 0.7, 0.8), (18, 2.4, 1.8, 2.0, 0.45), (8, 10.0, 0.0, 6.0, 0.18)]
        for count, rad, sharp, blur, alpha in layers:
            m = np.zeros((H, W), np.float32)
            for k in range(count):
                x = (r.uniform(0, 960) + t * r.uniform(-6, 6) * (1 + blur)) % 960
                y = (r.uniform(0, 800) - t * r.uniform(2, 10) * (1 + blur * 0.5)) % 800
                cv2.circle(m, (int(x * S), int(y * S)), max(1, int(rad * S)), 1.0, -1, cv2.LINE_AA)
            if blur: m = cv2.GaussianBlur(m, (0, 0), blur * S)
            img = img + 255 * alpha * np.clip(m * (1.5 if blur else 1), 0, 1)[..., None] * fcol((0.95, 1.0, 1.0))
        # vignette for depth
        v = 1 - 0.28 * (((self.xx - 0.5) * 2) ** 2 * 0.6 + ((self.yy - 0.45) * 2) ** 2 * 0.5)
        return img * v[..., None]

def ui_shapes():
    SK = [(x0 + 34 + (i % 2) * 100, 140 + (i // 2) * 108) for x0 in (48, 744) for i in range(6)]
    shapes = [('c', x, y, 34) for x, y in SK] + [('c', 480, 404, 38)]
    shapes += [('r', 24, 462, 912, 38), ('r', 24, 508, 912, 146), ('r', 24, 668, 912, 92), ('r', 0, 0, 960, 52)]
    shapes += [('r', 48 + 44, 70, 80, 26), ('r', 744 + 44, 70, 80, 26)]
    return shapes

def shape_mask(shapes, dx=0, dy=0):
    m = np.zeros((H, W), np.float32)
    for sh in shapes:
        if sh[0] == 'c': cv2.circle(m, (int((sh[1] + dx) * S), int((sh[2] + dy) * S)), int(sh[3] * S), 1.0, -1, cv2.LINE_AA)
        else: cv2.rectangle(m, (int((sh[1] + dx) * S), int((sh[2] + dy) * S)), (int((sh[1] + sh[3] + dx) * S), int((sh[2] + sh[4] + dy) * S)), 1.0, -1)
    return m

def sigil_mask(seed, cx, cy, w, h, width=2.0, **kw):
    surf = cairo.ImageSurface(cairo.FORMAT_A8, W, H); c = cairo.Context(surf); c.scale(S, S)
    draw_sigil2_dyn(c, cx, cy, w, h, seed, (1, 1, 1, 1), width, double=False, **kw)
    surf.flush(); return np.ndarray((H, surf.get_stride()), np.uint8, buffer=surf.get_data())[:, :W].astype(np.float32) / 255

def frame(scene, t=0.0, level=0.7, bright=0.6, release=0.8, ui=True, fg=True, ui_fn=None, shapes=None, sig=(480, 226, 380, 240)):
    img = scene.background(t, fog_amt=0.25 * (1 - level))
    open_ = 0.6 + 0.8 * level; curl = 0.6 + 0.8 * bright; tend = 0.6 + 0.8 * release
    sm = sigil_mask(3, sig[0], sig[1], sig[2], sig[3], width=1.0, open_=open_, curl=curl, tendril=tend)
    # the sigil lights the fog around it (big soft halo) - behind the glass panels
    # a darker pocket in the fog behind the sigil, so its light reads
    pocket = np.exp(-(((scene.xx - sig[0] / 960) / 0.22) ** 2 + ((scene.yy - sig[1] / 800 - 0.01) / 0.24) ** 2))
    img = img * (1 - 0.32 * pocket[..., None])
    hal = cv2.GaussianBlur(sm, (0, 0), 60 * S); hal = hal / (hal.max() + 1e-6)
    img = img + 255 * (0.10 + 0.18 * level) * hal[..., None]
    if ui:
        shapes = shapes if shapes is not None else ui_shapes()
        sh = cv2.GaussianBlur(shape_mask(shapes, 3, 7), (0, 0), 6 * S)       # drop shadows of the glass
        img = img * (1 - 0.30 * sh[..., None])
        img = frost(np.clip(img, 0, 255).astype(np.uint8), shapes, blur=7, tint=(52, 62, 56), amount=0.40).astype(np.float32)
    gl = cv2.GaussianBlur(sm, (0, 0), 4 * S); gl = np.minimum(gl * 1.6, 0.35)
    img = img + 255 * (0.25 + 0.3 * level) * gl[..., None]
    surf, c = ctx_on(np.clip(img, 0, 255).astype(np.uint8))
    # fireflies around the sigil = grains (bright, in the mid depth)
    rr = random.Random(3)
    for k in range(int(10 + 30 * level)):
        a = rr.uniform(0, 2 * math.pi) + t * rr.uniform(-0.3, 0.3); d = rr.uniform(60, 190) * (0.7 + 0.5 * level)
        x, y = sig[0] + math.cos(a) * d * 1.25 * sig[2] / 380, sig[1] + math.sin(a) * d * 0.75 * sig[3] / 240 - 6 * math.sin(t * 1.3 + k)
        for rad, al in ((6, 0.10), (3.5, 0.18), (1.3, 1)):
            c.new_path(); c.arc(x, y, rad, 0, 2 * math.pi); c.set_source_rgba(1, 0.97, 0.82, al); c.fill()
    draw_sigil2_dyn(c, sig[0], sig[1], sig[2], sig[3], 3, (1, 1, 1, 0.96), 1.1, open_=open_, curl=curl, tendril=tend)
    if ui:
        # glass edges: light catches the top-left rim of every panel and disc
        c.set_line_width(0.9)
        for s in shapes:
            c.new_path(); c.set_source_rgba(1, 1, 1, 0.45)
            if s[0] == 'c': c.arc(s[1], s[2], s[3] - 0.5, math.pi * 0.95, math.pi * 1.75)
            else: c.move_to(s[1], s[2] + s[4]); c.line_to(s[1], s[2]); c.line_to(s[1] + s[3], s[2])
            c.stroke()
        (ui_fn or draw_ui)(c, level)
    out = to_bgr(surf).astype(np.float32)
    if fg: out = scene.foreground(out, t)
    return np.clip(out, 0, 255).astype(np.uint8)

CFG = dict(left=None, right=None, titles=("Source", "Texture"), pages=None, active="GRAIN", deck=("Grain", "the cloud of small pieces"),
           deck_knobs=None, bottom="keys", suffix="", preset=None, info="VOICES 4/8    LIMIT \u25cb    CPU 12 %")

def draw_ui(c, level):
    L = CFG["left"] or SOURCE; R = CFG["right"] or TEXTURE; PG = CFG["pages"] or PAGES; DK = CFG["deck_knobs"] or DECK
    PR = CFG["preset"] or (PRESET[0], "PADS  \u00b7  412 / 1014")
    c.new_path(); c.set_line_width(0.7); c.set_source_rgba(1, 1, 1, 0.45); c.arc(480, 226, 118 + 14 * level, 0, 2 * math.pi); c.stroke()
    draw_sigil2(c, 50, 26, 50, 26, 4, (1, 1, 1, 1), 0.7)
    text(c, "dr", 84, 32, 16, "Cardo", WHITE, slant=True); w_ = text(c, "ONE", 100, 32, 16, "Cardo", WHITE, track=2.5)
    if CFG["suffix"]: text(c, CFG["suffix"], 106 + w_, 32, 11, "Cardo", DIM, bold=True, track=2)
    text(c, PR[0], 480, 28, 18, "Cardo", WHITE, "center", slant=True)
    text(c, PR[1], 480, 43, 8, "Cardo", DIM, "center", bold=True, track=2)
    for i, k in enumerate(["dice", "lock", "undo", "redo", "AB", "stop", "save"]):
        if k == "AB": text(c, "A/B", 720 + i * 32, 31, 11, "Cardo", WHITE, "center", bold=True)
        else: icon(c, k, 720 + i * 32, 26, 14, WHITE, 1.2)
    for col, (title, ks, x0) in enumerate(((CFG["titles"][0], L, 48), (CFG["titles"][1], R, 744))):
        text(c, title, x0 + 84, 89, 16, "Cardo", WHITE, "center", slant=True)
        for i, (n, val, v) in enumerate(ks):
            knob(c, x0 + 34 + (i % 2) * 100, 140 + (i // 2) * 108, 20, n, val, v)
    knob(c, 480, 404, 24, "ONE", "0.64", .64)
    x = 36
    for i, p in enumerate(PG):
        act = p == CFG["active"]; row = i // 10
        if i == 10: x = 36
        wdt = text_width(c, p, 8.5, "Cardo", track=1.2)
        if act:
            c.new_path(); c.rectangle(x - 6, 466 + row * 16, wdt + 12, 15); c.set_source_rgba(1, 1, 1, 0.92); c.fill()
        text(c, p, x, 477 + row * 16, 8.5, "Cardo", (0.15, 0.19, 0.17, 1) if act else DIM, bold=act, track=1.2)
        x += wdt + 22
    fx, fy = 24, 508
    text(c, CFG["deck"][0], fx + 18, fy + 26, 17, "Cardo", WHITE, slant=True)
    text(c, CFG["deck"][1], fx + 18, fy + 42, 10, "Cardo", DIM, slant=True)
    icon(c, "lock", fx + 26, fy + 64, 13, WHITE, 1.1); icon(c, "copy", fx + 50, fy + 65, 13, WHITE, 1.1)
    for i, (n, val, v) in enumerate(DK):
        knob(c, fx + 236 + i * 98, fy + 62, 19, n, val, v)
    if CFG["bottom"] == "input":       # drONE FX: the captured input as a white waveform on the glass
        r = random.Random(3); cy = 714
        c.new_path()
        for k in range(0, 896, 2):
            t = k / 896; env = (0.35 + 0.65 * abs(math.sin(t * 7.3))) * (0.6 + 0.4 * math.sin(t * 2.1 + 1)) * min(1, t * 8)
            a = env * 36 * (0.6 + 0.4 * r.random()); c.rectangle(32 + k, cy - a, 1.1, 2 * a)
        c.set_source_rgba(1, 1, 1, 0.85); c.fill()
        c.new_path(); c.rectangle(32 + 0.35 * 896 - 24, 670, 48, 88); c.set_source_rgba(1, 1, 1, 0.12); c.fill()
        c.new_path(); c.set_line_width(1.2); c.set_source_rgba(1, 0.9, 0.7, 1); c.move_to(32 + 0.35 * 896, 670); c.line_to(32 + 0.35 * 896, 758); c.stroke()
        text(c, "INPUT  \u00b7  4.2 s captured", 34, 684, 8, "Cardo", WHITE, bold=True, track=1.2)
    else:
        _keys(c)
    text(c, "Size \u2014 length of each grain. Short grains shimmer, long grains smear into a cloud.", 24, 790, 10, "Cardo", WHITE, slant=True)
    text(c, CFG["info"], 936, 790, 8.5, "Cardo", DIM, "right", bold=True, track=1.2)

def _keys(c):
    kx, ky, kw, kh = 24, 668, 912, 92
    wh, bl = keyboard_keys(kx, kw)
    for i, (x, w) in enumerate(wh):
        c.new_path(); c.rectangle(x + 0.6, ky, w - 1.2, kh)
        c.set_source_rgba(1, 1, 1, 0.92 if i in (14, 16, 18) else 0.16); c.fill_preserve()
        c.set_source_rgba(1, 1, 1, 0.6); c.set_line_width(0.6); c.stroke()
    for x, w in bl:
        c.new_path(); c.rectangle(x, ky, w, kh * 0.6); c.set_source_rgba(0.1, 0.13, 0.12, 0.9); c.fill()

if __name__ == "__main__":
    sc = Scene()
    cv2.imwrite("/tmp/des/A3_nebelwald_tiefe.png", frame(sc, t=0.0))
