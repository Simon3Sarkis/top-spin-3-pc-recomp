"""Function lookup from .pdata, plus direct callers: funcs.py <addr> [<addr>...]"""
import bisect, struct, sys
d = open('work/xexdump/default_82000000_00D30000.bin', 'rb').read(); B = 0x82000000
P = 0x820EA000; n = (0x82115440 - P) // 8
fs = sorted((a, a + ((w >> 8) & 0x3FFFFF) * 4) for a, w in (struct.unpack_from('>II', d, P - B + 8 * i) for i in range(n)) if a)
S = [f[0] for f in fs]
def func(a):
    i = bisect.bisect_right(S, a) - 1
    return fs[i] if i >= 0 and a < fs[i][1] else None
calls = {}
for a in range(0x82120000, 0x82A3974C, 4):
    w = struct.unpack_from('>I', d, a - B)[0]
    if w >> 26 == 18 and w & 3 == 1:
        off = w & 0x3FFFFFC
        if off & 0x2000000: off -= 0x4000000
        calls.setdefault(a + off, []).append(a)
if __name__ == '__main__':
    for arg in sys.argv[1:]:
        a = int(arg, 16); f = func(a)
        if not f: print(hex(a), 'no function'); continue
        c = calls.get(f[0], [])
        print(f'{a:08X} in {f[0]:08X}..{f[1]:08X} ({f[1]-f[0]} bytes), {len(c)} callers:',
              ' '.join(f'{func(x)[0]:08X}' if func(x) else f'{x:08X}?' for x in c[:12]))
