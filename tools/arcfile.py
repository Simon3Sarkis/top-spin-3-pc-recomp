"""Files of a Top Spin 3 .arc by name.

The archive's table is (CRC32 of the path, offset, size) triples; the path is hashed in lower case with
forward slashes and a leading one ("/media/binddata/gamedb/gamedb.bin"). Offsets count from h[0] + 4.

arcfile.py <archive> list                  entries whose path is known from the exe's and archives' strings
arcfile.py <archive> get <path> <out file> write one file (into work/, never into the repository)
"""
import os
import re
import struct
import sys
import zlib

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import arc  # noqa: E402


def key(path):
    p = path.replace('\\', '/').lower()
    p = p.split(':', 1)[-1]
    return zlib.crc32(('/' + p.lstrip('/')).encode())


def table(path):
    with open(path, 'rb') as f:
        h = struct.unpack('>7I', f.read(28))
        raw = f.read(8 + h[2] * 12)
    return h, {a: (b, c) for a, b, c in (struct.unpack_from('>3I', raw, 8 + 12 * i) for i in range(h[2]))}


def files(path):
    """{hash: data} for the whole archive (read once)."""
    h, t = table(path)
    by_off = {b + h[0] + 4: k for k, (b, _) in t.items()}
    return {by_off[o]: d for o, d in arc.blocks(path, with_table=True) if o in by_off}


def known_paths():
    out = {}
    for l in open('work/crcnames.tsv', encoding='latin-1'):
        n = l.rstrip('\n').split('\t', 1)[1]
        if re.fullmatch(r'[\w:\\/ .\-]+\.\w{2,9}', n) and ('\\' in n or '/' in n):
            out[key(n)] = n
    return out


if __name__ == '__main__':
    a, cmd = sys.argv[1:3]
    if cmd == 'list':
        k = known_paths()
        h, t = table(a)
        for x, (o, s) in sorted(t.items(), key=lambda e: e[1]):
            if x in k:
                print(f'{x:08X} {o + h[0] + 4:9X} {s:8d} {k[x]}')
        print(sum(x in k for x in t), 'of', len(t), 'named')
    elif cmd == 'get':
        d = files(a)[key(sys.argv[3])]
        open(sys.argv[4], 'wb').write(d)
        print(len(d), 'bytes')
