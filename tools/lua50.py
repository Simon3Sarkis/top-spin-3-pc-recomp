"""List a Lua 5.0 chunk (big-endian, as Top Spin 3's UI scenes): functions, their constants and
calls. lua50.py <archive> <block offset> | lua50.py --file <chunk>
Prints names and strings only, for finding how a scene is built; nothing is written."""
import struct, sys
sys.path.insert(0, 'tools')

OPS = ['MOVE', 'LOADK', 'LOADBOOL', 'LOADNIL', 'GETUPVAL', 'GETGLOBAL', 'GETTABLE', 'SETGLOBAL',
       'SETUPVAL', 'SETTABLE', 'NEWTABLE', 'SELF', 'ADD', 'SUB', 'MUL', 'DIV', 'POW', 'UNM', 'NOT',
       'CONCAT', 'JMP', 'EQ', 'LT', 'LE', 'TEST', 'CALL', 'TAILCALL', 'RETURN', 'FORLOOP',
       'TFORLOOP', 'TFORPREP', 'SETLIST', 'SETLISTO', 'CLOSE', 'CLOSURE']


class R:
    def __init__(s, d): s.d, s.p = d, 0
    def b(s): s.p += 1; return s.d[s.p - 1]
    def i(s): s.p += 4; return struct.unpack_from('>i', s.d, s.p - 4)[0]
    def n(s): s.p += 8; return struct.unpack_from('>d', s.d, s.p - 8)[0]
    def s(s):
        n = s.i()
        if not n: return None
        s.p += n; return s.d[s.p - n:s.p - 1].decode('latin-1')


def func(r, depth=0):
    f = {'source': r.s(), 'line': r.i(), 'nups': r.b(), 'params': r.b(), 'vararg': r.b(),
         'stack': r.b()}
    nlines = r.i()
    r.p += 4 * nlines                                 # lines
    f['locals'] = [(r.s(), r.i(), r.i())[0] for _ in range(r.i())]
    f['upvals'] = [r.s() for _ in range(r.i())]
    k = []
    for _ in range(r.i()):
        t = r.b()
        if t == 9:                                    # the game's own type: UTF-16 text
            n = r.i(); r.p += 2 * n
            k.append(r.d[r.p - 2 * n:r.p - 2].decode('utf-16-be', 'replace')); continue
        k.append(r.n() if t == 3 else r.s() if t == 4 else None)
    f['k'] = k
    f['protos'] = [func(r, depth + 1) for _ in range(r.i())]
    ncode = r.i()
    f['code'] = [struct.unpack_from('>I', r.d, r.p + 4 * j)[0] for j in range(ncode)]
    r.p += 4 * len(f['code'])
    return f


def load(d):
    assert d[:5] == b'\x1bLuaP', d[:8]
    r = R(d); r.p = 22
    return func(r)


def show(f, path='main', out=print):
    names = [x for x in f['k'] if isinstance(x, str)]
    out(f"{path}: line {f['line']}, {f['params']} params, locals {f['locals'][:8]}, upvals {f['upvals']}")
    out(f"   strings: {names[:60]}")
    for i, p in enumerate(f['protos']):
        show(p, f'{path}.{i}', out)


if __name__ == '__main__':
    if sys.argv[1] == '--file':
        data = open(sys.argv[2], 'rb').read()
    else:
        from arc import blocks
        want = int(sys.argv[2])
        data = next(d for o, d in blocks('game/' + sys.argv[1]) if o == want)
    show(load(data))
