"""Read the SDK's shader store (<title>.xsh): list of (hash, type 0=vertex 1=pixel, microcode bytes).
The store keeps the microcode bytes as the game has them in memory (big-endian words); the hash is
XXH3-64 of those bytes."""
import struct


def read_xsh(path):
    d = open(path, 'rb').read()
    assert d[:4] == b'XESH'
    out = []
    p = 8
    while p + 12 <= len(d):
        h, w = struct.unpack_from('<QI', d, p)
        n = w & 0x7FFFFFFF
        out.append((h, w >> 31, d[p + 12:p + 12 + 4 * n]))
        p += 12 + 4 * n
    return out
