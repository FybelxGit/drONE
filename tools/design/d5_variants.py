# Variations on D3 (Abdruck): ways to separate the sections while keeping them one piece.
import sys; import os; sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from common import *
import d3_deep
from d3_ui import draw_ui
from d_ink import knob, ink_disc, K, KD, P, PD

INK = np.array([18, 20, 18], np.float32); PAPER = np.array([244, 245, 243], np.float32)

def amask(draw):
    surf = cairo.ImageSurface(cairo.FORMAT_A8, W, H); c = cairo.Context(surf); c.scale(S, S)
    draw(c); surf.flush()
    return np.ndarray((H, surf.get_stride()), np.uint8, buffer=surf.get_data())[:, :W].astype(np.float32) / 255

def brush_line(c, pts, w0, seed, dry=0.0):
    """ink brush: width swells and tapers, slight wobble; dry=0..1 leaves gaps"""
    r = random.Random(seed); n = len(pts)
    for i in range(n - 1):
        t = i / (n - 1); w = w0 * (0.35 + 0.9 * math.sin(math.pi * min(1, t * 1.05)) ** 0.6) * r.uniform(0.85, 1.15)
        if dry and r.random() < dry * (0.3 + t): continue
        c.set_line_width(w); c.set_line_cap(cairo.LINE_CAP_ROUND)
        c.move_to(*pts[i]); c.line_to(*pts[i + 1]); c.stroke()

def wobble_seg(ax, ay, bx, by, seed, amp=1.6, n=40, over=8):
    r = random.Random(seed); L = math.hypot(bx - ax, by - ay); ux, uy = (bx - ax) / L, (by - ay) / L
    ax -= ux * over * r.uniform(0.3, 1); ay -= uy * over * r.uniform(0.3, 1); bx += ux * over * r.uniform(0.3, 1); by += uy * over * r.uniform(0.3, 1)
    ph = r.uniform(0, 6)
    return [(ax + (bx - ax) * i / n - uy * amp * math.sin(ph + i * 0.35), ay + (by - ay) * i / n + ux * amp * math.sin(ph + i * 0.35)) for i in range(n + 1)]

def brush_frame(c, x, y, w, h, seed, width=3.4, dry=0.02):
    for k, (ax, ay, bx, by) in enumerate(((x, y, x + w, y), (x + w, y, x + w, y + h), (x + w, y + h, x, y + h), (x, y + h, x, y))):
        brush_line(c, wobble_seg(ax, ay, bx, by, seed * 10 + k), width, seed * 10 + k, dry)

def paint(base, m, col, a=1.0):
    return base * (1 - (m * a)[..., None]) + np.asarray(col, np.float32) * (m * a)[..., None]

def mossmask(base):
    return np.clip((base[..., 1] - base[..., 2] - 6) / 10, 0, 1)

# ---------------------------------------------------------------- 1  ink brush frames + veins from the blot
def v_tusche(base):
    m = amask(lambda c: (brush_frame(c, 28, 64, 192, 396, 1), brush_frame(c, 740, 64, 192, 396, 2)))
    def veins(c):
        r = random.Random(5)
        for side in (1, -1):
            for k, (y0, y1) in enumerate(((210, 170), (330, 360))):   # ink runs from the blot into the frames
                x0 = 480 + side * 150; x1 = 480 + side * 262
                pts = [(x0 + (x1 - x0) * t, y0 + (y1 - y0) * (3 * t * t - 2 * t ** 3) + 3 * math.sin(t * 7 + k)) for t in np.linspace(0, 1, 50)]
                brush_line(c, pts, 2.2, 50 + k + (side > 0) * 10, 0.0)
        pts = [(480 + 3 * math.sin(t * 8), 430 + t * 40) for t in np.linspace(0, 1, 20)]
        brush_line(c, pts, 2.0, 77)
    m = np.maximum(m, amask(veins))
    paper = 1 - mossmask(base)
    base = paint(base, m * paper, INK)
    # on the moss: the deck framed by paper-white brush strokes
    mw = amask(lambda c: brush_frame(c, 18, 532, 924, 126, 3, 3.6, 0.1))
    return paint(base, mw * mossmask(base), PAPER, 0.95)

# ---------------------------------------------------------------- 2  blind embossing: sections pressed into the same paper
def v_praegung(base):
    rects = [(30, 66, 188, 392), (742, 66, 188, 392)]
    m = amask(lambda c: [(rr(c, *r, 10), c.fill()) for r in rects])
    mb = cv2.GaussianBlur(m, (0, 0), 2.2 * S)
    gx = cv2.Sobel(mb, cv2.CV_32F, 1, 0, ksize=5); gy = cv2.Sobel(mb, cv2.CV_32F, 0, 1, ksize=5)
    relief = np.clip(gx + gy, -3, 3)            # pressed in: lit on the lower-right inner wall, shade upper-left
    paper = 1 - mossmask(base)
    base = base + (14 * relief * paper)[..., None]
    base = base * (1 - (0.035 * m * paper))[..., None]
    # on the moss: the deck is a slightly sunken, darker bed with a fine paper-white rim
    md = amask(lambda c: (rr(c, 18, 532, 924, 126, 12), c.fill()))
    mo = mossmask(base)
    base = base * (1 - 0.32 * md * mo)[..., None]
    rim = amask(lambda c: (rr(c, 18, 532, 924, 126, 12), c.set_line_width(1.2), c.stroke()))
    return paint(base, rim * mo, PAPER, 0.85)

def rr(c, x, y, w, h, r):
    c.new_path(); c.arc(x + w - r, y + r, r, -math.pi / 2, 0); c.arc(x + w - r, y + h - r, r, 0, math.pi / 2)
    c.arc(x + r, y + h - r, r, math.pi / 2, math.pi); c.arc(x + r, y + r, r, math.pi, 3 * math.pi / 2); c.close_path()

# ---------------------------------------------------------------- 3  ink washes: diluted ink pools behind the sections
def wash_mask(x, y, w, h, seed, grow=14):
    m = amask(lambda c: (rr(c, x, y, w, h, 18), c.fill()))
    n = noise(H, W, 40, seed, 4)
    d = cv2.GaussianBlur(m, (0, 0), grow * S)
    return np.clip((d + (n - 0.5) * 0.45 - 0.42) * 12, 0, 1)

def v_lavur(base):
    paper = 1 - mossmask(base)
    for i, (x, sd) in enumerate(((30, 3), (742, 4))):
        w = wash_mask(x, 70, 188, 384, sd)
        edge = np.clip(w - cv2.erode(w, np.ones((int(4 * S), int(4 * S)), np.uint8)), 0, 1)
        a = (0.10 + 0.10 * noise(H, W, 30, sd + 9, 3)) * w + 0.16 * cv2.GaussianBlur(edge, (0, 0), 1.2 * S)
        base = paint(base, a * paper, np.array([60, 58, 54], np.float32))
    # the washes run into the blot: two soft channels
    ch = amask(lambda c: [(c.set_line_width(26), c.move_to(216, 300), c.curve_to(250, 290, 280, 320, 330, 300), c.stroke()),
                          (c.set_line_width(26), c.move_to(744, 300), c.curve_to(710, 290, 680, 320, 630, 300), c.stroke())])
    ch = cv2.GaussianBlur(ch, (0, 0), 8 * S) * 0.16
    base = paint(base, ch * paper, np.array([60, 58, 54], np.float32))
    # on the moss: ink spilled behind the deck makes it a dark pool
    mo = mossmask(base)
    w = wash_mask(18, 534, 924, 124, 7, grow=10)
    return paint(base, w * mo, np.array([14, 18, 15], np.float32), 0.72)

# ---------------------------------------------------------------- 4  stamps and the mirror axis
def v_stempel_pre(base):
    def axis(c):
        pts = [(480 + 0.8 * math.sin(t * 20), 58 + t * 330) for t in np.linspace(0, 1, 60)]
        c.set_line_width(1.0); c.move_to(*pts[0]); [c.line_to(*p) for p in pts[1:]]; c.stroke()
        for y in (120, 200, 280):        # small mirror ticks along the axis
            c.move_to(474, y); c.line_to(486, y); c.stroke()
        for x0 in (40, 752):            # brackets that hold the knob pairs
            for r in range(3):
                y = 120 + r * 104
                c.set_line_width(0.9); c.move_to(x0 + 6, y); c.line_to(x0, y); c.line_to(x0, y + 88); c.line_to(x0 + 6, y + 88); c.stroke()
                c.move_to(x0 + 162, y); c.line_to(x0 + 168, y); c.line_to(x0 + 168, y + 88); c.line_to(x0 + 162, y + 88); c.stroke()
    m = amask(axis); paper = 1 - mossmask(base)
    return paint(base, m * paper, INK, 0.85)

def stamp(c, x, y, w, h, label, num, seed, inv=False):
    r = random.Random(seed)
    fg, bg = (K, P) if not inv else (P, K)
    c.new_path()
    pts = [(x, y), (x + w, y), (x + w, y + h), (x, y + h)]
    c.move_to(*[p + r.uniform(-0.8, 0.8) for p in pts[0]])
    for p in pts[1:]: c.line_to(p[0] + r.uniform(-0.8, 0.8), p[1] + r.uniform(-0.8, 0.8))
    c.close_path(); c.set_source_rgba(*fg); c.fill()
    for k in range(40):   # worn stamp: small speckles of paper showing through
        c.new_path(); c.arc(x + r.uniform(2, w - 2), y + r.uniform(2, h - 2), r.uniform(0.3, 0.9), 0, 2 * math.pi); c.set_source_rgba(*bg[:3], 0.55); c.fill()
    text(c, label, x + w / 2 + 6, y + h / 2 + 3.5, 9, "Inter", bg, "center", bold=True, track=2.5)
    text(c, num, x + 9, y + h / 2 + 4, 10, "Cardo", bg, "center", slant=True)

def v_stempel_ui(c):
    draw_ui(c, titles=False)
    stamp(c, 64, 72, 120, 20, "SOURCE", "i", 1); stamp(c, 776, 72, 120, 20, "TEXTURE", "ii", 2)
    stamp(c, 420, 452, 120, 18, "", "", 3, inv=False) if False else None

def v_stempel_post(c):
    # stamp on the moss for the deck page (inverted: paper-white stamp)
    stamp(c, 26, 534, 104, 20, "GRAIN", "iii", 4, inv=True)

def deck_stamped(c):
    text(c, "the cloud of small pieces", 26, 576, 10, "Cardo", PD, slant=True)
    icon(c, "lock", 32, 596, 13, P, 1.2); icon(c, "copy", 54, 597, 13, P, 1.2)
    for i, (n, val, v) in enumerate(DECK):
        knob(c, 236 + i * 100, 580, 18, n, val, v, 60 + i, on_paper=False)

VARIANTS = {
    "1_Tuschrahmen": dict(pre=v_tusche),
    "2_Praegung": dict(pre=v_praegung),
    "3_Lavur": dict(pre=v_lavur),
    "4_Stempel_Achse": dict(pre=v_stempel_pre, ui=lambda c: draw_ui(c, titles=False, deck=deck_stamped),
                            post=lambda c: (stamp(c, 64, 72, 120, 20, "SOURCE", "i", 1), stamp(c, 776, 72, 120, 20, "TEXTURE", "ii", 2), v_stempel_post(c))),
}

if __name__ == "__main__":
    names = sys.argv[1:] or list(VARIANTS)
    for n in names:
        cv2.imwrite(f"/tmp/des/D5_{n}.png", d3_deep.render(**VARIANTS[n]))
        print("ok", n)
