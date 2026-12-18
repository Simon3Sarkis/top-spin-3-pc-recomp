"""Top Spin 3 .arc archives (PAM): iterate the stored files.

Layout seen: a 28-byte header (7 big-endian words), then one block per stored file, each starting
with 'PAM-ZLB\\0' (zlib) or 'PAM-NIL\\0' (stored) and a 36-byte header: u32 1, u16 1, u16 0?,
u32 size, u32 size, ... ; the data starts 44 bytes after the magic. The first block is the archive's
own table. Names are hashed, so blocks are found by their magic, in file order.

    for offset, data in blocks(path): ...
"""
import mmap
import struct
import zlib

MAGICS = (b'PAM-ZLB\0', b'PAM-NIL\0')


def blocks(path, with_table=False):
    """Yields (offset, data) per stored file. A block header (after the 8-byte magic), big-endian:
    chunk count, chunk size (65536), last chunk size, total size, 3 words (hashes?), header size
    (from the magic: 36 + 8 per chunk), then per-chunk words. Each chunk is its own zlib stream."""
    with open(path, 'rb') as f:
        m = mmap.mmap(f.fileno(), 0, access=mmap.ACCESS_READ)
        pos = 28
        first = True
        while True:
            z = m.find(b'PAM-', pos)
            if z < 0:
                break
            magic = m[z:z + 8]
            if magic not in MAGICS:
                pos = z + 4
                continue
            n, chunk, last, total = struct.unpack_from('>IIII', m, z + 8)
            hdr = struct.unpack_from('>I', m, z + 36)[0]
            start = z + hdr
            if magic == b'PAM-NIL\0':
                data = bytes(m[start:start + total])
                end = start + total
            else:
                out = []
                p = start
                ok = True
                for _ in range(n):
                    d = zlib.decompressobj()
                    window = m[p:p + chunk + 4096]
                    try:
                        out.append(d.decompress(window))
                    except zlib.error:
                        ok = False
                        break
                    p += len(window) - len(d.unused_data)
                if not ok:
                    pos = z + 8
                    continue
                data = b''.join(out)
                end = p
            if not first or with_table:
                yield z, data
            first = False
            pos = max(end, z + 8)
        m.close()
