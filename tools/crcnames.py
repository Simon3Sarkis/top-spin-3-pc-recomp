"""CRC32 -> name dictionary for the game's hashed names (sub_828DD3C8 = plain CRC32).

crcnames.py            rebuild work/crcnames.tsv from every identifier-like string in the exe and in the
                       archives listed below (the file stays in work/, which is not in the repository)
crcnames.py <hex>...   look hashes up
"""
import os
import re
import sys
import zlib

OUT = 'work/crcnames.tsv'


def load():
    names = {}
    if os.path.exists(OUT):
        for l in open(OUT, encoding='latin-1'):
            h, n = l.rstrip('\n').split('\t', 1)
            names[int(h, 16)] = n
    return names


def build():
    sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
    import arc
    words = set()

    def feed(b):
        for m in re.finditer(rb'[\x20-\x7e]{3,120}', b):
            s = m.group()
            words.add(s)
            for w in re.findall(rb'[A-Za-z_][A-Za-z0-9_\-]{1,60}', s):
                words.add(w)
            for w in re.split(rb'[/:|.\\ "=\[\]@<>,;()\']+', s):
                if w:
                    words.add(w)

    feed(open('work/xexdump/default_82000000_00D30000.bin', 'rb').read())
    for a in ('Core', 'Global', 'Exhibition', 'GameplayEOP', 'CutScenes'):
        for _, d in arc.blocks(f'game/{a}.arc'):
            if len(d) < 3_000_000:
                feed(d)
    with open(OUT, 'w', encoding='latin-1', newline='\n') as f:
        for w in sorted(words, key=lambda w: (len(w), w)):
            f.write(f'{zlib.crc32(w):08X}\t{w.decode("latin-1")}\n')
    print(len(words), 'names')


if __name__ == '__main__':
    if len(sys.argv) == 1:
        build()
    else:
        n = load()
        for a in sys.argv[1:]:
            print(a, n.get(int(a, 16), '?'))
