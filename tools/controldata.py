"""Parse a Top Spin 3 scene's ControlData blob (the .sceneData chunk's SceneData.ControlData string):
u32 total entries, u32 top-level entries, then a tree; each entry: u32 name length, the name padded
to 4 (a NUL only if there is room), u32 control id (the .scene's Controls[name] value; FFFFFFFF =
none), u32 flags, u16 node number (SceneData.Graph NodeNumber) + u16 template child (FFFF = the node
itself; FFFFFFFF for a component such as Interaction), then u32 extra only when the template child
is set, then u32 child count.
controldata.py <blob file> [name]: print the tree (or the entry named and its children)."""
import struct, sys


def parse(b):
    total, top = struct.unpack_from('>II', b, 0)
    pos = 8

    def entry():
        nonlocal pos
        n = struct.unpack_from('>I', b, pos)[0]
        name = b[pos + 4:pos + 4 + n].decode()
        pos += 4 + ((n + 3) & ~3)
        cid, flags, node, sub = struct.unpack_from('>IIHH', b, pos)
        pos += 12
        extra = None
        if sub != 0xFFFF:
            extra = struct.unpack_from('>I', b, pos)[0]
            pos += 4
        count = struct.unpack_from('>I', b, pos)[0]
        pos += 4
        kids = [entry() for _ in range(count)]
        return dict(name=name, id=cid, flags=flags, node=node, sub=sub, extra=extra, kids=kids)

    roots = [entry() for _ in range(top)]
    return total, roots, pos


def show(e, depth=0):
    cid = '-' if e['id'] == 0xFFFFFFFF else e['id']
    print(f"{'  ' * depth}{e['name']} id={cid} flags={e['flags']:08X} node={e['node']} sub={e['sub']} "
          f"extra={'-' if e['extra'] is None else format(e['extra'], '08X')} kids={len(e['kids'])}")
    for k in e['kids']:
        show(k, depth + 1)


def count(es):
    return sum(1 + count(e['kids']) for e in es)


if __name__ == '__main__':
    b = open(sys.argv[1], 'rb').read()
    total, roots, end = parse(b)
    print(f'total {total} (counted {count(roots)}), top {len(roots)}, parsed {end} of {len(b)} bytes')
    for r in roots:
        if len(sys.argv) < 3 or r['name'] == sys.argv[2]:
            show(r)
