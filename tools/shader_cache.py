"""Read the SDK's shader store (<title>.xsh): list of (hash, type 0=vertex 1=pixel, microcode as
big-endian bytes, as the game holds it)."""
import struct


def read_xsh(path):
    d = open(path, 'rb').read()
    assert d[:4] == b'XESH'
    out = []
    p = 8
    while p + 12 <= len(d):
        h, w = struct.unpack_from('<QI', d, p)
        n = w & 0x7FFFFFFF
        words = struct.unpack_from('<%dI' % n, d, p + 12)
        out.append((h, w >> 31, struct.pack('>%dI' % n, *words)))
        p += 12 + 4 * n
    return out
