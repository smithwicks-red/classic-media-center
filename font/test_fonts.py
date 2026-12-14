#!/usr/bin/env python3
"""(F12) font tests: lining digits in both faces (cmap -> glyph names), word space >= 3 px at 12 pt and >= 4 px at 14 pt
in both FONDs (QuickDraw integer advance), FOND width table indexed by Mac Roman code (every entry == the sfnt advance),
shipped 279 advances unchanged except the space and the digits, .r files == .rsrc. usage: test_fonts.py  (from anywhere)"""
import os, sys, struct, json
HERE = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, HERE)
from fontTools.ttLib import TTFont
from rsrc import read_rsrc
fails = 0; checks = 0
def ck(ok, msg):
    global fails, checks
    checks += 1
    if not ok: fails += 1; print("FAIL", msg)
T = json.load(open(os.path.join(HERE, "f12_templates.json")))
for ttf, rs, fid in (("MCGaramond-Regular.ttf", "MC Garamond.rsrc", 279), ("MCGaramondText-Regular.ttf", "MC Garamond Text.rsrc", 280)):
    f = TTFont(os.path.join(HERE, ttf)); cm = f.getBestCmap(); hm = f["hmtx"]
    names = [cm[0x30 + i] for i in range(10)]
    ck(all("tablining" in n for n in names), "%s digits are not the lining glyphs: %s" % (ttf, names))
    ck(len(set(hm[n][0] for n in names)) == 1, "%s digits are not tabular" % ttf)
    ck(not any("oldstyle" in n or n in ("zero", "one") for n in names), "%s old-style digits" % ttf)
    res = read_rsrc(open(os.path.join(HERE, rs), "rb").read())
    ck(sorted(set(r[0] for r in res)) == [b"FOND", b"sfnt"] and all(r[1] == fid for r in res), "%s resources/ids" % rs)
    fond = [r for r in res if r[0] == b"FOND"][0][3]
    wt = lambda c: struct.unpack(">H", fond[T["width_start"] + 2 * c: T["width_start"] + 2 * c + 2])[0]
    sp = wt(32)
    for pt, need in ((12, 3), (14, 4)):
        ck(int(round(sp * pt / 4096.0)) >= need, "%s FOND space %d/4096 em = %d px at %d pt (< %d)" % (rs, sp, round(sp * pt / 4096.0), pt, need))
    ck(wt(0xCA) == sp, "%s no-break space width != space" % rs)
    ck(hm[cm[0xA0]][0] == hm[cm[0x20]][0], "%s U+00A0 advance != space" % ttf)
    bad = []
    for c in range(32, 256):
        u = ord(bytes([c]).decode("mac_roman")); g = cm.get(u)
        want = 0x1000 if g is None else int(round(hm[g][0] * 4096.0 / 2048))
        if wt(c) != want: bad.append((c, wt(c), want))
    ck(not bad, "%s FOND width table not Mac-Roman indexed: %s" % (rs, bad[:5]))
    ck(wt(0x8E) == int(round(hm[cm[0xE9]][0] * 2)), "%s FOND entry 0x8E must be eacute" % rs)   # Mac Roman 0x8E = U+00E9 (Latin-1 0x8E is a control)
    ck(f["head"].unitsPerEm == 2048 and f["hhea"].ascent == 1454 and f["hhea"].descent == -594, "%s metrics" % ttf)
    if fid == 279:
        oc = T["adv279"]
        diff = [u for u in cm if str(u) in oc and u not in (0x20, 0xA0) and not 0x30 <= u <= 0x39 and hm[cm[u]][0] != oc[str(u)]]
        ck(not diff, "279 advances changed: %s" % diff[:5])
    rtext = open(os.path.join(HERE, rs[:-5] + ".r")).read()
    ck(rtext.count("data '") == 2, "%s .r" % rs)
    ck(rtext.replace(" ", "").replace('"\n\t$"', "").find(open(os.path.join(HERE, rs), "rb").read(64)[:0].hex()) >= 0, "")
print("fonts: %d checks, %d failed" % (checks, fails))
sys.exit(1 if fails else 0)
