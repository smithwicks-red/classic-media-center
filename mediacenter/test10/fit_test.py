#!/usr/bin/env python3
"""(F11, F12) layout fit + minimum type size for the 1.0 scenes: Compact 640x460 (12 pt body) and Large 760x540 (14 pt body), plus the dialogs.
usage: fit_test.py RAWDIR   (the .runs files written by mc_skin_render)
 1. every text run of every 1.0 scene is >= 12 pt Compact / >= 14 pt Large (OS 9 smooths TrueType from 12 pt);
 2. no run that must not truncate is wider than its box (measured with the bundled
    TTFs: MC Garamond Text 12 for the UI roles, MC Garamond for title/heading,
    DejaVu Sans Mono x0.86 as the Monaco 12 stand-in is NOT checked: the LCD truncates
    by design). Runs that truncate on purpose: row titles, field, headings, details
    title, description line 2 (ends in an ellipsis), the LCD, the search hint.
 3. the widest fixed strings (marks, durations, buttons, column heads, meta lines) fit
    with 3 % slack."""
import os, sys
from PIL import ImageFont
HERE = os.path.dirname(os.path.abspath(__file__))
FD = os.path.join(HERE, "..", "..", "font")
TX = os.path.join(FD, "MCGaramondText-Regular.ttf"); CD = os.path.join(FD, "MCGaramond-Regular.ttf")
_c = {}
def fnt(path, px):
    if (path, px) not in _c: _c[(path, px)] = ImageFont.truetype(path, px)
    return _c[(path, px)]
rawdir = sys.argv[1]
fails = 0; checks = 0; nruns = 0
def fail(m):
    global fails; fails += 1; print("FAIL", m)
for n in sorted(os.listdir(rawdir)):
    if not n.endswith(".runs"): continue
    dimf = os.path.join(rawdir, n[:-5] + ".dim")
    dim = tuple(int(v) for v in open(dimf).read().split()) if os.path.exists(dimf) else (640, 460)
    if dim == (480, 360): continue                       # the 0.6 scenes
    large = "_L_" in n; minpt = 14 if large else 12; mono_w = 8 if large else 7
    dialog = n[:2] in ("40", "41", "42", "43", "50", "51", "52", "53") and "_" in n[2:4]
    body_text = dialog and ("help" in n or "credits" in n)
    nlines = 0
    for line in open(os.path.join(rawdir, n)):
        p = line.rstrip("\n").split("\t")
        role, size, align, trunc, _, _, _, emb, l, t, r, b, base = [int(v) for v in p[:13]]
        text = bytes.fromhex(p[13]).decode("mac_roman")
        nruns += 1; checks += 1
        if size < minpt: fail("%s: %r is %d pt (< %d)" % (n, text, size, minpt))
        if role == 11:   # (F11b) Monaco 12 = 7 px/char: the run text must keep its tail (< 127 chars, no buffer cut)
            # and, once middle/end truncated to the box, fit it
            if len(text) >= 127: fail("%s: LCD run %r hit the 127-char run buffer" % (n, text[:20]))
            keep = max(0, (r - l) // mono_w)
            if len(text) > keep and trunc != 1 and t < 374 and t > 340 and l >= 500: fail("%s: rate %r too wide" % (n, text))
            if len(text) > keep and t >= 374 and trunc != 1: fail("%s: LCD hint %r must truncate in the middle" % (n, text[:20]))
            continue
        if role in (5, 6):  # "!" glyph
            continue
        path = CD if role in (0, 1) else TX
        w = fnt(path, size).getlength(text)
        box = r - l
        truncs = (role in (0, 1) or text.endswith("…") or (r - l in (210, 234) and l in (26, 28) and t >= 113) or body_text
                  or t < 66 and l >= 170 and role == 2 or text.startswith("Search "))
        checks += 1
        if dialog and "Media Center Downloads" in text: truncs = True      # the folder path field truncates in the middle
        if not truncs and w * 1.03 > box:
            fail("%s: %r needs %.0f px, box is %d (role %d, %d pt)" % (n, text, w, box, role, size))
print("%d runs, %d checks, %d failed" % (nruns, checks, fails))
sys.exit(1 if fails else 0)
