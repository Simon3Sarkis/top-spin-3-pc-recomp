"""Whole guest functions, annotated: fdis.py [-c] <addr>...

Prints each function that holds the address with strings, float constants and pointers resolved from
lis + D-form pairs, call targets, and '>' on branch targets. -c = calls and constants only (an outline).
"""
import bisect
import struct
import sys

import capstone

BASE = 0x82000000
data = open('work/xexdump/default_82000000_00D30000.bin', 'rb').read()
PDATA, N = 0x820EA000, (0x82115440 - 0x820EA000) // 8
try:
    from crcnames import load
    names = load()  # hashed names, if work/crcnames.tsv was built
except ImportError:
    names = {}
funcs = {}
for i in range(N):
    b, info = struct.unpack_from('>II', data, PDATA - BASE + i * 8)
    if b:
        funcs[b] = ((info >> 8) & 0x3FFFFF) * 4
starts = sorted(funcs)
md = capstone.Cs(capstone.CS_ARCH_PPC, capstone.CS_MODE_32 | capstone.CS_MODE_BIG_ENDIAN)
md.skipdata = True


def u32(a):
    return struct.unpack_from('>I', data, a - BASE)[0] if BASE <= a < BASE + len(data) - 3 else None


def func_of(a):
    i = bisect.bisect_right(starts, a) - 1
    s = starts[i]
    return (s, funcs[s]) if s <= a < s + funcs[s] else (a, 0x200)


def text_at(a):
    if not (BASE <= a < BASE + len(data)):
        return None
    e = data.find(b'\0', a - BASE, a - BASE + 90)
    s = data[a - BASE:e if e > 0 else a - BASE + 90]
    return s.decode() if len(s) >= 3 and all(32 <= c < 127 for c in s) else None


def describe(a, op):
    if op in ('lfs', 'lfsu', 'lfsx'):
        v = u32(a)
        return f'{a:08X} = {struct.unpack(">f", struct.pack(">I", v))[0]:.7g}' if v is not None else f'{a:08X}'
    if op == 'lfd':
        v = u32(a)
        return f'{a:08X} = {struct.unpack_from(">d", data, a - BASE)[0]:.9g}' if v is not None else f'{a:08X}'
    t = text_at(a)
    if t:
        return f'"{t}"'
    if op == 'addi' and a in names:
        return f'{a:08X} #{names[a]}'
    return f'{a:08X}' + (f' [{u32(a):08X}]' if op == 'lwz' and u32(a) is not None else '')


def dump(addr, outline=False):
    s, size = func_of(addr)
    code = data[s - BASE:s - BASE + size]
    ins = list(md.disasm(code, s))
    targets = set()
    for i in ins:
        if i.mnemonic.startswith('b') and not i.mnemonic.startswith('bl') and i.op_str:
            t = i.op_str.split(',')[-1].strip()
            if t.startswith('0x'):
                targets.add(int(t, 16))
    print(f'\n===== {s:08X}  size 0x{size:X}')
    hi = {}
    for i in ins:
        note = ''
        ops = [o.strip() for o in i.op_str.split(',')]
        m = i.mnemonic
        if m == 'lis' and len(ops) == 2:
            hi[ops[0]] = (int(ops[1], 0) & 0xFFFF) << 16
        elif m in ('addi', 'ori') and len(ops) == 3 and ops[1] in hi and ops[2].lstrip('-')[0].isdigit():
            a = (hi[ops[1]] + int(ops[2], 0)) & 0xFFFFFFFF
            note = describe(a, 'addi')
            if ops[0] == ops[1]:
                hi.pop(ops[0])
            else:
                hi.pop(ops[0], None)
            if note.startswith('8'):
                pass
        elif '(' in i.op_str and len(ops) == 2:
            d, r = ops[1].rstrip(')').split('(')
            if r in hi:
                note = describe((hi[r] + int(d, 0)) & 0xFFFFFFFF, m)
            if m.startswith('l') and ops[0] in hi:
                hi.pop(ops[0])
        elif ops and ops[0] in hi and not m.startswith(('st', 'cmp', 'b')):
            hi.pop(ops[0], None)
        if m == 'bl' and i.op_str:
            pass
        mark = '>' if i.address in targets else ' '
        if outline and not (note or m.startswith(('bl', 'bctr')) or mark == '>'):
            continue
        print(f'{mark}{i.address:08X}  {m:9s} {i.op_str:34s} {"; " + note if note else ""}')


if __name__ == '__main__':
    args = sys.argv[1:]
    outline = '-c' in args
    for a in args:
        if a != '-c':
            dump(int(a, 16), outline)
