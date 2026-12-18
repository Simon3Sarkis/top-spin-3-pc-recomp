"""Code that loads an address: lis rX,hi then a D-form (addi, lwz, lfs, lfd, ...) on rX with lo,
within 32 instructions. refs.py <addr>...  Prints each place and its function."""
import struct, sys
sys.path.insert(0, 'tools')
from funcs import d, B, func
OPS = {14: 'addi', 32: 'lwz', 34: 'lbz', 40: 'lhz', 48: 'lfs', 50: 'lfd', 36: 'stw', 52: 'stfs', 54: 'stfd', 58: 'ld'}
def refs(target):
    hi = (target + 0x8000) >> 16 & 0xFFFF; lo = target & 0xFFFF
    out = []
    for off in range(0x120000, 0xA3974C, 4):
        w = struct.unpack_from('>I', d, off)[0]
        if w >> 26 == 15 and (w >> 16) & 31 == 0 and w & 0xFFFF == hi:
            rd = (w >> 21) & 31
            for k in range(1, 32):
                w2 = struct.unpack_from('>I', d, off + 4 * k)[0]
                op = w2 >> 26
                if op in OPS and (w2 >> 16) & 31 == rd and (w2 & 0xFFFF if op != 58 else w2 & 0xFFFC) == lo:
                    out.append((B + off + 4 * k, OPS[op]))
                if op == 15 and (w2 >> 21) & 31 == rd:
                    break
    return out
if __name__ == '__main__':
    for a in sys.argv[1:]:
        t = int(a, 16)
        for at, op in refs(t):
            f = func(at)
            print(f'{t:08X} {op:4} at {at:08X} in {f[0]:08X}' if f else f'{t:08X} {op} at {at:08X}')
