import math, random
import numpy as np, cv2
import cairocffi as cairo

import os
S = float(os.environ.get("DRONE_S", "1.5"))   # render scale (plug-in is 960 x 800 logical)
W, H = int(960 * S), int(800 * S)

SOURCE = [("WAVE", "Saw", .62), ("DETUNE", "+11 ct", .38), ("TONE", "2.4 kHz", .55),
          ("ATTACK", "1.8 s", .47), ("HPF", "40 Hz", .12), ("LPF", "12 kHz", .82)]
TEXTURE = [("GRAIN", "180 ms", .58), ("HARMONY", "0.34", .34), ("SHIMMER", "0.41", .41),
           ("SPACE", "62 %", .62), ("RELEASE", "6.5 s", .71), ("OUTPUT", "-3.0 dB", .66)]
PAGES = ["OSC A", "OSC B", "SUB / NOISE", "SAMPLE", "FILTER", "AMP ENV", "FILT ENV", "ARP / VOICE", "GRAIN", "HARMONY",
         "FORMANT", "PITCHMAP", "SPECTRAL", "ECHO", "SPACE", "TAPE", "KEY", "LFO", "MATRIX", "MACROS"]
DECK = [("SIZE", "180 ms", .58), ("DENSITY", "24 /s", .44), ("STRETCH", "x 8", .66), ("POSITION", "0.31", .31),
        ("SCATTER", "0.22", .22), ("SPREAD", "78 %", .78), ("DRIFT", "0.15", .15)]
PRESET = ("Moor Lantern", "Pads")


def noise(h, w, scale, seed, octaves=4):
    rng = np.random.default_rng(seed)
    out = np.zeros((h, w), np.float32); amp = 1.0; tot = 0
    for o in range(octaves):
        sh = max(2, int(h / scale * 2 ** o)); sw = max(2, int(w / scale * 2 ** o))
        n = rng.random((sh, sw)).astype(np.float32)
        out += cv2.resize(n, (w, h), interpolation=cv2.INTER_CUBIC) * amp
        tot += amp; amp *= 0.5
    return out / tot


def surface_from(img_bgr):
    """uint8 BGR -> cairo surface (ARGB32)"""
    h, w = img_bgr.shape[:2]
    a = np.dstack([img_bgr, np.full((h, w), 255, np.uint8)])
    surf = cairo.ImageSurface(cairo.FORMAT_ARGB32, w, h)
    buf = np.ndarray((h, surf.get_stride() // 4, 4), np.uint8, buffer=surf.get_data())
    buf[:, :w] = a
    surf.mark_dirty()
    return surf


def to_bgr(surf):
    surf.flush()
    h, w = surf.get_height(), surf.get_width()
    buf = np.ndarray((h, surf.get_stride() // 4, 4), np.uint8, buffer=surf.get_data())
    return buf[:, :w, :3].copy()


def ctx_on(img_bgr):
    surf = surface_from(img_bgr)
    c = cairo.Context(surf)
    c.scale(S, S)
    return surf, c


def text(c, s, x, y, size, font="Inter", color=(1, 1, 1, 1), align="left", slant=False, bold=False, track=0.0):
    c.select_font_face(font, cairo.FONT_SLANT_ITALIC if slant else cairo.FONT_SLANT_NORMAL,
                       cairo.FONT_WEIGHT_BOLD if bold else cairo.FONT_WEIGHT_NORMAL)
    c.set_font_size(size)
    widths = [c.text_extents(ch)[4] for ch in s]
    tw = sum(widths) + track * max(0, len(s) - 1)
    if align == "center": x -= tw / 2
    elif align == "right": x -= tw
    c.new_path()
    c.set_source_rgba(*color)
    if track == 0:
        c.move_to(x, y); c.show_text(s)
    else:
        for ch, wd in zip(s, widths):
            c.move_to(x, y); c.show_text(ch); x += wd + track
    return tw


def text_width(c, s, size, font="Inter", slant=False, track=0.0):
    c.select_font_face(font, cairo.FONT_SLANT_ITALIC if slant else cairo.FONT_SLANT_NORMAL)
    c.set_font_size(size)
    return sum(c.text_extents(ch)[4] for ch in s) + track * max(0, len(s) - 1)


def sigil_paths(seed, w, h, n=14):
    """symmetric calligraphic curls: point lists in the right half of a w x h box centred at 0,0 (mirrored later).
    Strokes start near the axis, sweep outwards in long arcs and roll up into curls; they steer back inside the box."""
    rng = random.Random(seed)
    paths = []
    for i in range(n):
        pts = []
        x, y = rng.uniform(0.0, 0.06) * w, rng.uniform(-0.42, 0.42) * h
        ang = rng.uniform(-1.2, 1.2) + (math.pi if rng.random() < 0.2 else 0)
        sp = rng.uniform(0.006, 0.012) * max(w, h)
        curl = rng.uniform(0.01, 0.05) * rng.choice([-1, 1])
        steps = rng.randint(60, 160)
        for k in range(steps):
            pts.append((x, y))
            t = k / steps
            ang += curl * (1 + 5 * t ** 3)          # gentle sweep, tightening into a curl at the end
            # steer back towards the box
            if x > 0.47 * w or abs(y) > 0.47 * h or x < 0:
                tx, ty = 0.25 * w, 0.0
                want = math.atan2(ty - y, tx - x)
                d = (want - ang + math.pi) % (2 * math.pi) - math.pi
                ang += d * 0.25
            x += math.cos(ang) * sp; y += math.sin(ang) * sp
        paths.append(pts)
    return paths


def draw_sigil(c, cx, cy, w, h, seed, color, width=0.8, n=14, double=True):
    c.new_path()
    for pts in sigil_paths(seed, w, h, n):
        for sign in (1, -1):
            for off in ((0, 0), (1.1, 0.7)) if double else ((0, 0),):
                c.move_to(cx + sign * (pts[0][0] + off[0]), cy + pts[0][1] + off[1])
                for i in range(1, len(pts) - 2, 2):
                    (x1, y1), (x2, y2) = pts[i], pts[i + 1]
                    c.curve_to(cx + sign * (x1 + off[0]), cy + y1 + off[1], cx + sign * (x1 + off[0]), cy + y1 + off[1],
                               cx + sign * (x2 + off[0]), cy + y2 + off[1])
                c.set_source_rgba(*color); c.set_line_width(width * (1.0 if off == (0, 0) else 0.5)); c.stroke()
    c.new_path()


def keyboard_keys(x, w, n_white=36):
    """white key rects and black key rects in logical coordinates (x, width) for C2..C7"""
    kw = w / n_white
    whites = [(x + i * kw, kw) for i in range(n_white)]
    blacks = []
    pattern = [1, 1, 0, 1, 1, 1, 0]   # black after C D (no E) F G A (no B)
    for i in range(n_white - 1):
        if pattern[i % 7]: blacks.append((x + (i + 1) * kw - kw * 0.32, kw * 0.64))
    return whites, blacks


def _walk(x, y, ang, sp, steps, curl0, curl1, wob=0.0, ph=0.0):
    pts = []
    for k in range(steps):
        t = k / max(1, steps - 1)
        pts.append((x, y))
        ang += curl0 + (curl1 - curl0) * t ** 2.5 + wob * math.sin(ph + k * 0.15)
        x += math.cos(ang) * sp; y += math.sin(ang) * sp
    return pts


def sigil2(seed):
    """moth / antler shaped symmetric sigil (right half, unit-ish coordinates): wings that roll into curls,
    long thin tendrils hanging down, and fine filigree around the axis"""
    rng = random.Random(seed)
    strokes = []   # (points, width factor)
    for k in range(rng.randint(4, 6)):           # wings
        y0 = rng.uniform(-0.15, 0.15)
        strokes.append((_walk(0.01, y0, rng.uniform(-1.3, -0.3), 0.012, rng.randint(70, 120),
                              rng.uniform(0.0, 0.02), rng.uniform(0.15, 0.32), 0.01, rng.random() * 6), 1.0))
    for k in range(rng.randint(3, 5)):           # tendrils hanging down
        strokes.append((_walk(rng.uniform(0.0, 0.12), rng.uniform(0.0, 0.15), math.pi / 2 - rng.uniform(0.05, 0.6), 0.012,
                              rng.randint(25, 55), rng.uniform(-0.01, 0.01), rng.uniform(-0.04, 0.04)), 0.8))
    for k in range(rng.randint(10, 16)):         # filigree near the axis
        strokes.append((_walk(rng.uniform(0.0, 0.1), rng.uniform(-0.25, 0.25), rng.uniform(-math.pi, math.pi), 0.006,
                              rng.randint(20, 45), rng.uniform(-0.05, 0.05), rng.choice([-1, 1]) * rng.uniform(0.25, 0.45)), 0.6))
    xs = [p[0] for s, _ in strokes for p in s]; ys = [p[1] for s, _ in strokes for p in s]
    mx = max(abs(v) for v in xs); ymin, ymax = min(ys), max(ys)
    norm = []
    for s, wf in strokes:
        norm.append(([(p[0] / mx * 0.5, (p[1] - (ymin + ymax) / 2) / (ymax - ymin)) for p in s], wf))
    return norm


def draw_sigil2(c, cx, cy, w, h, seed, color, width=0.8, double=True):
    c.new_path()
    for pts, wf in sigil2(seed):
        for sign in (1, -1):
            for j, off in enumerate(((0, 0), (1.2, 0.8)) if double else ((0, 0),)):
                c.move_to(cx + sign * (pts[0][0] * w + off[0]), cy + pts[0][1] * h + off[1])
                for p in pts[1:]:
                    c.line_to(cx + sign * (p[0] * w + off[0]), cy + p[1] * h + off[1])
                c.set_source_rgba(color[0], color[1], color[2], color[3] * (1 if j == 0 else 0.55))
                c.set_line_width(width * wf * (1 if j == 0 else 0.6)); c.set_line_join(cairo.LINE_JOIN_ROUND); c.stroke()
    c.new_path()


def icon(c, kind, x, y, s, color, width=0.9):
    """small line icons: dice, lock, undo, redo, stop, save, copy"""
    c.new_path(); c.set_source_rgba(*color); c.set_line_width(width)
    if kind == "dice":
        c.rectangle(x - s / 2, y - s / 2, s, s); c.stroke()
        for dx, dy in ((-.25, -.25), (.25, .25), (0, 0), (.25, -.25), (-.25, .25)):
            c.arc(x + dx * s, y + dy * s, s * 0.07, 0, 2 * math.pi); c.fill()
    elif kind == "lock":
        c.rectangle(x - s * .35, y - s * .05, s * .7, s * .5); c.stroke()
        c.arc(x, y - s * .05, s * .22, math.pi, 2 * math.pi); c.stroke()
    elif kind in ("undo", "redo"):
        d = -1 if kind == "undo" else 1
        c.arc_negative(x, y + s * .1, s * .35, -math.pi / 2 - (0 if d > 0 else 0), math.pi * 0.1) if d < 0 else c.arc(x, y + s * .1, s * .35, -math.pi / 2, math.pi * 0.9)
        c.stroke()
        ax = x; ay = y + s * .1 - s * .35
        c.move_to(ax + d * s * .12, ay - s * .14); c.line_to(ax + d * s * .26, ay); c.line_to(ax + d * s * .12, ay + s * .14); c.stroke()
    elif kind == "stop":
        c.rectangle(x - s * .32, y - s * .32, s * .64, s * .64); c.fill()
    elif kind == "save":
        c.move_to(x, y - s * .45); c.line_to(x, y + s * .2); c.stroke()
        c.move_to(x - s * .25, y - s * .05); c.line_to(x, y + s * .2); c.line_to(x + s * .25, y - s * .05); c.stroke()
        c.move_to(x - s * .4, y + s * .42); c.line_to(x + s * .4, y + s * .42); c.stroke()
    elif kind == "copy":
        c.rectangle(x - s * .35, y - s * .35, s * .5, s * .55); c.stroke()
        c.rectangle(x - s * .15, y - s * .15, s * .5, s * .55); c.stroke()
    c.new_path()


def frost(img, shapes, blur=9, tint=(40, 50, 45), amount=0.35):
    """frosted-glass backing: blur + tint the background inside shapes ('c', x, y, r) or ('r', x, y, w, h) (logical)"""
    m = np.zeros(img.shape[:2], np.uint8)
    for sh in shapes:
        if sh[0] == 'c': cv2.circle(m, (int(sh[1] * S), int(sh[2] * S)), int(sh[3] * S), 255, -1, cv2.LINE_AA)
        else: cv2.rectangle(m, (int(sh[1] * S), int(sh[2] * S)), (int((sh[1] + sh[3]) * S), int((sh[2] + sh[4]) * S)), 255, -1)
    mf = cv2.GaussianBlur(m.astype(np.float32) / 255, (0, 0), 1.2)[..., None]
    b = cv2.GaussianBlur(img, (0, 0), blur * S).astype(np.float32)
    b = b * (1 - amount) + np.array(tint, np.float32) * amount
    return np.clip(img * (1 - mf) + b * mf, 0, 255).astype(np.uint8)


def draw_sigil2_dyn(c, cx, cy, w, h, seed, color, width=0.8, open_=1.0, curl=1.0, tendril=1.0, double=True):
    """sigil2 with sound parameters: open_ spreads the wings (level), curl rolls the ends (brightness),
    tendril stretches the hanging threads (release / sustain)"""
    c.new_path()
    for pts, wf in sigil2(seed):
        n = len(pts)
        q = []
        for i, (x, y) in enumerate(pts):
            t = i / max(1, n - 1)
            if wf == 1.0:        # wings: rotate outward/upward around the axis start, roll ends
                ang = (open_ - 1.0) * 0.5 * t
                xr = x * math.cos(ang) + y * math.sin(ang); yr = -x * math.sin(ang) + y * math.cos(ang)
                xr *= 0.75 + 0.25 * open_
                q.append((xr, yr))
            elif wf == 0.8:      # tendrils
                q.append((x, pts[0][1] + (y - pts[0][1]) * tendril))
            else:                # filigree pulses slightly with curl
                q.append((x * (0.9 + 0.1 * curl), y))
        for sign in (1, -1):
            for j, off in enumerate(((0, 0), (1.2, 0.8)) if double else ((0, 0),)):
                c.move_to(cx + sign * (q[0][0] * w + off[0]), cy + q[0][1] * h + off[1])
                for p in q[1:]:
                    c.line_to(cx + sign * (p[0] * w + off[0]), cy + p[1] * h + off[1])
                c.set_source_rgba(color[0], color[1], color[2], color[3] * (1 if j == 0 else 0.55))
                c.set_line_width(width * wf * (1 if j == 0 else 0.6)); c.set_line_join(cairo.LINE_JOIN_ROUND); c.stroke()
    c.new_path()


def glow(img, layer_bgr_alpha, radius=6, strength=0.8):
    """add a soft glow of a white layer (float 0..1 mask) to img"""
    g = cv2.GaussianBlur(layer_bgr_alpha, (0, 0), radius * S)
    return np.clip(img.astype(np.float32) + 255 * strength * g[..., None], 0, 255).astype(np.uint8)
