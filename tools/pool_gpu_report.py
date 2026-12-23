"""Write a CSV row per pacing window. Supply rotated log fragments oldest first."""
import argparse
import csv
from pathlib import Path
import re
import sys


def windows(lines):
    current = {}
    worker = {}
    for line in lines:
        if 'record worker (' in line:
            m = re.search(r'(\d+) lists through it.*?render thread waited ([\d.]+) ms', line)
            worker = dict(zip(('worker_lists', 'drain_ms'), map(float, m.groups()))) if m else {}
        if 'frame pacing (' in line:
            if current:
                yield current
            current = {}
            m = re.search(r'(\d+) game frames, mean ([\d.]+) ms \(([\d.]+) fps\).*?GPU: mean ([\d.]+)', line)
            if m and int(m[1]):
                frames = int(m[1])
                current = dict(frames=frames, ms=m[2], fps=m[3], gpu_ms=m[4])
                for k, v in worker.items():
                    current[k + '_per_frame'] = round(v / frames, 4)
            worker = {}
        if not current:
            continue
        if "frame pacing's bins" in line and '; gpu ' in line:
            bins = re.findall(r'(\d+|over):(\d+)', line.split('; gpu ')[1])
            for k, start in [('gpu_n', 0), ('gpu_ge16_75', 67), ('gpu_ge25', 100)]:
                current[k] = sum(int(n) for b, n in bins if b == 'over' or int(b) >= start)
        if '[ncaa] swap waits' in line:
            for k, v in re.findall(r'(fence|ahead|display|limiter) ([\d.]+)', line):
                current[k + '_ms'] = v
        if '[ncaa] pool ' in line:
            m = re.search(r'pool (swap|other) ~1/128 n (\d+) acquire_us_sum ([\d.]+) held_us_sum ([\d.]+) '
                          r'acquire_ge10us (\d+) max_us ([\d.]+) head ([0-9a-f]+)', line)
            if not m:
                raise ValueError(line)
            prefix = m[1] + '_'
            current[prefix + 'samples'] = m[2]
            current[prefix + 'slow_samples'] = m[5]
            current[prefix + 'max_us'] = m[6]
            current[prefix + 'max_head'] = '0x' + m[7]
            # Estimates are thread time. They overlap and cannot be added to frame time.
            if int(m[2]):
                for k, us in [('acquire', m[3]), ('held', m[4])]:
                    current[prefix + k + '_est_ms_per_frame'] = round(float(us)*128/frames/1000, 4)
        if '[ncaa] GPU by busy' in line:
            header, light, medium, heavy = line.split(' | ')
            current['gpu_excluded'] = int(header.split()[-1])
            for prefix, group in zip(('under_budget', 'to25', 'over25'), (light, medium, heavy)):
                keys = ('n', 'lists', 'busy_ms', 'max_list_ms', 'last_list_ms', 'gap_ms')
                for k, v in zip(keys, group.split(), strict=True):
                    current[prefix + '_' + k] = v
    if current:
        yield current


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('logs', type=Path, nargs='+')
    args = parser.parse_args()
    rows = list(windows(line for path in args.logs for line in path.read_text(errors='replace').splitlines()))
    if not rows:
        parser.error('No pacing reports found')
    fields = dict.fromkeys(k for row in rows for k in row)
    writer = csv.DictWriter(sys.stdout, ['report', *fields], lineterminator='\n')
    writer.writeheader()
    for i, row in enumerate(rows, 1):
        writer.writerow(dict(report=i, **row))


if __name__ == '__main__':
    main()
