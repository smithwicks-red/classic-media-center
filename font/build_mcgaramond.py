# build_mcgaramond.py -- builds BOTH bundled faces from "EB Garamond 12 Regular" (Debian fonts-ebgaramond 0.016).
#   fontforge -lang=py -script build_mcgaramond.py text OUT_ff.ttf   -> MC Garamond Text (FOND/sfnt 280), regular width
#   fontforge -lang=py -script build_mcgaramond.py head OUT_ff.ttf   -> MC Garamond      (FOND/sfnt 279), outlines and advances x 0.86
# then: python3 make_resources.py (names, metrics, FOND, .rsrc)
# (F12) both faces: tabular LINING figures on U+0030..0039 (old-style figures read "r:03:40"), wide word spaces
# (text 615/2048 = 0.30 em, head 530/2048 = 0.26 em: QuickDraw rounds advances to whole pixels, EB Garamond's own
# space (409 / 352 after condensing) was 2-2.4 px at 12 pt).  Glyph order of the head face is unchanged from 1.0 F11.
import fontforge, sys, psMat
SRC = "/usr/share/fonts/opentype/ebgaramond/EBGaramond12-Regular.otf"
which = sys.argv[1]
SPACE = {"text": 615, "head": 530}[which]
f = fontforge.open(SRC)
for i, n in enumerate("zero one two three four five six seven eight nine".split()):
    f[n].unicode = -1
    f[n + ".tablining"].unicode = 0x30 + i
keep = set()
for c in range(32, 256):
    try: keep.add(ord(bytes([c]).decode("mac_roman")))
    except Exception: pass
keep.add(0x0D)
f.selection.none()
for g in f.glyphs():
    if g.unicode in keep or g.glyphname in (".notdef", ".null", "nonmarkingreturn", "CR"):
        f.selection.select(("more",), g.glyphname)
f.selection.invert()
f.clear()
for l in list(f.gsub_lookups) + list(f.gpos_lookups):
    f.removeLookup(l)
f.em = 2048
if which == "head":
    f.selection.all()
    f.transform(psMat.scale(0.86, 1.0))        # condensed 86 %: outlines and advances
f.layers["Fore"].is_quadratic = True
f.selection.all()
f.round()
for u in (0x20, 0xA0):
    for g in f.glyphs():
        if g.unicode == u: g.width = SPACE
f.selection.all()
f.autoInstr()
if which == "text":
    f.familyname = "MC Garamond Text"; f.fontname = "MCGaramondText-Regular"; f.fullname = "MC Garamond Text Regular"
else:
    f.familyname = "MC Garamond"; f.fontname = "MCGaramond-Regular"; f.fullname = "MC Garamond Regular"
f.generate(sys.argv[2], flags=())
print(which, "glyphs", len(list(f.glyphs())))
