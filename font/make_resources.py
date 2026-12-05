# make_resources.py -- (F12) finish BOTH faces: sfnt names/metrics, FOND, resource fork.
# usage (from font/):  python3 make_resources.py head ff_head.ttf   -> MCGaramond-Regular.ttf, "MC Garamond.rsrc"  (FOND/sfnt 279)
#                      python3 make_resources.py text ff_text.ttf   -> MCGaramondText-Regular.ttf, "MC Garamond Text.rsrc" (FOND/sfnt 280)
# ff_*.ttf come from build_mcgaramond.py (fontforge).  Needs fontTools.  f12_templates.json holds what the 1.0-F11 build
# of MC Garamond (279) had: its FOND (header, metrics), name table, vertical metrics, and its advance widths, which the
# new 279 keeps exactly (fontforge's 0.86 scaling rounds some advances 1 unit differently), except the word space
# and the digits.  The FOND width table (258 entries, 4.12 fixed em units) is indexed by MAC ROMAN code (the 1.0-F11
# 279 table was Latin-1 indexed above 127).
import sys, struct, json, os
from fontTools.ttLib import TTFont
HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
from rsrc import read_rsrc, write_rsrc
which, ff = sys.argv[1:3]
T = json.load(open(os.path.join(HERE, "f12_templates.json")))
cfg = {"head": ("MCGaramond-Regular.ttf", "MC Garamond.rsrc", 279, b"MC Garamond", b"MCGaramond-Regular", "MC Garamond"),
       "text": ("MCGaramondText-Regular.ttf", "MC Garamond Text.rsrc", 280, b"MC Garamond Text", b"MCGaramondText-Regular", "MC Garamond Text")}[which]
outttf, outrs, fid, fname, psname, fam = [os.path.join(HERE, x) if isinstance(x, str) and x.endswith((".ttf", ".rsrc")) else x for x in cfg]
f = TTFont(ff)
if "FFTM" in f: del f["FFTM"]
f["hhea"].ascent, f["hhea"].descent, f["hhea"].lineGap = T["hhea"]
for a, v in T["os2"].items(): setattr(f["OS/2"], a, v)
f["head"].flags = T["headflags"]
nm = f["name"]; nm.names = []
for nid, pid, eid, lid, s in T["names"]:
    if which == "text" and nid not in (0, 13, 14):
        s = s.replace("MCGaramond-Regular", "MCGaramondText-Regular").replace("MC Garamond", "MC Garamond Text")
    nm.setName(s, nid, pid, eid, lid)
cm = f.getBestCmap(); hm = f["hmtx"]
if which == "head":   # keep the shipped advances (except the space and the digits)
    for u, g in cm.items():
        if u in (0x20, 0xA0) or 0x30 <= u <= 0x39: continue
        a = T["adv279"].get(str(u))
        if a is not None: hm[g] = (a, hm[g][1])
f.save(outttf)
t = TTFont(outttf); cm = t.getBestCmap(); hm = t["hmtx"]
def adv(c):
    u = ord(bytes([c]).decode("mac_roman")); g = cm.get(u)
    return None if g is None else int(round(hm[g][0] * 4096.0 / 2048))
fond = bytearray(bytes.fromhex(T["fond279"])); start = T["width_start"]
wm = 0
for c in range(32, 256):
    a = adv(c)
    if a is None: a = 0x1000
    struct.pack_into(">H", fond, start + 2 * c, a); wm = max(wm, a)
struct.pack_into(">H", fond, 14, wm)
if which == "text":
    old_nm = b"MCGaramond-Regular"
    i = bytes(fond).rfind(bytes([len(old_nm)]) + old_nm)
    fond[i:i+1+len(old_nm)] = bytes([len(psname)]) + psname
out = [(b"FOND", fid, fname, bytes(fond), 0), (b"sfnt", fid, b"", open(outttf, "rb").read(), 0)]
open(outrs, "wb").write(write_rsrc(out))
print(which, "width table at", start, "widMax", wm, "FOND", len(fond), "sfnt", len(out[1][3]), "rsrc", len(open(outrs, "rb").read()))
