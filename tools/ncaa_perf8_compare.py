"""Compare contiguous, user-selected live gameplay windows against Build 7."""
import argparse
from pathlib import Path
import re
from ncaa_pacing_report import windows

def measure(path, start, stop):
    rows=list(windows(path))[start-1:stop]
    if start < 1 or stop < start or len(rows)!=stop-start+1:
        raise ValueError(f'Invalid report range {start}-{stop} for {path}')
    def total(key): return sum(r[key] for r in rows)
    wall=total('wall_s')
    updates=total('updates')
    if not updates or not wall: raise ValueError('No simulation in selected range')
    stats=dict(speed_pct=100*total('sim_s')/wall, updates_per_s=updates/wall,
               swaps_per_s=total('swaps_after_first_update')/wall,
               ms_per_process=total('process_ms')/max(1,total('process')),
               invalid=total('invalid'), restore_fail=total('restore_fail'),
               unboosted=total('process')-total('boosted'))
    sample=[]
    selected=0
    for line in path.open(encoding='utf8', errors='replace'):
        if '[ncaa7] wall_s ' in line: selected+=1
        if start<=selected<=stop and '[ncaa8] sim_core2 ' in line:
            fields=line.split('(sim swap other)')[-1].split()
            job, busy=fields[0].split(':')
            empty, miss=fields[1].split(':')
            sample.append([float(x) for x in (job,busy,empty,miss,fields[2])])
    if sample:
        if len(sample)!=len(rows): raise ValueError('Incomplete Build 8 samples')
        jobs,busy,empty,miss,probes=map(sum,zip(*sample))
        print(f'Sampled simulation assists: {jobs:.0f} productive ({busy:.2f} ms), '
              f'{empty:.0f} empty ({miss:.2f} ms), {probes:.0f} completion probes')
    return stats

if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    for name in ('baseline','candidate'):
        p.add_argument(name,type=Path)
        p.add_argument('--'+name+'-range',nargs=2,metavar=('FIRST','LAST'),type=int,required=True)
    a=p.parse_args()
    b=measure(a.baseline,*a.baseline_range)
    c=measure(a.candidate,*a.candidate_range)
    print('metric                  baseline   candidate      change')
    for k in b:
        print(f'{k:22} {b[k]:9.3f}   {c[k]:9.3f}   {c[k]-b[k]:+9.3f}')
    if c['speed_pct'] < b['speed_pct'] or c['restore_fail'] or c['invalid'] or c['unboosted']:
        print('Review simulation pacing before adopting this build.')
    print('Compare like-for-like live drives. Exclude menus, cutscenes and replays.')
