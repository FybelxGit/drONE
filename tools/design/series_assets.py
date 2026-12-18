# Bakes the static background layers of the Ink and Mythic series for the plug-in (Source/series/assets).
# Run with DRONE_S=2 (render scale): python3 series_assets.py out_dir [ink inklite myth mythlite]
# Geometry here matches the editor layout in Source/shared/DroneEditor.cpp (geo::get) and LiteEditor.cpp.
import os, sys; sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from common import *
import d3_deep, d_ink
from d5_variants import amask, brush_frame, wash_mask, paint, mossmask, rr, INK, PAPER
import a3_deep as A

OUT = sys.argv[1] if len(sys.argv) > 1 else "/tmp/series_assets"
os.makedirs(OUT, exist_ok=True)

TEAR = 404
SYN = dict(colL=(34, 58, 270, 336), colR=(656, 58, 270, 336), H=798, titles=("SOURCE", "TEXTURE"),
           knobs=[(x, y) for x in (86, 170, 254, 706, 790, 874) for y in (134, 254)], one=(480, 341))
FXG = dict(colL=(364, 58, 562, 336), colR=None, H=670, titles=("PROCESS", None),
           knobs=[(x, y) for x in (411, 505, 599, 692, 786, 880) for y in (134, 254)], one=(188, 341))
DECK = (24, 414, 912, 230)
KEYBED = (20, 652, 920, 124)
# Ink series (since 1.2): two framed columns of 2 x 3 knobs, larger print, shorter deck under a white tab strip
INK_TEAR = 446
INK_SYN = dict(colL=(26, 52, 200, 372), colR=(734, 52, 200, 372), H=798, titles=("SOURCE", "TEXTURE"), deck=(26, 510, 908, 146), keybed=(20, 664, 920, 110))
INK_SYN["tear"] = INK_TEAR
INK_FX = dict(INK_SYN, H=682, titles=("PROCESS", "TEXTURE"), keybed=None)
INK_DARK = (22, 24, 25); INK_LIGHT = (232, 230, 226)
LITE_O = (220, 100)

def save_jpg(img, name, h=None, q=88):
    if h: img = img[:int(round(h * S))]
    cv2.imwrite(os.path.join(OUT, name), img, [cv2.IMWRITE_JPEG_QUALITY, q])
    print(name, img.shape, os.path.getsize(os.path.join(OUT, name)) // 1024, "kB")

def cols(G): return [r for r in (G["colL"], G["colR"]) if r]

# ---------------------------------------------------------------- Ink (day / night)
def ink_pre_for(G, keys, with_beds=True, frames=True):
    beds = ([G.get("deck", DECK)] + ([G.get("keybed") or KEYBED] if keys else [])) if with_beds else []
    def pre(base):
        paper = 1 - mossmask(base)
        for (x, y, w, h), sd in zip(cols(G), (3, 4)):
            wm = wash_mask(x + 2, y + 4, w - 4, h - 8, sd)
            edge = np.clip(wm - cv2.erode(wm, np.ones((int(4 * S), int(4 * S)), np.uint8)), 0, 1)
            a = (0.07 + 0.06 * noise(H, W, 30 * S, sd + 9, 3)) * wm + 0.14 * cv2.GaussianBlur(edge, (0, 0), 1.2 * S)
            base = paint(base, a * paper, np.array([60, 58, 54], np.float32))
        if frames:                                                    # since 1.2 the plug-ins draw the frames themselves (they move)
            base = paint(base, amask(lambda c: [brush_frame(c, *r, k + 1) for k, r in enumerate(cols(G))]) * paper, INK)
        mo = mossmask(base)
        for rect in beds:                                            # sunken beds in the moss, fine light rim
            md = amask(lambda c: (rr(c, *rect, 12), c.fill()))
            base = base * (1 - 0.22 * md * mo)[..., None]
            inner = cv2.GaussianBlur(amask(lambda c: (rr(c, *rect, 12), c.set_line_width(10), c.stroke())), (0, 0), 4 * S) * md
            base = base * (1 - 0.35 * inner * mo)[..., None]
            rim = amask(lambda c: (rr(c, *rect, 12), c.set_line_width(1.2), c.stroke()))
            base = paint(base, rim * mo, PAPER, 0.85)
        return base
    return pre

def ink_ui_for(G, night):
    K = (0.92, 0.92, 0.90, 1) if night else (0.07, 0.08, 0.07, 1)
    def ui(c):
        for (x, y, w, h), t in zip(cols(G), G["titles"]):
            text(c, t, x + w / 2, y + 20, 9, "Inter", K, "center", bold=True, track=3)
    return ui

def ink_bg(G, night, keys):
    d_ink.PAPER_SET[:] = [(0.92, 0.92, 0.90, 1), (0.92, 0.92, 0.90, 0.62), (0.10, 0.10, 0.10, 1)] if night else [d_ink.K, d_ink.KD, d_ink.P]
    dk = (INK_DARK, INK_LIGHT) if night else None
    shapes = [('r',) + G.get("deck", DECK)] + ([('r',) + (G.get("keybed") or KEYBED)] if keys else [])
    return d3_deep.render(dark=dk, seed=12, level=-20, bottom=False, moss_up=(468 - G.get("tear", TEAR)) / 40.0, pre=ink_pre_for(G, keys), ferns=False, ghost=False, fluff=False, edge_line=False,
                          ui=ink_ui_for(G, night), shapes=shapes)

def glitch_lower(img, night, keep_clear, panels, shadows=()):
    """Ink (since 1.2): the moss under the torn paper becomes glitched grass on white (black at night) paper.
    panels: logical rects laid over the field as quiet paper panels (the page deck)."""
    import glitch_grass
    mm = mossmask(img.astype(np.float32))
    rows = np.arange(H, dtype=np.float32)[:, None]
    # the torn edge, column by column: first moss row below the panel
    start = int(380 * S)
    mo = (mm[start:] > 0.5)
    first = np.where(mo.any(axis=0), mo.argmax(axis=0) + start, H).astype(np.float32)
    first = cv2.GaussianBlur(first[None, :], (0, 0), 1.0)[0] - 4 * S       # include the dark fringe of the moss
    region = np.clip(rows - first[None, :] + 0.5, 0, 1)
    # the dark hairs of the moss that reach above the edge go too
    lum = img.astype(np.float32).mean(axis=2)
    band = ((rows > first[None, :] - 14 * S) & (rows <= first[None, :])).astype(np.float32)
    hair = np.clip((150 - lum) / 30, 0, 1) if not night else np.clip((lum - 70) / 30, 0, 1)
    region = np.maximum(region, cv2.GaussianBlur(band * hair, (0, 0), 0.8))
    fld = glitch_grass.field(top=float(first.min() / S) - 4, night=night, keep_clear=keep_clear)
    out = img.astype(np.float32) * (1 - region[..., None]) + fld * region[..., None]
    # the torn paper lies on the field: a soft shadow under its edge, a light paper lip
    below = np.clip(rows - first[None, :], 0, None)
    out *= (1 - (0.22 if not night else 0.5) * np.exp(-below / (5 * S)) * region)[..., None]
    lip = np.clip(1 - np.abs(rows - first[None, :] + 1.5) / (1.5 * S), 0, 1)
    out += (np.float32(236 if not night else 60) - out) * (0.6 * lip)[..., None]
    ground = np.float32(22 if night else 246)
    for (x, y, w, h) in panels:                                       # quiet paper panels for the controls
        sh = amask(lambda c: (rr(c, x, y + 4, w, h, 10), c.fill()))
        sh = cv2.GaussianBlur(sh, (0, 0), 7 * S)
        out *= (1 - (0.18 if not night else 0.5) * sh)[..., None]
        m = amask(lambda c: (rr(c, x, y, w, h, 10), c.fill()))
        out = out * (1 - 0.72 * m[..., None]) + ground * 0.72 * m[..., None]
        rim = amask(lambda c: (rr(c, x, y, w, h, 10), c.set_line_width(0.8), c.stroke()))
        out += (np.float32(200 if night else 40) - out) * (0.25 * rim)[..., None]
    for (x, y, w, h) in shadows:                                      # contact shadow under the keys
        sh = amask(lambda c: (c.rectangle(x, y + h - 6, w, 10), c.fill()))
        out *= (1 - 0.35 * cv2.GaussianBlur(sh, (0, 0), 4 * S))[..., None]
    return np.clip(out, 0, 255).astype(np.uint8)

def ink_glitch_bg(G, night, keys):
    d_ink.PAPER_SET[:] = [(0.92, 0.92, 0.90, 1), (0.92, 0.92, 0.90, 0.62), (0.10, 0.10, 0.10, 1)] if night else [d_ink.K, d_ink.KD, d_ink.P]
    dk = (INK_DARK, INK_LIGHT) if night else None
    img = d3_deep.render(dark=dk, seed=12, level=-20, bottom=False, moss_up=(468 - G.get("tear", TEAR)) / 40.0, pre=ink_pre_for(G, keys, False, frames=False), ferns=False,
                         ghost=False, fluff=False, edge_line=False, ui=ink_ui_for(G, night), shapes=[])
    deck = G.get("deck", DECK)
    kb = G.get("keybed") or KEYBED
    clear = [deck] + ([kb] if keys else [])
    return glitch_lower(img, night, clear, [deck], [(112, 668, 826, 102)] if keys else [])

def ink_lite_bg(night):
    dk = (INK_DARK, INK_LIGHT) if night else None
    d_ink.PAPER_SET[:] = [(0.92, 0.92, 0.90, 1), (0.92, 0.92, 0.90, 0.62), (0.10, 0.10, 0.10, 1)] if night else [d_ink.K, d_ink.KD, d_ink.P]
    img = d3_deep.render(dark=dk, seed=12, level=-20, bottom=False, moss_up=(468 - 484) / 40.0, pre=None, ferns=False, ghost=False, fluff=False, edge_line=False, ui=lambda c: None,
                         shapes=[])
    img = glitch_lower(img, night, [], [])
    x0, y0 = LITE_O
    return img[int(y0 * S):int((y0 + 400) * S), int(x0 * S):int((x0 + 520) * S)].copy()

# ---------------------------------------------------------------- Mythic
def myth_shapes(G, keys):
    sh = [('r', 0, 0, 960, 40), ('r',) + DECK, ('r', 0, G["H"] - 22, 960, 22), ('c', G["one"][0], G["one"][1], 40)]
    sh += [('c', x, y, 33) for x, y in G["knobs"]]
    if keys: sh += [('r',) + KEYBED]
    return sh

def finish_myth(sc, img, shapes, titles):
    sh = cv2.GaussianBlur(A.shape_mask(shapes, 3, 7), (0, 0), 6 * S)
    img = img * (1 - 0.30 * sh[..., None])
    img = frost(np.clip(img, 0, 255).astype(np.uint8), shapes, blur=7, tint=(52, 62, 56), amount=0.40)
    surf, c = ctx_on(img)
    c.set_line_width(0.9)
    for s in shapes:                                         # light catches the glass rims
        c.new_path(); c.set_source_rgba(1, 1, 1, 0.40)
        if s[0] == 'c': c.arc(s[1], s[2], s[3] - 0.5, math.pi * 0.95, math.pi * 1.75)
        else: c.move_to(s[1], s[2] + s[4]); c.line_to(s[1], s[2]); c.line_to(s[1] + s[3], s[2])
        c.stroke()
    for (x, y, t) in titles: text(c, t, x, y, 15, "Cardo", (1, 1, 1, 0.95), "center", slant=True)
    out = to_bgr(surf).astype(np.float32)
    v = 1 - 0.22 * (((sc.xx - 0.5) * 2) ** 2 * 0.6 + ((sc.yy - 0.45) * 2) ** 2 * 0.5)
    return np.clip(out * v[..., None], 0, 255).astype(np.uint8)

def myth_bg(G, keys):
    sc = A.Scene()
    img = sc.background(0.0, fog_amt=0.1)
    yy = sc.yy; xx = sc.xx
    # ferns and lichen at the far corners only (behind nothing that is operated)
    fern = np.clip(cv2.GaussianBlur(sc.fern, (0, 0), 3.5 * S) * 1.3, 0, 0.9)
    corner = np.clip((np.abs(xx - 0.5) - 0.47) * 40, 0, 1) * (yy > 0.45)
    img = img * (1 - (fern * corner)[..., None]) + np.array([26, 36, 22], np.float32) * (fern * corner)[..., None]
    pocket = np.exp(-(((xx - (0.5 if G["colR"] else 0.196)) / 0.22) ** 2 + ((yy - 0.24) / 0.22) ** 2))
    img = img * (1 - 0.28 * pocket[..., None])
    titles = [(r[0] + r[2] / 2, 78, t.title()) for r, t in zip(cols(G), G["titles"])]
    return finish_myth(sc, img, myth_shapes(G, keys), titles)

def myth_lite_bg():
    sc = A.Scene()
    img = sc.background(0.0, fog_amt=0.1)
    pocket = np.exp(-(((sc.xx - 0.5) / 0.20) ** 2 + ((sc.yy - 0.30) / 0.20) ** 2))
    img = img * (1 - 0.30 * pocket[..., None])
    x0, y0 = LITE_O
    shapes = [('c', x0 + 260, y0 + 232, 84), ('r', x0 + 66, y0 + 93, 388, 26)]
    img = finish_myth(sc, img, shapes, [])
    return img[int(y0 * S):int((y0 + 400) * S), int(x0 * S):int((x0 + 520) * S)].copy()

if __name__ == "__main__":
    what = sys.argv[2:] or ["ink", "inklite", "myth", "mythlite"]
    if "ink" in what:
        for night in (False, True):
            tag = 'night' if night else 'day'
            save_jpg(ink_glitch_bg(INK_SYN, night, True), f"ink_synth_{tag}.jpg")
            save_jpg(ink_glitch_bg(INK_FX, night, False), f"ink_fx_{tag}.jpg", h=682)
    if "inklite" in what:
        for night in (False, True): save_jpg(ink_lite_bg(night), f"ink_lite_{'night' if night else 'day'}.jpg")
    if "myth" in what:
        save_jpg(myth_bg(SYN, True), "myth_synth.jpg")
        save_jpg(myth_bg(FXG, False), "myth_fx.jpg", h=670)
    if "mythlite" in what:
        save_jpg(myth_lite_bg(), "myth_lite.jpg")
