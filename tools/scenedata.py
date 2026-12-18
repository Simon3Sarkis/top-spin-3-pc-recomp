"""Rebuild a Top Spin 3 .sceneData chunk's SceneData table (it is only table building: NEWTABLE,
LOADK, LOADBOOL, SETTABLE, SETLIST, SETGLOBAL) and print it as a tree.
scenedata.py <archive> <block offset> [--graph] | scenedata.py --file <chunk>
Reads only. Blobs (strings over 40 bytes or with control bytes) print as their length and, for the
96-byte positioning blobs, as 24 big-endian floats."""
import struct, sys
sys.path.insert(0, 'tools')
from lua50 import load

MAXSTACK = 250
OP = {0: 'MOVE', 1: 'LOADK', 2: 'LOADBOOL', 5: 'GETGLOBAL', 7: 'SETGLOBAL', 9: 'SETTABLE',
      10: 'NEWTABLE', 31: 'RETURN', 35: 'SETLIST'}
FPF = 32  # LFIELDS_PER_FLUSH in Lua 5.0


class Table(dict):
    pass


def run(f):
    regs = {}
    glob = {}
    k = f['k']

    def rk(x):
        return k[x - MAXSTACK] if x >= MAXSTACK else regs.get(x)

    for ins in f['code']:
        op = ins & 0x3F
        c = (ins >> 6) & 0x1FF
        b = (ins >> 15) & 0x1FF
        a = (ins >> 24) & 0xFF
        bx = (ins >> 6) & 0x3FFFF
        name = OP.get(op)
        if name == 'NEWTABLE':
            regs[a] = Table()
        elif name == 'LOADK':
            regs[a] = k[bx]
        elif name == 'LOADBOOL':
            regs[a] = bool(b)
        elif name == 'MOVE':
            regs[a] = regs.get(b)
        elif name == 'SETTABLE':
            regs[a][rk(b)] = rk(c)
        elif name == 'SETLIST':
            n = bx % FPF + 1
            first = bx - bx % FPF
            for i in range(1, n + 1):
                regs[a][float(first + i)] = regs.get(a + i)
        elif name == 'SETGLOBAL':
            glob[k[bx]] = regs[a]
        elif name == 'GETGLOBAL':
            regs[a] = glob.get(k[bx])
        elif name == 'RETURN':
            break
        else:
            raise ValueError(f'opcode {op}')
    return glob


def fmt(v):
    if isinstance(v, str):
        if len(v) == 96 or len(v) == 48 or len(v) == 12 or len(v) == 20:
            floats = struct.unpack(f'>{len(v) // 4}f', v.encode('latin-1'))
            return 'floats ' + ' '.join(f'{x:.4g}' for x in floats)
        if len(v) > 40 or any(ord(ch) < 32 for ch in v):
            return f'<blob {len(v)}>'
        return repr(v)
    return repr(v)


def show(t, path='', depth=0, out=print, max_depth=40):
    for key in sorted(t, key=lambda x: (isinstance(x, str), x)):
        v = t[key]
        p = f'{path}.{key}' if isinstance(key, str) else f'{path}[{int(key)}]'
        if isinstance(v, Table):
            if depth < max_depth:
                show(v, p, depth + 1, out)
        else:
            out(f'{p} = {fmt(v)}')


if __name__ == '__main__':
    if sys.argv[1] == '--file':
        data = open(sys.argv[2], 'rb').read()
    else:
        from arc import blocks
        want = int(sys.argv[2])
        data = next(d for o, d in blocks('game/' + sys.argv[1]) if o == want)
    g = run(load(data))
    show(g)
