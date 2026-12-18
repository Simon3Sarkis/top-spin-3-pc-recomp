"""Generate src/topspin3_shader_prep.inc: how the port builds every shader and pipeline before the
game first draws with it, from the player's own game files.

Top Spin 3 keeps almost all of its shaders precompiled in its .arc archives (D3D containers,
0x102A11xx header; 712 different ones over the 74 archives), loads them by name at boot and while
a match loads, and compiles a few HLSL ones while it runs. A new player's shader cache is empty, so
without help each one is translated and its pipeline built at its first draw (held-back frames).

This tool reads test runs (each with --ts3_shader_probe_dump and its own --cache_root) and
work/arc_shaders.tsv (tools/arc_shaders.py), and writes the recipe:

- for each shader in the runs' caches: where its container is (archive, block, offset in the
  block; or its address in default.xex for D3D's own shaders), the words D3D rewrites before the GPU
  sees it (vertex fetch instructions, set from each model's vertex layout), the hashes of both;
  shaders the game compiles while running have no file: the hook on D3D's create-shader gives them;
- every pipeline description the runs recorded (render states and shader hashes), in first-use
  order.

At start (src/topspin3_shader_prep.cpp) the port rebuilds the missing shaders from the player's
files into the cache, checks each against its hash and adds the pipelines; the SDK then builds them
all before the game starts. No microcode or game file goes into the output.

Usage: python tools/make_shader_prep.py <xex image .bin> <run>...
A <run> is "<cache folder>=<container dump>"; every run's 545407FF.xsh and 545407FF.fsi.vk.xpso
under <cache folder>/shaders/shareable are merged.
"""
import os
import struct
import sys

import xxhash

sys.path.insert(0, os.path.dirname(__file__))
from containers import read_dump  # noqa: E402
from shader_cache import read_xsh  # noqa: E402

TITLE = '545407FF'
XEX_BASE = 0x82000000
PIPELINE_RECORD = 68  # PipelineStoredDescription: description hash (8) + PipelineDescription (60)
MAX_PATCHED_FRACTION = 0.4  # more rewritten words than this: not the same shader


def h64(b):
    return xxhash.xxh3_64_intdigest(b)


def archive_sources():
    """Microcode of every shader container in the game's archives (work/arc_shaders.tsv) ->
    type (0 vertex, 1 pixel), read from game/ the way the port reads them at start."""
    import zlib
    out = {}
    rows = [line.rstrip('\n').split('\t') for line in open('work/arc_shaders.tsv')]
    blocks = {}
    for arc_name, z, off, t, n, h in rows:
        blocks.setdefault((arc_name, int(z)), []).append(int(off))
    files = {}
    for (arc_name, z), offs in blocks.items():
        m = files.setdefault(arc_name, open(os.path.join('game', arc_name), 'rb').read())
        n, chunk, last, total = struct.unpack_from('>4I', m, z + 8)
        hdr = struct.unpack_from('>I', m, z + 36)[0]
        if m[z:z + 8] == b'PAM-NIL\0':
            data = m[z + hdr:z + hdr + total]
        else:
            ends = struct.unpack_from('>%dI' % (n - 1), m, z + 40) if n > 1 else ()
            data = b''
            for i in range(n):
                st = z + (ends[i - 1] if i else hdr)
                en = z + ends[i] if i + 1 < n else min(st + chunk + 4096, len(m))
                data += zlib.decompressobj().decompress(m[st:en])[:chunk if i + 1 < n else last]
        for off in offs:
            c = data[off:]
            magic, prog = struct.unpack_from('>II', c, 0)
            info = struct.unpack_from('>I', c, 24)[0]
            o, size = struct.unpack_from('>II', c, info)
            # Container: 0x102A1101 vertex, 0x102A1100 pixel; the cache's type: 0 vertex, 1 pixel.
            out.setdefault(c[prog + o:prog + o + size], 0 if magic & 1 else 1)
    return out


def main():
    xex = open(sys.argv[1], 'rb').read()
    shaders = {}  # final hash -> (type, microcode)
    sources = {}  # source microcode -> type
    pipelines = {}  # description hash -> record
    xpso_header = None
    for run in sys.argv[2:]:
        cache, dump = run.split('=', 1) if '=' in run else (run, None)
        d = os.path.join(cache, 'shaders', 'shareable')
        xsh_header = open(os.path.join(d, TITLE + '.xsh'), 'rb').read(8)
        for h, t, u in read_xsh(os.path.join(d, TITLE + '.xsh')):
            shaders[h] = (t, u)
        x = open(os.path.join(d, TITLE + '.fsi.vk.xpso'), 'rb').read()
        if xpso_header and x[:12] != xpso_header:
            sys.exit(f'{cache}: another pipeline storage version')
        xpso_header = x[:12]
        for p in range(12, len(x) - PIPELINE_RECORD + 1, PIPELINE_RECORD):
            r = x[p:p + PIPELINE_RECORD]
            if h64(r[8:]) == struct.unpack_from('<Q', r)[0]:
                pipelines[struct.unpack_from('<Q', r)[0]] = r
        if dump:
            for _, t, u in read_dump(dump):
                sources.setdefault(u, t)
    # Every container stored in the archives is a possible source too, so runs without a dump
    # (proof runs) add what they met.
    for u, t in archive_sources().items():
        sources.setdefault(u, t)

    # Containers stored in the archives: microcode hash -> first (archive, block, offset).
    # Core.arc and Global.arc first (shared by everything), then the rest by name.
    stored = {}
    rows = [line.split('\t') for line in open('work/arc_shaders.tsv')]
    first = {'Core.arc': 0, 'Global.arc': 1}
    rows.sort(key=lambda r: (first.get(r[0], 2), r[0]))
    for arc_name, block, off, t, n, h in rows:
        stored.setdefault(int(h, 16), (arc_name, int(block), int(off)))
    by_len = {}
    for u, t in sources.items():
        by_len.setdefault((t, len(u)), []).append(u)
    variants = []  # (source hash, final hash, dwords, type, exe address, patches)
    missing = []
    for fh, (t, u) in sorted(shaders.items()):
        n = len(u) // 4
        if u in sources:
            variants.append((h64(u), fh, n, t, 0, []))
            continue
        best = None
        U = struct.unpack('>%dI' % n, u)
        for c in by_len.get((t, len(u)), []):
            C = struct.unpack('>%dI' % n, c)
            diff = [(k, U[k]) for k in range(n) if U[k] != C[k]]
            if best is None or len(diff) < len(best[1]):
                best = (c, diff)
        if best and len(best[1]) <= n * MAX_PATCHED_FRACTION:
            variants.append((h64(best[0]), fh, n, t, 0, best[1]))
            continue
        i = xex.find(u)
        if i >= 0 and i % 4 == 0:
            variants.append((h64(u), fh, n, t, XEX_BASE + i, []))
            continue
        missing.append((fh, t, n))
    have = {v[1] for v in variants}
    kept = []
    dropped = 0
    for dh, r in pipelines.items():  # first-seen order: the GPU code builds them in this order
        vs, ps = struct.unpack_from('<Q', r, 8)[0], struct.unpack_from('<Q', r, 24)[0]
        if vs in have and (not ps or ps in have):
            kept.append(r)
        else:
            dropped += 1

    variants.sort()
    archives = sorted({stored[v[0]][0] for v in variants if v[0] in stored})
    runtime_only = sum(1 for v in variants if v[0] not in stored and not v[4])
    patches = []
    out = ['// Generated by tools/make_shader_prep.py from test runs. Hashes, rewritten vertex fetch',
           '// words and render states only; no microcode.',
           f'// {len(variants)} shaders ({sum(1 for v in variants if v[5])} with rewritten words, '
           f'{sum(1 for v in variants if v[4])} from default.xex), {len(kept)} pipelines.',
           f'// {runtime_only} shaders compiled by the game while it runs (no file).',
           '', 'constexpr const char* kPrepArchives[] = {' +
           ', '.join('"game:\\\\' + a + '"' for a in archives) + '};',
           'constexpr PrepShader kPrepShaders[] = {']
    for src, fh, n, t, addr, diff in variants:
        arc_name, block, off = stored.get(src, (None, 0, 0))
        ai = archives.index(arc_name) if arc_name else -1
        out.append(f'    {{0x{src:016X}ull, 0x{fh:016X}ull, {n}, {t}, 0x{addr:08X}, {ai}, {block}, '
                   f'{off}, {len(patches)}, {len(diff)}}},')
        patches += diff
    out.append('};')
    out.append('constexpr PrepPatch kPrepPatches[] = {')
    for k, val in patches or [(0, 0)]:
        out.append(f'    {{{k}, 0x{val:08X}}},')
    out.append('};')
    out.append('constexpr uint8_t kPrepXshHeader[] = {' + ', '.join(str(b) for b in xsh_header) + '};')
    out.append('constexpr uint8_t kPrepXpsoHeader[] = {' + ', '.join(str(b) for b in xpso_header) + '};')
    out.append(f'constexpr size_t kPrepPipelineCount = {len(kept)};')
    out.append('alignas(8) constexpr uint8_t kPrepPipelines[] = {')
    blob = b''.join(kept)
    for p in range(0, len(blob), 34):
        out.append('    ' + ', '.join(str(b) for b in blob[p:p + 34]) + ',')
    out.append('};')
    path = os.path.join(os.path.dirname(__file__), '..', 'src', 'topspin3_shader_prep.inc')
    open(path, 'w', newline='\n').write('\n'.join(out) + '\n')
    print(f'{len(variants)} shaders ({runtime_only} only from the hook), {len(patches)} rewritten '
          f'words, {len(archives)} archives, {len(kept)} pipelines '
          f'({dropped} left out: a shader with no source); {len(missing)} shaders with no source:',
          ' '.join(f'{h:016X}/{"vp"[t]}{n}' for h, t, n in missing[:10]))


if __name__ == '__main__':
    main()
