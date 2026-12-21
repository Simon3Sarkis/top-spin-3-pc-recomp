"""Every engine module class of Top Spin 3: name -> factory -> vtable, with its config and per-frame
functions. modules.py [text]   (needs work/crcnames.tsv for the names)

A module's vtable is {destroy, update (once per scheduler pass), configure (from its XML node), ...}.
Factories are {82125758, create thunk, thunk}; the registration code stores {factory vtable, class hash}.
"""
import bisect
import os
import struct
import sys
import zlib

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from crcnames import load  # noqa: E402

BASE = 0x82000000
D = open('work/xexdump/default_82000000_00D30000.bin', 'rb').read()
N = load()


def u(a):
    return struct.unpack_from('>I', D, a - BASE)[0]


def target(a):
    w = u(a)
    o = w & 0x3FFFFFC
    return a + (o - 0x4000000 if o & 0x2000000 else o)


def consts(a, end):
    """(address, 32-bit constant) built by lis + addi/ori"""
    r = {}
    while a < end:
        w = u(a)
        op, rd, ra, im = w >> 26, (w >> 21) & 31, (w >> 16) & 31, w & 0xFFFF
        s = im - 0x10000 if im & 0x8000 else im
        if op == 15 and ra == 0:
            r[rd] = im << 16
        elif op == 14 and ra in r:
            v = (r[ra] + s) & 0xFFFFFFFF
            yield a, v
        elif op == 24 and rd in r:
            yield a, r[rd] | im
        a += 4


def starts():
    r = []
    for a in range(0x820EA000, 0x82115440, 8):
        if 0x82120000 <= u(a) < 0x82A3A000:
            r.append(u(a))
    return sorted(r)


def modules():
    """[(hash, name, constructor, vtable, update, config, destroy)]"""
    st = starts()

    def fn(a):
        return st[bisect.bisect_right(st, a) - 1]

    callers = {}
    for a in range(0x82120000, 0x82A39000, 4):
        if u(a) & 0xFC000003 == 0x48000001:
            callers.setdefault(target(a), []).append(a)
    fac = {a for a in range(0x82080000, 0x820EA000, 4) if u(a) == 0x82125758}
    rows = []
    for a, v in consts(0x82120000, 0x82A39000):
        if v not in fac:
            continue
        create = u(v + 4)
        made = create
        for k in range(3):
            if u(create + 4 * k) >> 26 == 18:
                made = target(create + 4 * k)
        vt = ctor = None
        for k in range(0, 0x140, 4):
            if u(made + k) & 0xFC000003 == 0x48000001:
                ctor = target(made + k)
                for _, c in consts(ctor, ctor + 0x100):
                    if (0x82059000 < c < 0x820EA000 and 0x82120000 <= u(c) < 0x82A3A000
                            and 0x82120000 <= u(c + 4) < 0x82A3A000):
                        vt = c
                if vt:
                    break
        if vt == 0x820A570C or not vt:  # the base class: the real vtable is stored by the factory itself
            for _, c in consts(made, made + 0x140):
                if (0x82059000 < c < 0x820EA000 and c != 0x820A570C and 0x82120000 <= u(c) < 0x82A3A000
                        and 0x82120000 <= u(c + 4) < 0x82A3A000):
                    vt = c
        hashes = set()
        for reg in {fn(c) for c in callers.get(fn(a), [])}:
            for c in callers.get(reg, []):
                h = None
                for q, x in consts(c - 0x40, c):
                    if not 0x82000000 <= x < 0x82E00000:
                        h = x
                    elif x < 0x82120000 and D[x - BASE:x - BASE + 1] == b'C':
                        # sub_828DD3C8(0, "ClassName") just before
                        n = D[x - BASE:D.index(b'\0', x - BASE)]
                        if n.isascii() and len(n) > 4 and b' ' not in n:
                            h = zlib.crc32(n)
                            N.setdefault(h, n.decode())
                if h:
                    hashes.add(h)
        for h in hashes or {0}:
            rows.append((h, N.get(h, '%08X' % h), ctor, vt, vt and u(vt + 4), vt and u(vt + 8), vt and u(vt)))
    return rows


def main():
    want = [x.lower() for x in sys.argv[1:]]
    for h, n, ctor, vt, up, cfg, _ in sorted(set(modules()), key=lambda r: r[1]):
        x = '%-44s %08X ctor %08X' % (n, h, ctor or 0)
        if vt:
            x += ' vt %08X update %08X config %08X' % (vt, up, cfg)
        if not want or any(w in x.lower() for w in want):
            print(x)


if __name__ == '__main__':
    main()
