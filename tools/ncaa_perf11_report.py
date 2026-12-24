"""Summarize a selected live interval, including Build 11's call-site costs."""
from collections import Counter
from pathlib import Path
import argparse
import re
from ncaa_pacing_report import windows, report

def summarize(log,first,last):
    rows=list(windows(log))[first-1:last]
    if first<1 or not rows or len(rows)!=last-first+1:
        raise ValueError("Invalid report range")
    print(report(rows))
    print("Windows with both >=99% game speed and >=50 FPS:",
          sum(r["sim_s"] >= .99*r["wall_s"] and (r["fps"] or 0)>=50 for r in rows),"/",len(rows))
    frames=sum(r["swaps_after_first_update"] for r in rows)
    steps=sum(r["process"] for r in rows)
    if not frames or not steps: raise ValueError("No live play")
    site_ms=Counter()
    calls=Counter()
    targets={}
    totals=Counter()
    window=0
    for line in log.open(encoding="utf8",errors="replace"):
        # Draw counters come before the pacing block. Site counters follow it.
        if "game frames (" in line and "render thread busy" in line:window+=1
        if window>last:break
        if window<first:continue
        if "[ncaa12]" in line:
            if m:=re.search(r'kicks after replay (\d+), immediate (\d+)',line):
                totals.update(dict(zip(("replay","immediate"),map(int,m.groups()))))
            if m:=re.search(r'indexed packets (\d+)',line):
                totals["indexed"]+=int(m[1])
        if "[ncaa11]" not in line:continue
        if "site:target:n:ms" in line:
            for i,t,n,v in re.findall(r' (\d+):([0-9a-f]{8}):(\d+):([\d.]+)',line):
                site_ms[int(i)]+=float(v)
                calls[int(i)]+=int(n)
                targets.setdefault(int(i),set()).add(t)
        if m:=re.search(r'compact packets (\d+), GPU upload bytes saved (\d+), indexed packets (\d+)',line):
            totals.update(dict(zip(("compact","saved","indexed"),map(int,m.groups()))))
        if m:=re.search(r'priority released/restored (\d+)/(\d+)',line):
            totals.update(dict(zip(("released","restored"),map(int,m.groups()))))
    if not totals:return
    if "replay" in totals:
        print(f'Per swap: kicks after replay {totals["replay"]/frames:.2f}, immediate {totals["immediate"]/frames:.2f}, '
              f'{totals["indexed"]/frames:.1f} fused index binds')
    else:
        print("Priority releases and restores",totals["released"],totals["restored"])
        print(f'Per swap: {totals["compact"]/frames:.1f} compact packets, '
          f'{totals["saved"]/frames:.0f} upload bytes saved, {totals["indexed"]/frames:.1f} fused index binds')
    print("Inclusive child times in ms, including waits. Targets are the last observed in each report.")
    for name,base,den in [("82B656B0 per sim process",0,steps),("8250F7D0 per swap",64,frames)]:
        print(name)
        if not any(base<=i<base+64 for i in site_ms): print("No call-site data recorded")
        for i,t in site_ms.most_common():
            if base<=i<base+64 and t/den>=.01:
                print(f'{i:3} {t/den:8.3f} ms {calls[i]:8} calls',','.join(sorted(targets[i])))
if __name__=="__main__":
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('log',type=Path)
    p.add_argument('first',type=int)
    p.add_argument('last',type=int)
    a=p.parse_args()
    summarize(a.log,a.first,a.last)
