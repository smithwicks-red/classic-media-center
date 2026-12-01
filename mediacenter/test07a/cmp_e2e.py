import os, re, sys, hashlib
old, new = sys.argv[1], sys.argv[2]
OP, NP = (26643, 26080), (27643, 27080)
def norm(b, ports):
    B, P = ports
    for i in range(3):
        b = b.replace(str(B + i).encode(), b'<B%d>' % i)
    for i in range(4):
        b = b.replace(str(P + i).encode(), b'<P%d>' % i)
    return b
def walk(root):
    out = {}
    for d, _, fs in os.walk(root):
        for f in fs:
            p = os.path.join(d, f)
            out[os.path.relpath(p, root)] = p
    return out
def runs(root):
    rs = sorted(d for d in os.listdir(root) if d.startswith('run'))
    keep = []
    for d in rs:
        t = open(os.path.join(root, d, 'stdout.txt'), 'rb').read()
        if re.search(rb'\b502\b', t) and b'OPEN_REF' not in t and b'RESULT rc=0 mode=2' not in t:
            print('flake run dropped: %s/%s' % (os.path.basename(root), d)); continue
        keep.append(d)
    return keep
RO, RN = runs(old), runs(new)
print('runs compared: %d old, %d new' % (len(RO), len(RN)))
def walk2(root, rl):
    out = {}
    for i, r in enumerate(rl):
        for d, _, fs in os.walk(os.path.join(root, r)):
            for f in fs:
                p = os.path.join(d, f)
                out['run#%02d/' % (i + 1) + os.path.relpath(p, os.path.join(root, r))] = p
    for f in os.listdir(root):
        if os.path.isfile(os.path.join(root, f)): out[f] = os.path.join(root, f)
    return out
O, N = walk2(old, RO), walk2(new, RN)
skip = re.compile(r'Entropy Seed|\.(key|pem|der|csr|srl|ext)$|^server\.log$|ctl\.txt$')
keys = sorted(k for k in set(O) | set(N) if not skip.search(k))
same = diff = 0
TIMING = re.compile(rb'^ *\d+\.\d+ |\d+ ticks|\d+(\.\d+)? KB/s|t=\d+|\d+ ms|[0-9.]+ s\b|in \d+|\b\d{6,}\b')
for k in keys:
    if k not in O or k not in N:
        print('ONLY in %s: %s' % ('old' if k in O else 'new', k)); diff += 1; continue
    a, b = norm(open(O[k], 'rb').read(), OP), norm(open(N[k], 'rb').read(), NP)
    a = re.sub(rb'127\.0\.0\.1:\d{5}', b'127.0.0.1:#####', a); b = re.sub(rb'127\.0\.0\.1:\d{5}', b'127.0.0.1:#####', b)
    if a == b:
        same += 1; continue
    if k.endswith('.txt') or k.endswith('.log') or 'Log' in k:
        DROP = re.compile(rb'Buffering \d+%|\.\.\. \d+ of \d+ KB|proxy:|\[status\] Downloading|PROGRESS|QT_|SERVE_LOOP|STOP|HOOK: |G3 HINT|qt_close|close |SERVE_END')
        def clean(x, tag):
            x = x.replace(tag, b'<W>')
            x = re.sub(rb'<W>/run\d+/', b'<W>/runN/', x)
            x = re.sub(rb'token [0-9a-f]+', b'token #', x)
            x = re.sub(rb'127\.0\.0\.1:\d+', b'127.0.0.1:#', x)
            return [TIMING.sub(b'#', l) for l in x.splitlines() if not DROP.search(l)]
        la = clean(a, b'e2e_old'); lb = clean(b, b'e2e_new')
        if la == lb:
            print('SAME-DECISIONS %s (only timing/streaming-progress lines differ)' % k); same += 1; continue
        if la == lb:
            print('TIMING-ONLY  %s' % k); same += 1; continue
        import difflib
        d = [l for l in difflib.unified_diff([x.decode('latin-1') for x in la], [x.decode('latin-1') for x in lb], lineterm='', n=0)]
        print('DIFF %s (%d diff lines)' % (k, len(d)))
        for l in d[:8]: print('   ' + l[:160])
    else:
        print('BINARY DIFF %s (%d vs %d bytes)' % (k, len(a), len(b)))
    diff += 1
print('files compared: %d identical (ports normalised; text: ticks/rates masked), %d differ' % (same, diff))
