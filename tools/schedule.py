"""The in-game frame of Top Spin 3: which modules run in which processor, in order, with their update
functions. schedule.py [processor name...]

Reads work/xb/SystemData.bin and InGame.bin (arcfile.py get), the exe's built-in module config and
work/crcnames.tsv. Processors are 40-byte records {link, count, count, name, flag, 0...}; their entries are
48 bytes {module instance, 0, threaded, thread, processor, ...}.
"""
import os
import struct
import sys
import zlib

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import modules as M  # noqa: E402

N = M.N
mods = {}
for h, n, ctor, vt, up, cfg, _ in M.modules():
    if h and vt:
        mods[h] = (n, up)
COMP = 0xE21B0D5D
inst, kids = {}, {}


def scan(b, lo, hi):
    def U(p):
        return struct.unpack_from('>I', b, p)[0] if 0 <= p <= len(b) - 4 else 0
    for p in range(lo, hi - 12, 4):
        c = U(p + 8)
        if c not in mods or not 0 < U(p) < 0x20000 or U(p + 4) < 0x100000:
            continue
        q = p + U(p)
        h = U(q)
        if h <= 0xFFFFFF:
            continue
        inst.setdefault(h, c)
        if c == COMP:
            lst = q + 0x10
            n = U(lst + 4)
            if 0 < n < 100 and n == U(lst + 8):
                kids.setdefault(h, [])
                f = lst + U(lst)
                got = [(U(f + 12 * i + 8), U(f + 12 * i + U(f + 12 * i))) for i in range(n)]
                if len(got) > len(kids[h]):
                    kids[h] = got


scan(open('work/xb/InGame.bin', 'rb').read(), 0, 0x4980)
scan(M.D, 0xD22000, 0xD28000)
t = open('work/xb/SystemData.bin', 'rb').read()


def w(p):
    return struct.unpack_from('>I', t, p)[0]


def name(h):
    return N.get(h, '%08X' % h)


procs = {}
for i in range(31):
    p = 0x5554 + 40 * i
    n = w(p + 4)
    if n == w(p + 8) and 0 < n < 40:
        q = p + w(p)
        procs[w(p + 12)] = (w(p + 16), [[w(q + 48 * j + 4 * k) for k in range(12)] for j in range(n)])


def show(h, d, thread=''):
    if h in procs:
        print('  ' * d + f'> {name(h)}{thread}')
        return
    c = inst.get(h)
    if c is None:
        print('  ' * d + f'{name(h)} ?{thread}')
    elif c == COMP and h in kids:
        print('  ' * d + f'[{name(h)}]{thread}')
        for kc, kh in kids[h]:
            if kc == COMP:
                show(kh, d + 1)
            elif kc in mods and kh != h:
                print('  ' * (d + 1) + f'{mods[kc][0]} update {mods[kc][1]:08X}')
    else:
        print('  ' * d + f'{mods[c][0]} update {mods[c][1]:08X}  ({name(h)}){thread}')


if __name__ == '__main__':
    want = {zlib.crc32(x.encode()) for x in sys.argv[1:]}
    for h, (flag, items) in procs.items():
        if want and h not in want:
            continue
        print(f'\n## {name(h)}{"  flag=" + str(flag) if flag else ""}')
        for e in items:
            show(e[0], 1, f'   <thread, cpu {e[4]}>' if e[2] else '')
