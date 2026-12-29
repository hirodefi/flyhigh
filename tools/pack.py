#!/usr/bin/env python3
# Makes a voice small enough to send: every weight becomes one byte, 64 of them share a scale. "flyhigh unpack" turns it back into a normal model.
# python3 tools/pack.py voice.onnx voice.pack
import array, struct, sys
b = open(sys.argv[1], 'rb').read()
def number(p):
    r = s = 0
    while True:
        c = b[p]; p += 1; r |= (c & 127) << s; s += 7
        if c < 128: return r, p
def fields(p, e):
    while p < e:
        k, p = number(p); w = k & 7
        if w == 0: v, p = number(p); yield k >> 3, v, 0
        elif w == 2: n, p = number(p); yield k >> 3, p, n; p += n
        else: n = 4 if w == 5 else 8; yield k >> 3, p, n; p += n
spots = []
for f, p, n in fields(0, len(b)):
    if f != 7: continue                                    # the graph
    for g, q, m in fields(p, p + n):
        if g != 5: continue                                # its weights
        kind = raw = None
        for h, z, l in fields(q, q + m):
            if h == 2: kind = z
            if h == 9: raw = (z, l)
        if kind == 1 and raw and raw[1] >= 4096: spots.append(raw)
o = [b'FLYV', struct.pack('<ii', len(b), len(spots))] + [struct.pack('<ii', *s) for s in spots]; at = 0
for p, l in spots:
    o.append(b[at:p]); at = p + l; w = array.array('f', b[p:at])
    for i in range(0, len(w), 64):
        k = w[i:i + 64]; q = max(map(abs, k)) / 127
        o.append(struct.pack('<f', q) + struct.pack('%db' % len(k), *(max(-127, min(127, round(x / q))) if q else 0 for x in k)))
o.append(b[at:]); open(sys.argv[2], 'wb').write(b''.join(o))
