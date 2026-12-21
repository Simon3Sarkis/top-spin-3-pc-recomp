"""Print a Top Spin 3 module file (XBin) as a tree: which engine modules run, in what order.

xbintree.py <file from arcfile.py> [start] [-s]
Format, big-endian, all links relative to the word that holds them:
  module reference   {link to data, type hash, class hash}, in lists {link, count, count}
  CCompositeModule   {name hash, 01000000, 0, FFFFFFFF, link, count, count} + its reference list
  text               a word whose link lands on a NUL-terminated string (mostly paths into the game's
                     databases)
Hashes are CRC32 of names; names come from work/crcnames.tsv.
"""
import os
import re
import struct
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from crcnames import load  # noqa: E402

N = load()
COMPOSITE = 0xE21B0D5D


class X:
    def __init__(self, data):
        self.t = data

    def u(self, p):
        return struct.unpack_from('>I', self.t, p)[0] if 0 <= p <= len(self.t) - 4 else 0

    def s(self, p):
        """string reached from the word at p, if it is one"""
        w = self.u(p)
        a = p + w
        if not (0x40 < w and a < len(self.t)) or (self.t[a - 1] != 0):
            return None
        e = self.t.find(b'\0', a)
        b = self.t[a:e]
        return b.decode() if len(b) >= 3 and re.fullmatch(rb'[\x20-\x7e]+', b) else None

    def name(self, h):
        return N.get(h, '%08X' % h)

    def fields(self, p, end):
        out = []
        while p < end and p < len(self.t):
            w = self.u(p)
            s = self.s(p)
            if s:
                out.append(f'"{s}"')
            elif w in N and w > 0xFFFFFF:
                out.append('#' + N[w])
            elif 0x3A000000 < w < 0x46000000:
                out.append('%g' % struct.unpack('>f', struct.pack('>I', w))[0])
            elif w not in (0, 0xFFFFFFFF, 0xCDCDCDCD):
                out.append('%X' % w)
            p += 4
        return ' '.join(out)

    def tree(self, p, depth=0, seen=None):
        """p: start of a composite's data"""
        seen = seen or set()
        if p in seen:
            return
        seen.add(p)
        lst = p + 0x10
        n = self.u(lst + 4)
        first = lst + self.u(lst)
        if not (0 < n < 400 and n == self.u(lst + 8)):
            print('  ' * depth + '(no list)', self.fields(p, p + 0x1C))
            return
        ref = [(first + 12 * i, self.u(first + 12 * i + 8)) for i in range(n)]
        data = [r + self.u(r) for r, _ in ref]
        for i, ((r, cls), d) in enumerate(zip(ref, data)):
            nxt = min([x for x in data if x > d] or [d + 0x60])
            if cls == COMPOSITE:
                print('  ' * depth + f'{i:2d} [{self.name(self.u(d))}]')
                self.tree(d, depth + 1, seen)
            else:
                print('  ' * depth + f'{i:2d} {self.name(cls)}  @{d:X} {self.fields(d, min(nxt, d + 0x80)) if self.u(r) else ""}'[:420])


if __name__ == '__main__':
    x = X(open(sys.argv[1], 'rb').read())
    x.tree(int(sys.argv[2], 0) if len(sys.argv) > 2 else 0x44)
