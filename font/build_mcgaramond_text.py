# build_mcgaramond_text.py -- MC Garamond Text (FOND/sfnt 280): the REGULAR-WIDTH EB Garamond 12 Regular
# (Debian fonts-ebgaramond 0.016), Mac Roman subset, TrueType, hinted, renamed.
# Run:  fontforge -lang=py -script build_mcgaramond_text.py OUT_ff.ttf
# then: python3 finish_font_text.py OUT_ff.ttf MCGaramondText-Regular.ttf  (names, metrics)
import fontforge, sys
SRC = "/usr/share/fonts/opentype/ebgaramond/EBGaramond12-Regular.otf"
f = fontforge.open(SRC)
# digits: the TABULAR LINING figures (EB Garamond's default are old-style, hard to read at 12 px in
# durations and counts); swap them onto U+0030..0039 before subsetting
for i, n in enumerate("zero one two three four five six seven eight nine".split()):
    f[n].unicode = -1
    f[n + ".tablining"].unicode = 0x30 + i
keep = set()
for c in range(32, 256):
    try:
        keep.add(ord(bytes([c]).decode("mac_roman")))
    except Exception:
        pass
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
f.layers["Fore"].is_quadratic = True      # cubic -> quadratic
f.selection.all()
f.round()
f.selection.all()
f.autoInstr()
f.familyname = "MC Garamond Text"; f.fontname = "MCGaramondText-Regular"; f.fullname = "MC Garamond Text Regular"
f.generate(sys.argv[1], flags=("opentype",) if False else ())
print("glyphs", len(list(f.glyphs())))
