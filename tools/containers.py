"""Shader containers dumped by --ts3_shader_probe_dump: list of (guest address, type 0=vertex
1=pixel, microcode bytes). Container: BE words; [0] 0x102A1100 | type, [1] program block offset,
[2] its size, [6] offset of a block whose first two words are the microcode offset (inside the
program block) and size."""
import struct


def read_dump(path):
    d = open(path, 'rb').read()
    out = []
    p = 0
    while p < len(d):
        a, n, o, m = struct.unpack_from('<IIII', d, p)
        c = d[p + 16:p + 16 + n]
        p += 16 + n + m
        w = struct.unpack_from('>8I', c, 0)
        if w[0] >> 8 != 0x102A11 or not w[6] or w[6] + 8 > len(c):
            continue
        off, size = struct.unpack_from('>II', c, w[6])
        start = w[1] + off
        if start + size > len(c):
            continue
        out.append((a, w[0] & 1 ^ 1, c[start:start + size]))
    return out
