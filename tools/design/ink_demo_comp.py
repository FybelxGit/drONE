# Puts the frames of tools/ink_demo.cpp together into the drONE Ink demo film (1920 x 1080, 30 fps, with sound):
# the plug-in on paper, the mouse, and what is happening written beside it.
#   python3 ink_demo_comp.py <ink_demo out dir> <out.mp4>
import os, sys, glob, subprocess
import numpy as np, cv2
import cairocffi as cairo

VW, VH, FPS, SCALE = 1920, 1080, 30, 1.3
DAY_BG, NIGHT_BG = (240, 240, 238), (22, 23, 24)

def paper_bg(col, seed):
    rng = np.random.default_rng(seed)
    n = cv2.resize(rng.standard_normal((VH // 4, VW // 4)).astype(np.float32), (VW, VH), interpolation=cv2.INTER_CUBIC)
    yy, xx = np.mgrid[0:VH, 0:VW].astype(np.float32)
    vig = 1 - 0.10 * (((xx / VW - 0.5) * 1.6) ** 2 + ((yy / VH - 0.5) * 1.4) ** 2)
    img = np.array(col, np.float32)[None, None] * vig[..., None] + n[..., None] * 2.5
    return img

def logo(c, x, y, h, ink, paper):
    import math
    c.save()
    cx, cy = x + h / 2, y + h / 2
    for i in range(41):
        a = 2 * math.pi * i / 40
        r = h / 2 * (1 + 0.045 * math.sin(a * 3 + 1.3) + 0.025 * math.sin(a * 7 + 0.4))
        p = (cx + math.sin(a) * r, cy - math.cos(a) * r)
        c.move_to(*p) if i == 0 else c.line_to(*p)
    c.close_path()
    c.new_sub_path(); c.arc(cx - h * 0.06, cy - h * 0.07, h * 0.15, 0, 2 * math.pi)   # the eye: a hole
    c.set_fill_rule(cairo.FILL_RULE_EVEN_ODD); c.set_source_rgb(*ink); c.fill(); c.set_fill_rule(cairo.FILL_RULE_WINDING)
    c.select_font_face("Inter", cairo.FONT_SLANT_NORMAL, cairo.FONT_WEIGHT_BOLD); c.set_font_size(h * 0.95)
    c.move_to(x + h * 1.28, y + h * 0.86); c.set_source_rgb(*ink); c.show_text("drONE")
    c.restore()

def wrap(c, text, width):
    words, lines, cur = text.split(), [], ""
    for w in words:
        t = (cur + " " + w).strip()
        if c.text_extents(t)[4] > width and cur: lines.append(cur); cur = w
        else: cur = t
    if cur: lines.append(cur)
    return lines

def overlay(c, night_k, cap, sub, prev, k_cap, mouse, pressed, press_age):
    """draws logo, captions and mouse straight onto the frame"""
    ink = tuple(np.array((0.08, 0.08, 0.08)) * (1 - night_k) + np.array((0.92, 0.92, 0.90)) * night_k)
    paper = tuple(np.array(DAY_BG) / 255 * (1 - night_k) + np.array(NIGHT_BG) / 255 * night_k)
    x0 = 1352
    logo(c, x0, 84, 46, ink, paper)
    c.select_font_face("Inter", cairo.FONT_SLANT_NORMAL, cairo.FONT_WEIGHT_NORMAL); c.set_font_size(17)
    c.set_source_rgba(*ink, 0.7); c.move_to(x0 + 2, 170); c.show_text("I N K   S E R I E S")
    def block(cap_, sub_, alpha, dy):
        c.select_font_face("Inter", cairo.FONT_SLANT_NORMAL, cairo.FONT_WEIGHT_BOLD); c.set_font_size(44)
        y = 470 + dy
        for ln in wrap(c, cap_, 500):
            c.set_source_rgba(*ink, alpha); c.move_to(x0, y); c.show_text(ln); y += 54
        c.select_font_face("Inter", cairo.FONT_SLANT_NORMAL, cairo.FONT_WEIGHT_NORMAL); c.set_font_size(26)
        y += 14
        for ln in wrap(c, sub_, 500):
            c.set_source_rgba(*ink, alpha * 0.72); c.move_to(x0, y); c.show_text(ln); y += 36
    if prev and k_cap < 1: block(prev[0], prev[1], 1 - k_cap, -12 * k_cap)
    block(cap, sub, k_cap, 12 * (1 - k_cap))
    mx, my = mouse
    if pressed or press_age < 0.4:
        k = min(1, press_age / 0.4)
        c.new_path(); c.arc(mx, my, 10 + 30 * k, 0, 6.2832); c.set_source_rgba(0.75, 0.22, 0.17, 0.5 * (1 - k) + (0.25 if pressed else 0))
        c.set_line_width(2.5); c.stroke()
    c.new_path(); c.move_to(mx, my); c.line_to(mx, my + 26); c.line_to(mx + 7, my + 20); c.line_to(mx + 12, my + 31); c.line_to(mx + 16, my + 29)
    c.line_to(mx + 11, my + 18); c.line_to(mx + 19, my + 18); c.close_path()
    c.set_source_rgb(1, 1, 1); c.fill_preserve(); c.set_source_rgb(0.05, 0.05, 0.05); c.set_line_width(1.6); c.stroke()

def wrap(c, text, width):
    words, lines, cur = text.split(), [], ""
    for w in words:
        t = (cur + " " + w).strip()
        if c.text_extents(t)[4] > width and cur: lines.append(cur); cur = w
        else: cur = t
    if cur: lines.append(cur)
    return lines

def backdrop(bg, w, h, strength):
    """paper with the plug-in's drop shadow, drawn once per skin and size"""
    x, y = 44, (VH - h) // 2
    sh = np.zeros((VH // 4, VW // 4), np.float32); sh[(y + 10) // 4:(y + h + 10) // 4, (x + 6) // 4:(x + w + 6) // 4] = 1
    sh = cv2.resize(cv2.GaussianBlur(sh, (0, 0), 6), (VW, VH))
    out = np.clip(bg * (1 - strength * sh)[..., None], 0, 255).astype(np.uint8)
    return cv2.cvtColor(out, cv2.COLOR_BGR2BGRA)

def main(src, out, stills=None):
    frames = sorted(glob.glob(os.path.join(src, "frames", "*.jpg")))
    day, night = paper_bg(DAY_BG, 1), paper_bg(NIGHT_BG, 2)
    cache = {}
    ff = None
    if not stills:
        ff = subprocess.Popen(["ffmpeg", "-y", "-loglevel", "error", "-f", "rawvideo", "-pix_fmt", "bgra", "-s", f"{VW}x{VH}", "-r", str(FPS), "-i", "-",
                               "-i", os.path.join(src, "master.wav"), "-c:v", "libx264", "-preset", "veryfast", "-crf", "18", "-pix_fmt", "yuv420p",
                               "-c:a", "aac", "-b:a", "256k", "-shortest", "-movflags", "+faststart", out + ".part.mp4"], stdin=subprocess.PIPE)
    cap_now, prev, cap_t = None, None, 0.0
    press_t, was_pressed, night_k = -10.0, False, 0.0
    for i, f in enumerate(frames):
        t = i / FPS
        meta = open(f[:-4] + ".txt").read().split("|")
        head, cap, sub = meta[0].split(), meta[1], meta[2].strip()
        mx, my, pressed = float(head[1]), float(head[2]), head[3] == "1"
        if (cap, sub) != cap_now: prev, cap_now, cap_t = cap_now, (cap, sub), t
        k_cap = min(1.0, (t - cap_t) / 0.35)
        if pressed and not was_pressed: press_t = t
        was_pressed = pressed
        img = cv2.imread(f)
        night_k += ((1.0 if img[:img.shape[0] // 3].mean() < 110 else 0.0) - night_k) * 0.15
        if stills and i not in stills: continue
        h, w = img.shape[:2]
        if (w, h) not in cache: cache[(w, h)] = (backdrop(day, w, h, 0.35), backdrop(night, w, h, 0.65))
        d, n = cache[(w, h)]
        canvas = cv2.addWeighted(d, 1 - night_k, n, night_k, 0) if 0.002 < night_k < 0.998 else (n if night_k >= 0.998 else d).copy()
        x, y = 44, (VH - h) // 2
        canvas[y:y + h, x:x + w, :3] = img
        surf = cairo.ImageSurface.create_for_data(memoryview(canvas.reshape(-1)), cairo.FORMAT_RGB24, VW, VH)
        overlay(cairo.Context(surf), night_k, cap, sub, prev, k_cap, (x + mx * SCALE, y + my * SCALE), pressed, t - press_t)
        surf.flush()
        if stills: cv2.imwrite(f"{out}_{i:05d}.jpg", canvas[..., :3], [cv2.IMWRITE_JPEG_QUALITY, 90]); continue
        ff.stdin.write(canvas.tobytes())
        if i % 150 == 0: print("frame", i, flush=True)
    if ff:
        ff.stdin.close(); ff.wait()
        if ff.returncode == 0: os.replace(out + ".part.mp4", out)
        print("wrote", out)

if __name__ == "__main__":
    st = [int(v) for v in sys.argv[3].split(",")] if len(sys.argv) > 3 else None
    main(sys.argv[1], sys.argv[2], st)
