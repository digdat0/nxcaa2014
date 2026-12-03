#!/usr/bin/env python3
"""NCAA 2014-nx (2026-12-03): tools/arg_regs_compare.py against PAC-MAN CE DX instead of Katamari (this PC has no
Katamari tree): the argument registers each placed hook's function reads in Pac-Man's tree (XDK 2.0.11164, not LTCG)
and in this game's (XDK 2.0.21250, LTCG). Differences are read by hand.

  python -I tools/arg_regs_pac.py [--pac E:/xbox360/NCAA14/ref]
"""
import argparse
import glob
import json
import os
import re
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import reg_liveness as rl  # noqa: E402
from arg_regs_compare import entry_reads  # noqa: E402

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))


def tree(gen, want):
    out = {}
    for f in glob.glob(os.path.join(gen, '*_recomp.*.cpp')):
        cur = None
        for line in open(f, errors='replace'):
            m = re.match(r'DEFINE_REX_FUNC\(sub_([0-9A-F]+)\)', line)
            if m:
                cur = m.group(1) if m.group(1) in want else None
                if cur:
                    out[cur] = []
                continue
            s = line.strip()
            if cur and s.startswith('// ') and re.match(r'// [a-z]', s):
                out[cur].append(s[3:])
    return out


def names(mask):
    got = [f'r{n}' for n in range(3, 11) if mask & rl.R(n)] + [f'f{n}' for n in range(1, 14) if mask & rl.F(n)]
    return ','.join(got) or '-'


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--ref', default=os.path.join(ROOT, '..', 'ref'))
    a = ap.parse_args()
    hm = json.load(open(os.path.join(ROOT, 'out', 'renut_map', 'hook_map.json')))
    ncaa = {k.split(':')[2]: (v['target'], v['name']) for k, v in hm.items() if v['target']}
    pac = {}
    for fn in glob.glob(os.path.join(a.ref, 'pacman-nx', 'app', 'src', 'renut_engine', 'gpu', 'd3d', 'hooks', '*.cpp')):
        for line in open(fn, encoding='utf-8', errors='replace'):
            m = re.match(r'^\s*BANJO_RENUT_HOOK\w*\(\s*sub_([0-9A-F]{8}).*Katamari sub_([0-9A-F]{8})', line)
            if m:
                pac[m.group(2)] = m.group(1)
    p = tree(os.path.join(a.ref, 'pacman_port', 'app', 'generated'), set(pac.values()))
    n = tree(os.path.join(ROOT, 'app', 'generated'), {t for t, _ in ncaa.values()})
    same, diff, alone = 0, [], []
    for kat, (t, name) in sorted(ncaa.items()):
        if kat not in pac or pac[kat] not in p or t not in n:
            alone.append(f'{name} {t}: reads {names(entry_reads(n[t])) if t in n else "?"}')
            continue
        rp, rn = entry_reads(p[pac[kat]]), entry_reads(n[t])
        if rp == rn:
            same += 1
        else:
            diff.append(f'{name:44} Pac {pac[kat]} reads {names(rp):28} here {t} reads {names(rn)}')
    print(f'{same} the same, {len(diff)} differ, {len(alone)} not in Pac-Man')
    print('\n'.join(diff))
    print('--- no Pac-Man function')
    print('\n'.join(alone))


if __name__ == '__main__':
    main()
