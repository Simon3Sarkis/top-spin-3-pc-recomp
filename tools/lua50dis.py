"""Disassemble a Lua 5.0 chunk (big-endian, Top Spin 3's UI scenes), luac -l style.
lua50dis.py <archive> <block offset> [function path, e.g. main.34] | lua50dis.py --file <chunk> [path]
Reads only; prints to stdout."""
import sys
sys.path.insert(0, 'tools')
from lua50 import load

# Top Spin 3's Lua 5.0 has four more opcodes after POW (17-20, not used by the scenes seen), so
# UNM and everything after it sit 4 higher than in stock 5.0 (found from opcode counts: CALL 29).
OPS = ['MOVE', 'LOADK', 'LOADBOOL', 'LOADNIL', 'GETUPVAL', 'GETGLOBAL', 'GETTABLE', 'SETGLOBAL',
       'SETUPVAL', 'SETTABLE', 'NEWTABLE', 'SELF', 'ADD', 'SUB', 'MUL', 'DIV', 'POW', 'X17', 'X18',
       'X19', 'X20', 'UNM', 'NOT', 'CONCAT', 'JMP', 'EQ', 'LT', 'LE', 'TEST', 'CALL', 'TAILCALL',
       'RETURN', 'FORLOOP', 'TFORLOOP', 'TFORPREP', 'SETLIST', 'SETLISTO', 'CLOSE', 'CLOSURE']

MAXSTACK = 250


def rk(f, x):
    if x >= MAXSTACK:
        v = f['k'][x - MAXSTACK]
        return repr(v)
    return f'r{x}'


def dis(f, path, out=print, recurse=True):
    out(f"function {path} (line {f['line']}, {f['params']} params, locals {f['locals']}, upvals {f['upvals']})")
    for pc, ins in enumerate(f['code']):
        op = ins & 0x3F
        c = (ins >> 6) & 0x1FF
        b = (ins >> 15) & 0x1FF
        a = (ins >> 24) & 0xFF
        bx = (ins >> 6) & 0x3FFFF
        sbx = bx - 131071
        name = OPS[op] if op < len(OPS) else f'OP{op}'
        k = f['k']
        if name in ('LOADK',):
            s = f'r{a} = {k[bx]!r}'
        elif name in ('GETGLOBAL',):
            s = f'r{a} = _G[{k[bx]!r}]'
        elif name == 'SETGLOBAL':
            s = f'_G[{k[bx]!r}] = r{a}'
        elif name == 'GETTABLE':
            s = f'r{a} = r{b}[{rk(f, c)}]'
        elif name == 'SETTABLE':
            s = f'r{a}[{rk(f, b)}] = {rk(f, c)}'
        elif name == 'SELF':
            s = f'r{a+1} = r{b}; r{a} = r{b}[{rk(f, c)}]'
        elif name == 'MOVE':
            s = f'r{a} = r{b}'
        elif name == 'GETUPVAL':
            s = f'r{a} = up{b}'
        elif name == 'SETUPVAL':
            s = f'up{b} = r{a}'
        elif name == 'LOADBOOL':
            s = f'r{a} = {bool(b)}' + ('; skip' if c else '')
        elif name == 'LOADNIL':
            s = f'r{a}..r{b} = nil'
        elif name in ('ADD', 'SUB', 'MUL', 'DIV', 'POW'):
            s = f'r{a} = {rk(f, b)} {name} {rk(f, c)}'
        elif name in ('EQ', 'LT', 'LE'):
            s = f'if ({rk(f, b)} {name} {rk(f, c)}) ~= {a} then skip'
        elif name == 'TEST':
            s = f'if r{b} ~= {c} then skip else r{a} = r{b}'
        elif name == 'JMP':
            s = f'goto {pc + 1 + sbx}'
        elif name == 'CALL':
            s = f'r{a}.. = r{a}(args {b - 1 if b else "..."}) results {c - 1 if c else "..."}'
        elif name == 'TAILCALL':
            s = f'return r{a}(args {b - 1 if b else "..."})'
        elif name == 'RETURN':
            s = f'return r{a} count {b - 1 if b else "..."}'
        elif name == 'NEWTABLE':
            s = f'r{a} = {{}}'
        elif name == 'CLOSURE':
            s = f'r{a} = closure {path}.{bx}'
        elif name in ('FORLOOP', 'TFORPREP'):
            s = f'r{a} loop goto {pc + 1 + sbx}'
        elif name == 'CONCAT':
            s = f'r{a} = r{b} .. r{c}'
        else:
            s = f'A={a} B={b} C={c} Bx={bx}'
        out(f'  {pc:4d} {name:9s} {s}')
    if recurse:
        for i, p in enumerate(f['protos']):
            dis(p, f'{path}.{i}', out)


if __name__ == '__main__':
    if sys.argv[1] == '--file':
        data = open(sys.argv[2], 'rb').read()
        rest = sys.argv[3:]
    else:
        from arc import blocks
        want = int(sys.argv[2])
        data = next(d for o, d in blocks('game/' + sys.argv[1]) if o == want)
        rest = sys.argv[3:]
    f = load(data)
    path = 'main'
    if rest:
        for part in rest[0].split('.')[1:]:
            f = f['protos'][int(part)]
        path = rest[0]
    dis(f, path)
