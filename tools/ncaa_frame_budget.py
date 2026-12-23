"""Frame budgets from Renut histograms. Does not pair asynchronous GPU and game samples."""
from argparse import ArgumentParser
from pathlib import Path
import re
from statistics import mean, correlation, linear_regression
from math import ceil

def distribution(lines):
    # frame_stats.cpp Hist::Add floors to quarter milliseconds.
    result = []
    for line in lines:
        for token in line.split():
            k, n, *extra = token.split(':')
            if int(n):
                t = float(extra[0])/int(n) if k == 'over' else (int(k)+.5)/4
                result.extend([t]*int(n))
    return sorted(result)

def cut_for(samples, target, floor):
    lo, hi = 0., max(samples)
    for _ in range(30):
        mid = (lo+hi)/2
        if sum(max(floor, ms-mid) for ms in samples) > len(samples)*1000/target:
            lo = mid
        else:
            hi = mid
    return hi

def report(path, start, end):
    text = path.read_text(errors='replace')
    hist = re.findall(r"frame pacing's bins .*?game ([^;]+); render ([^;]+); gpu ([^\r\n]+)", text)
    rows = re.findall(r'\[renut\] [\d.]+ s: (\d+) game frames .*?render thread busy ([\d.]+).*?GPU ([\d.]+).*?; (\d+) draws',text)
    if not (len(hist)==len(rows) and 1<=start<=end<=len(hist)):
        raise ValueError(f'Need aligned reports. Found {len(hist)} histograms and {len(rows)} frame reports')
    sl = slice(start-1,end)
    print(path.name, start, end)
    for name, column in zip(('game','render','gpu'),zip(*hist[sl])):
        samples = distribution(column)
        n = len(samples)
        if not n:
            raise ValueError(f'No {name} samples')
        print(f'{name}: {n} frames, mean {mean(samples):.2f} ms, p90 {samples[ceil(n*.9)-1]:.2f} ms')
        for fps in (55,60):
            budget=1000/fps
            inside=sum(ms<=budget for ms in samples)/n
            print(f'  {fps} Hz: {inside:.1%} inside budget, mean excess across all frames {mean(max(0,ms-budget) for ms in samples):.2f} ms')
        if name=='game':
            print(f'  Flat cut for 55 FPS with 60 FPS cap: {cut_for(samples,55,1000/60):.2f} ms')
        if name=='gpu':
            print(f'  GPU-only ceiling under ideal continuous overlap {1000/mean(samples):.2f} FPS')
    light=[(int(draws)/int(n),float(render)) for n,render,gpu,draws in rows[sl] if float(gpu)<17 and int(n)]
    if len(light)>2 and len(set(x for x,_ in light))>1 and len(set(y for _,y in light))>1:
        x,y=zip(*light)
        print(f'{len(light)} GPU-light windows: render busy vs draw count r={correlation(x,y):.3f}, slope {1000*linear_regression(x,y).slope:.2f} us/draw (association only)')

if __name__=='__main__':
    p=ArgumentParser(description=__doc__)
    p.add_argument('files',type=Path,nargs='+')
    p.add_argument('--start',type=int,default=19)
    p.add_argument('--end',type=int,default=79)
    a=p.parse_args()
    for file in a.files:
        report(file,a.start,a.end)

