# make_text_resources.py -- finish MC Garamond Text (sfnt/FOND 280).
# usage: python3 make_text_resources.py ff.ttf "MC Garamond.rsrc" MCGaramondText-Regular.ttf "MC Garamond Text.rsrc"
# ff.ttf comes from build_mcgaramond_text.py (fontforge). Needs fontTools. The FOND of MC Garamond (279) is the
# template: same header/metrics (same em, ascent, descent); only the 258-entry width table (4.12 fixed, em
# units), ffWidMax and the PostScript name change. Resource ids: FOND 280 "MC Garamond Text", sfnt 280.
import sys, struct
from fontTools.ttLib import TTFont
sys.path.insert(0, __import__("os").path.dirname(__import__("os").path.abspath(__file__)))
from rsrc import read_rsrc, write_rsrc
ff, oldrs, outttf, outrs = sys.argv[1:5]
old = TTFont("MCGaramond-Regular.ttf")          # run from the font/ directory
f = TTFont(ff)
if "FFTM" in f: del f["FFTM"]
oh = old["hhea"]; f["hhea"].ascent, f["hhea"].descent, f["hhea"].lineGap = oh.ascent, oh.descent, 0
o2 = old["OS/2"]
for a in ("sTypoAscender", "sTypoDescender", "sTypoLineGap", "usWinAscent", "usWinDescent"):
    setattr(f["OS/2"], a, getattr(o2, a))
f["head"].flags = old["head"].flags
nm = f["name"]; nm.names = []
for r in old["name"].names:
    s = str(r)
    s = s.replace("MCGaramond-Regular", "MCGaramondText-Regular").replace("MC Garamond", "MC Garamond Text")
    if r.nameID == 0 or r.nameID in (13, 14): s = str(r)
    if r.nameID == 0:
        s = "Derived from a Garamond-style face by Georg A. Duffner (2010-2013) and Siva Kalyan (2013);"
    nm.setName(s, r.nameID, r.platformID, r.platEncID, r.langID)
f.save(outttf)
t = TTFont(outttf); cm = t.getBestCmap(); hm = t["hmtx"]
def adv(c):   # Mac Roman code -> advance in 4.12 em
    u = ord(bytes([c]).decode("mac_roman")); g = cm.get(u)
    return None if g is None else int(round(hm[g][0] * 4096.0 / 2048))
oldres = read_rsrc(open(oldrs, "rb").read())
fond = bytearray([x for x in oldres if x[0] == b"FOND"][0][3])
oc = old.getBestCmap(); ohm = old["hmtx"]
def oadv(c):
    u = ord(bytes([c]).decode("mac_roman")); g = oc.get(u)
    return None if g is None else int(round(ohm[g][0] * 4096.0 / 2048))
# find the width table start by matching the OLD font's advances
start = None
for s in range(60, 200, 2):
    if all(oadv(c) is None or struct.unpack(">H", fond[s+2*c:s+2*c+2])[0] == oadv(c) for c in range(32, 127)):
        start = s; break
assert start is not None, "width table not found"
wm = 0
for c in range(256):
    a = adv(c)
    if c >= 32:
        if a is None: a = 0x1000
        struct.pack_into(">H", fond, start + 2*c, a); wm = max(wm, a)
struct.pack_into(">H", fond, 14, wm)
old_nm = b"MCGaramond-Regular"; new_nm = b"MCGaramondText-Regular"
i = bytes(fond).rfind(bytes([len(old_nm)]) + old_nm)
fond[i:i+1+len(old_nm)] = bytes([len(new_nm)]) + new_nm
out = [(b"FOND", 280, b"MC Garamond Text", bytes(fond), 0), (b"sfnt", 280, b"", open(outttf, "rb").read(), 0)]
open(outrs, "wb").write(write_rsrc(out))
print("width table at", start, "widMax", wm, "FOND", len(fond), "sfnt", len(out[1][3]), "rsrc", len(open(outrs, "rb").read()))
