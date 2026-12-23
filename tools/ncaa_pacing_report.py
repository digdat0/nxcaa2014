"""Summarize contiguous in-game pacing windows. No assumed physics tick rate."""
import argparse
from pathlib import Path
import re

def windows(path):
    fps=None
    with path.open(encoding='utf-8',errors='replace') as f:
        for line in f:
            hit=re.search(r'game frames \(([0-9.]+) fps\)',line)
            if hit: fps=float(hit[1])
            if '[ncaa7] wall_s ' not in line: continue
            words=line.split('[ncaa7] ',1)[1].split()
            row={k:float(v) for k,v in zip(words[::2],words[1::2])}
            row['fps']=fps
            yield row
            fps=None

def report(rows):
    def total(key):return sum(r[key] for r in rows)
    wall=total('wall_s')
    if wall<=0: return 'No timed windows'
    swaps=total('swaps_after_first_update')
    return (f"{len(rows)} windows, {wall:.1f}s wall, {total('sim_s'):.2f}s simulation "
            f"({total('sim_s')/wall:.3f}x), {total('updates')/wall:.2f} updates/s, "
            f"{swaps/wall:.2f} swaps/s, {total('no_advance')/max(1,swaps):.1%} without a new tick, "
            f"{total('multi'):.0f} with multiple ticks, {total('extra'):.0f} extra ticks, "
            f"{total('process_ms')/max(total('process'),1):.2f} ms/process, "
            f"{total('boosted'):.0f}/{total('process'):.0f} boosted, "
            f"{total('restore_fail'):.0f} restore failures, {total('invalid'):.0f} excluded deltas")

if __name__=='__main__':
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('log',type=Path)
    parser.add_argument('--first',type=int,default=1,help='first report (1-based)')
    parser.add_argument('--last',type=int,help='last report (inclusive)')
    args=parser.parse_args()
    if args.first<1:parser.error('first must be positive')
    rows=list(windows(args.log))[args.first-1:args.last]
    if not rows:parser.error('no Build 7 reports in range')
    for i,r in enumerate(rows,args.first):
        print(i,report([r]))
    print('Selected reports',report(rows))
    print('Interpret speed only during continuous live play. A swap without a clock increment may still interpolate motion.')
