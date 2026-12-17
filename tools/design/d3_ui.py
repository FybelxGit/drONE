import sys; import os; sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from common import *
import d_ink
from d_ink import knob, ink_disc, K, KD, P, PD

ACTIVE_PAGE = "GRAIN"
TITLES = ("SOURCE", "TEXTURE")
INFO_RIGHT = "VOICES 4/8   LIMIT \u25cb   CPU 12%"

def draw_ui(c, titles=True, deck=None, preset_draw=None, keyboard_draw=None):
    IK, IKD, IP = d_ink.PAPER_SET
    # logo: drONE set tight, with a mirrored "O" blot mark
    ink_disc(c, 30, 28, 11, 3, IK)
    c.new_path(); c.set_source_rgba(*IP); c.arc(30, 28, 4, 0, 2 * math.pi); c.fill()
    text(c, "drONE", 48, 34, 17, "Inter Display", IK, bold=True)
    for i, k in enumerate(["dice", "lock", "undo", "redo", "AB", "stop", "save"]):
        if k == "AB": text(c, "A/B", 732 + i * 33, 31, 10, "Inter", IK, "center", bold=True)
        else: icon(c, k, 732 + i * 33, 27, 12, IK, 1.2)
    # columns on paper
    for col, (title, ks, x0) in enumerate(((TITLES[0], SOURCE, 40), (TITLES[1], TEXTURE, 752))):
        if titles:
            text(c, title, x0 + 84, 82, 9, "Inter", IK, "center", bold=True, track=3)
            text(c, "i" if col == 0 else "ii", x0 + 84, 96, 10, "Cardo", IKD, "center", slant=True)
        for i, (n, val, v) in enumerate(ks):
            knob(c, x0 + 38 + (i % 2) * 92, 140 + (i // 2) * 104, 17, n, val, v, 40 + col * 10 + i)
    # ONE sits at the bottom of the blot, on paper
    c.new_path(); c.arc(480, 396, 34, 0, 2 * math.pi); c.set_source_rgba(*IP); c.fill()
    knob(c, 480, 396, 22, "ONE", "", .64, 7)
    c.new_path(); c.rectangle(440, 426, 80, 22); c.set_source_rgba(*IP); c.fill()
    text(c, "ONE", 480, 438, 8.5, "Inter", IK, "center", bold=True, track=0.8); text(c, "0.64", 480, 448, 9.5, "Cardo", IKD, "center", slant=True)
    if preset_draw: preset_draw(c)
    else:
        c.new_path(); c.rectangle(392, 14, 176, 38); c.set_source_rgba(*IP); c.fill()
        text(c, PRESET[0], 480, 30, 18, "Cardo", IK, "center", slant=True)
        text(c, "PADS  412 / 1014", 480, 44, 7.5, "Inter", IKD, "center", bold=True, track=1.6)
    # lower half on moss: page index, deck, keyboard in pale paper colour
    # page index: two rows on a torn paper strip, active page inverted
    c.new_path(); c.rectangle(18, 482, 924, 40); c.set_source_rgba(*IP[:3], 0.94); c.fill()
    x = 30
    for i, p in enumerate(PAGES):
        act = p == ACTIVE_PAGE; row = i // 10
        if i == 10: x = 30
        wdt = text_width(c, p, 8.6, "Inter", track=0.8)
        if act:
            c.new_path(); c.rectangle(x - 6, 485 + row * 18, wdt + 12, 15); c.set_source_rgba(*IK); c.fill()
        text(c, p, x, 496 + row * 18, 8.6, "Inter", IP if act else IK, bold=True, track=0.8)
        x += wdt + 24
    if deck: deck(c)
    else:
        text(c, "GRAIN", 26, 552, 16, "Inter Display", P, bold=True)
        text(c, "the cloud of small pieces", 26, 567, 10, "Cardo", PD, slant=True)
        icon(c, "lock", 32, 588, 13, P, 1.2); icon(c, "copy", 54, 589, 13, P, 1.2)
        for i, (n, val, v) in enumerate(DECK):
            knob(c, 236 + i * 100, 580, 18, n, val, v, 60 + i, on_paper=False)
    if keyboard_draw: keyboard_draw(c)
    else:
        # keyboard: paper keys torn out of the moss
        kx, ky, kw, kh = 24, 668, 912, 92
        wh, bl = keyboard_keys(kx, kw)
        for i, (x, w) in enumerate(wh):
            c.new_path(); c.rectangle(x + 0.8, ky, w - 1.6, kh)
            c.set_source_rgba(*(P if i not in (14, 16, 18) else (0.62, 0.74, 0.60, 1))); c.fill()
        for x, w in bl:
            c.new_path(); c.rectangle(x, ky, w, kh * 0.6); c.set_source_rgba(*K); c.fill()
    text(c, "Size \u2014 length of each grain. Short grains shimmer, long grains smear into a cloud.", 26, 791, 9.5, "Cardo", P, slant=True)
    text(c, INFO_RIGHT, 934, 791, 7.5, "Inter", PD, "right", bold=True, track=1)

