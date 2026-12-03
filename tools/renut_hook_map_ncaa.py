#!/usr/bin/env python3
"""NCAA 2014-nx (2026-12-03): where each of Renut's Direct3D hooks lives in NCAA Football 14 (XDK 2.0.21250, D3D9LTCG).

Every hook line in app/src/renut_engine/gpu/d3d/hooks/*.cpp stands at Beautiful Katamari's address. Routes to this
game, strongest first:

  HAND   tools/renut_hook_map_ncaa.txt (`<Katamari sub> <this game's address or -> <evidence>`): wins over everything
  TABLE  the render and sampler state tables (0x83E46C20 x101, 0x83E470E0 x20: {getter, setter, default} per state,
         index for index as Katamari's): SetRenderStateHook<N> and the like
  SIG    an XDK signature lead (tools/xdk_sigmatch.py with the 2.0.5632 and 2.0.6534 tables): a lead, never a place;
         listed with the unplaced hooks for reading

  python -I tools/renut_hook_map_ncaa.py [--leads out/renut_map/sig_*.txt]
Writes out/renut_map/hook_map.json ({"file:line:addr": {target, routes, name}}) and out/renut_map/unplaced.txt.
"""
import argparse
import glob
import json
import os
import re
import struct

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
HOOKS = os.path.join(ROOT, 'app', 'src', 'renut_engine', 'gpu', 'd3d', 'hooks')
MAP = os.path.join(ROOT, 'out', 'renut_map')
IMAGE = os.path.join(ROOT, 'out', 'renut_image.bin')
BASE = 0x82000000
RENDER, RENDER_N = 0x83E46C20, 101
SAMPLER, SAMPLER_N = 0x83E470E0, 20
LINE = re.compile(r'^\s*BANJO_RENUT_(UNHOOKED_)?HOOK(_RAW)?(_SHARED)?\(\s*sub_([0-9A-F]{8})\s*(.*)$')
STATE = re.compile(r'(Set|Get)(Render|Sampler)StateHook<(\d+)>')
NAME = re.compile(r'//\s*(\w+)')


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--leads', default=os.path.join(MAP, 'sig_*.txt'))
    ap.add_argument('--pac-hooks', default=os.path.join(ROOT, '..', 'ref', 'pacman-nx', 'app', 'src', 'renut_engine',
                                                       'gpu', 'd3d', 'hooks'))
    a = ap.parse_args()
    img = open(IMAGE, 'rb').read()

    def word(addr):
        return struct.unpack_from('>I', img, addr - BASE)[0]

    leads = {}
    for path in glob.glob(a.leads):
        for line in open(path, encoding='utf-8', errors='replace'):
            m = re.match(r'(\w+)\s+((?:[0-9A-F]{8}(?:, )?)+)\s+\(a lead', line)
            if m:
                leads.setdefault(m.group(1), set()).update(m.group(2).split(', '))
    hand = {}
    hand_path = os.path.join(ROOT, 'tools', 'renut_hook_map_ncaa.txt')
    if os.path.exists(hand_path):
        for line in open(hand_path, encoding='utf-8'):
            if line.strip() and not line.startswith('#'):
                kat, target, why = line.split(None, 2)
                hand[kat] = (None if target == '-' else target, why.strip())
    # PAC: pacman-nx's hooks (its commit 2632cc76, PAC-MAN CE DX base) carried over by tools/d3d_pair.py's pairs.
    pac = {}
    pairs_path = os.path.join(MAP, 'pac_pairs.json')
    if os.path.exists(pairs_path) and os.path.isdir(a.pac_hooks):
        pairs = json.load(open(pairs_path))
        for fn in glob.glob(os.path.join(a.pac_hooks, '*.cpp')):
            for line in open(fn, encoding='utf-8', errors='replace'):
                m = re.match(r'^\s*BANJO_RENUT_HOOK(?:_RAW)?(?:_SHARED)?\(\s*sub_([0-9A-F]{8}).*Katamari sub_([0-9A-F]{8})',
                             line)
                if m and m.group(1) in pairs:
                    pac[m.group(2)] = (pairs[m.group(1)]['target'], m.group(1), pairs[m.group(1)]['how'])
    hm, unplaced, used = {}, [], {}
    counts = {'TABLE': 0, 'HAND': 0, 'PAC': 0, 'off': 0, 'unplaced': 0}
    disagree = []
    for name in sorted(os.listdir(HOOKS)):
        if not name.endswith('.cpp'):
            continue
        for k, line in enumerate(open(os.path.join(HOOKS, name), encoding='utf-8'), 1):
            m = LINE.match(line)
            if not m:
                continue
            kat, rest = m.group(4), m.group(5)
            code, _, comment = rest.partition('//')
            label = NAME.search('//' + comment)
            label = label.group(1) if label else code.strip()
            target, routes = None, []
            s = STATE.search(code)
            if s:
                kind, table, index = s.group(1), s.group(2), int(s.group(3))
                at, n = (RENDER, RENDER_N) if table == 'Render' else (SAMPLER, SAMPLER_N)
                assert index < n
                target, routes = f'{word(at + 12 * index + (4 if kind == "Set" else 0)):08X}', ['TABLE']
            if kat in pac:
                if not target:
                    target, routes = pac[kat][0], ['PAC']
                elif target == pac[kat][0]:
                    routes.append('PAC')
                else:
                    disagree.append(f'{kat} {label}: table {target}, Pac-Man {pac[kat]}')
            if kat in hand:
                target, why = hand[kat]
                routes = ['HAND' if target else 'off']
            if target and target in used and used[target] != label:
                unplaced.append(f'{kat} {label} {name}:{k}  DUPLICATE of {used[target]} at {target}')
                target, routes = None, []
            if target:
                used[target] = label
                counts[routes[0]] += 1
            elif routes == ['off']:
                counts['off'] += 1
            else:
                counts['unplaced'] += 1
                got = sorted(leads.get(label, ()))
                unplaced.append(f'{kat} {label} {name}:{k} {"(off in Katamari)" if m.group(1) else ""} leads: '
                                f'{", ".join(got[:8]) if got else "none"}{" ..." if len(got) > 8 else ""}')
            hm[f'{name}:{k}:{kat}'] = {'target': target, 'routes': routes, 'name': label}
    os.makedirs(MAP, exist_ok=True)
    json.dump(hm, open(os.path.join(MAP, 'hook_map.json'), 'w'), indent=1)
    open(os.path.join(MAP, 'unplaced.txt'), 'w').write('\n'.join(unplaced) + '\n')
    print(len(hm), 'hook lines:', counts)
    agree = sum(1 for v in hm.values() if v['routes'] == ['TABLE', 'PAC'])
    print(f'Pac-Man route: {len(pac)} hooks carried, {agree} agree with the tables, {len(disagree)} disagree')
    for d in disagree:
        print('  ', d)
    for k, v in hm.items():
        if v['routes'] == ['PAC']:
            kat = k.split(':')[2]
            print(f'  PAC {kat} {v["name"]} -> {v["target"]} (Pac-Man {pac[kat][1]}, {pac[kat][2]})')


if __name__ == '__main__':
    main()
