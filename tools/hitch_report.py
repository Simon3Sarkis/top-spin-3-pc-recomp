"""Shader/pipeline hitch report for a run log: hitch_report.py <run> [<run>...]
Counts first-use shader translations and pipeline builds, frames held back for a pipeline, and the
2 s frame-stats windows with a frame over 2x the 60 FPS target (33.3 ms)."""
import re, sys
for run in sys.argv[1:]:
    t = open(f'work/runs/{run}.log', encoding='utf-8', errors='replace').read()
    held = len(re.findall(r'frame held back', t))
    builds = len(re.findall(r'\[first use\] (background pipeline|pipeline created|placeholder pipeline)', t))
    trans = len(re.findall(r'\[first use\] shader translation', t))
    early_late = len(re.findall(r'early pipeline not ready', t))
    prep = re.findall(r'\[shader prep\] .*?\((\d+) so far\), \d+ pipelines queued \((\d+) so far\), (\d+) waiting', t)
    stored = re.findall(r'Created (\d+) graphics pipelines from Vulkan storage', t)
    late = [int(x) for x in re.findall(r'>33ms (\d+)', t)]
    worst = [float(x) for x in re.findall(r'worst ([0-9.]+) ms', t)]
    hitches = [float(x) for x in re.findall(r'\[hitch\] ([0-9.]+) ms frame', t)]
    print(f'{run}: stored pipelines at start {stored or 0}; first-use builds >=5 ms {builds}, '
          f'translations >=5 ms {trans}, held frames {held}; frames >33 ms {sum(late)} in '
          f'{sum(1 for x in late if x)} of {len(late)} windows; worst {max(worst):.1f} ms; '
          f'[hitch] frames {len(hitches)} (sum {sum(hitches):.0f} ms); early pipelines late {early_late}; '
          f'prepared (shaders, pipelines, still waiting) {prep[-1] if prep else None}')
