#!/usr/bin/env python3
"""(F11) layout fit + minimum type size for the 640x460 scenes.
usage: fit_test.py RAWDIR   (the .runs files written by mc_skin_render)
 1. every text run of every 1.0 scene is >= 12 pt (OS 9 smooths TrueType from 12 pt);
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
    if os.path.getsize(os.path.join(rawdir, n[:-5] + ".xrgb")) != 640 * 460 * 4: continue
    for line in open(os.path.join(rawdir, n)):
        p = line.rstrip("\n").split("\t")
        role, size, align, trunc, _, _, _, emb, l, t, r, b, base = [int(v) for v in p[:13]]
        text = bytes.fromhex(p[13]).decode("mac_roman")
        nruns += 1; checks += 1
        if size < 12: fail("%s: %r is %d pt (< 12)" % (n, text, size))
        if role == 11:   # (F11b) Monaco 12 = 7 px/char: the run text must keep its tail (< 127 chars, no buffer cut)
            # and, once middle/end truncated to the box, fit it
            if len(text) >= 127: fail("%s: LCD run %r hit the 127-char run buffer" % (n, text[:20]))
            keep = max(0, (r - l) // 7)
            if len(text) > keep and trunc != 1 and t < 374 and t > 340 and l >= 500: fail("%s: rate %r too wide" % (n, text))
            if len(text) > keep and t >= 374 and trunc != 1: fail("%s: LCD hint %r must truncate in the middle" % (n, text[:20]))
            continue
        if role in (5, 6):  # "!" glyph
            continue
        path = CD if role in (0, 1) else TX
        w = fnt(path, size).getlength(text)
        box = r - l
        truncs = (role in (0, 1) or text.endswith("…") or (l == 26 and r == 236 and t >= 113)
                  or t < 66 and l >= 170 and role == 2 or text.startswith("Search "))
        checks += 1
        if not truncs and w * 1.03 > box:
            fail("%s: %r needs %.0f px, box is %d (role %d, %d pt)" % (n, text, w, box, role, size))
print("%d runs, %d checks, %d failed" % (nruns, checks, fails))
sys.exit(1 if fails else 0)
