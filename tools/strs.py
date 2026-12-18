"""ASCII strings with their guest address: strs.py <bin> [base] [minlen]"""
import re, sys
d = open(sys.argv[1], 'rb').read(); base = int(sys.argv[2], 16) if len(sys.argv) > 2 else 0x82000000
n = int(sys.argv[3]) if len(sys.argv) > 3 else 5
for m in re.finditer(rb'[\x20-\x7e]{%d,}' % n, d):
    print(f"{base + m.start():08X} {m.group().decode()}")
