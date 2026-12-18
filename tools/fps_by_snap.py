"""Frame rate around each snap of a run: fps_by_snap.py <run>
Reads work/runs/<run>.log: the input-script snap lines (with their wall time) and the 2 s
[frame stats] lines; prints each snap with the fps of the window that contains it."""
import re, sys
from datetime import datetime
run = sys.argv[1]
stats, snaps = [], []
for line in open(f'work/runs/{run}.log', encoding='utf-8', errors='replace'):
    m = re.match(r'\[([0-9-]+ [0-9:.]+)\]', line)
    if not m:
        continue
    t = datetime.strptime(m[1], '%Y-%m-%d %H:%M:%S.%f').timestamp()
    f = re.search(r'\[frame stats\] ([0-9.]+) fps, avg [0-9.]+ ms, worst ([0-9.]+) ms', line)
    if f:
        stats.append((t, float(f[1]), float(f[2])))
    s = re.search(r'input_script: snap (\S+) ->', line)
    if s:
        snaps.append((t, s[1]))
for t, name in snaps:
    w = next(((fps, worst) for ts, fps, worst in stats if ts >= t), None)
    print(f'{name} {w[0]:5.1f} fps worst {w[1]:6.1f} ms' if w else f'{name} -')
