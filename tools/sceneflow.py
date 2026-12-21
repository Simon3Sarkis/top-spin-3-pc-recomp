"""Prints the actions of a UI scene (the "$SInGame.A4688" ones) as text.

A scene's .scene chunk holds only small Lua steps (__Action_<n>); what a button does is a list of calls in a
separate block of the archive, stored with its words replaced by two-byte references to a word table.
  python tools/sceneflow.py <block file> [name...]
Get the block with tools/arc.py (blocks(); the second one after the scene's .sceneZ, past its key frames).
"""
import re
import struct
import sys


def load(path):
    b = open(path, 'rb').read()
    # Action count, size of the action text, action offsets, word count, word offsets, the text, the words
    # (length-prefixed).
    count, size = struct.unpack_from('>II', b)
    p = 8 + 4 * count
    p += 4 + 4 * struct.unpack_from('>I', b, p)[0] + size
    end = p
    words = []
    while p < len(b):
        n = b[p]
        words.append(b[p + 1:p + 1 + n].decode('latin1'))
        p += 1 + n
    return b, words, end


def text(raw, words):
    out, i = '', 0
    while i < len(raw):
        c = raw[i]
        if c & 0x80 and i + 1 < len(raw):
            k = (c & 0x7F) | raw[i + 1] << 7
            out += words[k] if k < len(words) else '<%d>' % k
            i += 2
        else:
            out += chr(c) if 32 <= c < 127 else ' '  # (step counts and lengths)
            i += 1
    return out


def main():
    b, words, end = load(sys.argv[1])
    want = sys.argv[2:]
    names = [m for m in re.finditer(rb'\x00([\x02-\x40])([A-Za-z_%][A-Za-z0-9_%]+)\x00', b[:end])
             if len(m.group(2)) == m.group(1)[0]]
    for i, m in enumerate(names):
        name = m.group(2).decode()
        if want and not any(re.fullmatch(x, name) for x in want):
            continue
        stop = names[i + 1].start() if i + 1 < len(names) else end
        raw = b[m.end():stop].rstrip(b'\0')
        print('%-28s %s' % (name, ' '.join(text(raw, words).split())))


if __name__ == '__main__':
    main()
