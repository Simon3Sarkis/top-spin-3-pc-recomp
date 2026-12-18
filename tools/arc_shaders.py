"""Shader containers stored in the game's archives (precompiled .pso, 0x102A11xx header):
arc_shaders.py [archives...] -> work/arc_shaders.tsv: archive, block offset, offset in block, type,
dwords, XXH3 of the microcode (same layout as tools/containers.py)."""
import glob, os, re, struct, sys
import xxhash
sys.path.insert(0, os.path.dirname(__file__))
from arc import blocks

paths = sys.argv[1:] or sorted(glob.glob('game/*.arc'))
out = open('work/arc_shaders.tsv', 'w')
total = 0
for path in paths:
    n = 0
    for off, data in blocks(path):
        for m in re.finditer(rb'\x10\x2a\x11[\x00\x01]', data):
            j = m.start()
            if j % 4 or j + 32 > len(data):
                continue
            w = struct.unpack_from('>8I', data, j)
            if not w[6] or w[1] > 0x100000 or j + w[6] + 8 > len(data):
                continue
            uoff, size = struct.unpack_from('>II', data, j + w[6])
            s = j + w[1] + uoff
            if not size or size % 4 or size > 0x40000 or s + size > len(data):
                continue
            u = data[s:s + size]
            out.write(f'{os.path.basename(path)}\t{off}\t{j}\t{(w[0] & 1) ^ 1}\t{size // 4}\t'
                      f'{xxhash.xxh3_64_intdigest(u):016X}\n')
            n += 1
    total += n
    if n:
        print(os.path.basename(path), n, flush=True)
print('total', total)
