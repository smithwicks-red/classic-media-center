# rsrc_to_r.py -- (F12) DeRez-style text of a resource fork made by make_resources.py (FOND + sfnt).
# usage: python3 rsrc_to_r.py "MC Garamond.rsrc" "MC Garamond.r" "first-line comment"
import sys, os
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from rsrc import read_rsrc
src, dst, comment = sys.argv[1:4]
out = ["/* %s */\n" % comment]
for t, rid, name, d, a in read_rsrc(open(src, "rb").read()):
    out.append("data '%s' (%d%s) {\n" % (t.decode(), rid, ', "%s"' % name.decode() if name else ""))
    for i in range(0, len(d), 16):
        c = d[i:i+16]
        out.append('\t$"%s"\n' % " ".join(c[j:j+2].hex().upper() for j in range(0, len(c), 2)))
    out.append("};\n\n")
open(dst, "w").write("".join(out).rstrip("\n") + "\n")
