import struct
def read_rsrc(b):
    do, mo, dl, ml = struct.unpack(">4I", b[:16])
    tlo, nlo = struct.unpack(">2H", b[mo+24:mo+28])
    tl = mo + tlo
    n = struct.unpack(">H", b[tl:tl+2])[0] + 1
    out = []
    for i in range(n):
        t, c, ro = struct.unpack(">4sHH", b[tl+2+8*i:tl+2+8*i+8])
        for j in range(c + 1):
            rid, no, ao = struct.unpack(">hHI", b[tl+ro+12*j:tl+ro+12*j+8])
            attrs = ao >> 24; off = ao & 0xFFFFFF
            ln = struct.unpack(">I", b[do+off:do+off+4])[0]
            name = b""
            if no != 0xFFFF:
                p = mo + nlo + no; name = b[p+1:p+1+b[p]]
            out.append((t, rid, name, b[do+off+4:do+off+4+ln], attrs))
    return out
def write_rsrc(res):
    data = b""; offs = []
    for t, rid, name, d, a in res:
        offs.append(len(data)); data += struct.pack(">I", len(d)) + d
    types = []
    for t, *_ in res:
        if t not in types: types.append(t)
    names = b""; refs = b""; tlist = b""
    nl = 0; reflists = {}
    ref_off = 2 + 8 * len(types)
    idx = 0; allrefs = b""
    for t in types:
        mine = [(i, r) for i, r in enumerate(res) if r[0] == t]
        tlist += struct.pack(">4sHH", t, len(mine) - 1, ref_off + len(allrefs))
        for i, (_, rid, name, d, a) in mine:
            no = 0xFFFF
            if name:
                no = len(names); names += bytes([len(name)]) + name
            allrefs += struct.pack(">hHI", rid, no, (a << 24) | offs[i]) + b"\0\0\0\0"
    tl = struct.pack(">H", len(types) - 1) + tlist + allrefs
    mapo = 256 + len(data)
    hdr = struct.pack(">4I", 256, mapo, len(data), 0)
    maplen = 28 + len(tl) + len(names)
    m = hdr + b"\0" * 4 + b"\0\0" + b"\0\0" + struct.pack(">HH", 28, 28 + len(tl)) + tl + names
    m = struct.pack(">4I", 256, mapo, len(data), len(m)) + m[16:]
    head = struct.pack(">4I", 256, mapo, len(data), len(m)) + b"\0" * 240
    return head + data + m
