"""Strings a function refers to (lis/addi pairs): fstr.py <func addr>..."""
import re, struct, sys
sys.path.insert(0, __import__('os').path.dirname(__file__))
from funcs import func
d = open('work/xexdump/default_82000000_00D30000.bin', 'rb').read(); B = 0x82000000
for arg in sys.argv[1:]:
    f = func(int(arg, 16))
    hi = {}
    out = []
    for a in range(f[0], f[1], 4):
        w = struct.unpack_from('>I', d, a - B)[0]
        op = w >> 26
        if op == 15 and (w >> 16) & 31 == 0:
            hi[(w >> 21) & 31] = (w & 0xFFFF) << 16
        elif op in (14, 32, 34, 48) and (w >> 16) & 31 in hi:
            t = (hi[(w >> 16) & 31] + (struct.unpack('>h', struct.pack('>H', w & 0xFFFF))[0])) & 0xFFFFFFFF
            if B <= t < B + len(d):
                s = d[t - B:t - B + 80].split(b'\0')[0]
                if len(s) >= 4 and re.fullmatch(rb'[\x20-\x7e]+', s):
                    out.append(s.decode())
    print(f'{f[0]:08X}:', ' | '.join(dict.fromkeys(out))[:600])
