"""Shader proof report: proof_report.py <run>...  (logs in work/runs/<run>.log)

Per run: pipelines built at their first draw ([first use] pipeline N, needs
--log_first_use_pipelines), frames held back, and hitches: frames over twice the frame time the
game runs at there (60 FPS parts: over 33.4 ms; parts the game itself runs at 30, like close-ups:
over 66.7 ms). A frame of up to 40 ms spent mostly waiting for the vblank is the game's own 30 FPS
(it waits two vblanks), not a hitch; otherwise the rate comes from the 2-second [frame stats] window.
Needs --log_hitch_ms=34. Each hitch gets the place (the last input-script snap before it) and what
the frame's time went to (the [hitch] breakdown)."""
import re, sys, collections
from datetime import datetime

T = re.compile(r'^\[(\d{4}-\d\d-\d\d \d\d:\d\d:\d\d\.\d+)\]')
def ts(line):
    m = T.match(line)
    return datetime.strptime(m.group(1), '%Y-%m-%d %H:%M:%S.%f').timestamp() if m else None

def report(run, verbose):
    lines = open(f'work/runs/{run}.log', encoding='utf-8', errors='replace').read().splitlines()
    first_use = held = 0
    hitches = []      # (time, ms, place, breakdown)
    windows = []      # (end time, fps)
    place = 'boot'
    for line in lines:
        if 'input_script: snap ' in line and '->' in line:
            place = line.split('input_script: snap ')[1].split(' ->')[0]
        elif '[first use] pipeline ' in line and 'built at its first draw' in line:
            first_use += 1
        elif '[first use] frame held back' in line:
            held += 1
        elif '[hitch] ' in line:
            m = re.search(r'\[hitch\] ([\d.]+) ms frame(?:: (.*))?', line)
            hitches.append((ts(line), float(m.group(1)), place, m.group(2) or ''))
        elif '[frame stats] ' in line:
            m = re.search(r'\[frame stats\] ([\d.]+) fps', line)
            windows.append((ts(line), float(m.group(1))))
    def rate_at(t):
        for end, fps in windows:
            if end >= t:
                return fps
        return 60.0
    real = []
    own_30 = 0
    for t, ms, pl, br in hitches:
        fps = rate_at(t)
        m = re.search(r'wait_reg_mem ([\d.]+)', br)
        vblank_wait = float(m.group(1)) if m else 0.0
        # A frame of two vblanks whose time went to waiting for the vblank: the game's own 30 FPS
        # (close-ups, replays, some menus), not a hitch. Over 66.7 ms is a hitch everywhere.
        if ms <= 40.0 and vblank_wait >= 0.6 * ms:
            own_30 += 1
            continue
        limit = 66.7 if fps < 45 else 33.4
        if ms > limit:
            real.append((t, ms, pl, br, fps))
    causes = collections.Counter()
    for t, ms, pl, br, fps in real:
        parts = dict((k.strip(), float(v)) for k, v in re.findall(r'([a-z_ ]+?) ([\d.]+)(?:,| ms|$)', br.split('[')[0]))
        top = max(parts, key=parts.get) if parts else '?'
        causes[top] += 1
    print(f'{run}: first-use pipeline builds {first_use}, held frames {held}, hitches {len(real)} '
          f'(sum {sum(r[1] for r in real):.0f} ms, worst {max([r[1] for r in real] or [0]):.0f} ms); '
          f'largest part: {dict(causes)}; frames at the game\'s own 30 FPS left out: {own_30}')
    if verbose:
        for t, ms, pl, br, fps in real:
            print(f'   {ms:6.1f} ms at {pl} (window {fps:.0f} fps): {br}')

if __name__ == '__main__':
    v = '-v' in sys.argv
    for run in [a for a in sys.argv[1:] if a != '-v']:
        report(run, v)
