#!/usr/bin/env python3
"""NCAA 2014-nx (2026-12-03): moves Renut's hook table (app/src/renut_engine/gpu/d3d/hooks/*.cpp, at Beautiful
Katamari's addresses) to NCAA Football 14's, from out/renut_map/hook_map.json (tools/renut_hook_map_ncaa.py). After
pacman-nx's tools/renut_hook_remap_pacman.py.

A placed hook becomes BANJO_RENUT_HOOK... (sub_<this game>, ...) with `// ncaa: Katamari sub_K; routes` in front of the
old comment. One with no place, and every line already unhooked, gets `unlinked_<K>` in place of the address (and
BANJO_RENUT_UNHOOKED_...): the handler compiles, nothing is registered and no address of another game stays in the code.
Two hooks may not take one address: the second is left unhooked and reported. Lines with `ncaa:` are skipped.

  python -I tools/renut_hook_remap_ncaa.py [--dry-run]
"""
import argparse
import json
import os
import re

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
HOOKS = os.path.join(ROOT, 'app', 'src', 'renut_engine', 'gpu', 'd3d', 'hooks')
LINE = re.compile(r'^(\s*)BANJO_RENUT_(UNHOOKED_)?HOOK(_RAW)?(_SHARED)?\(\s*sub_([0-9A-F]{8})(.*)$')


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--dry-run', action='store_true')
    a = ap.parse_args()
    hm = json.load(open(os.path.join(ROOT, 'out', 'renut_map', 'hook_map.json')))
    used, placed, off, dup = {}, 0, 0, []
    for name in sorted(os.listdir(HOOKS)):
        if not name.endswith('.cpp'):
            continue
        path = os.path.join(HOOKS, name)
        text = open(path, encoding='utf-8', newline='').read()
        nl = '\r\n' if '\r\n' in text else '\n'
        lines = text.split(nl)
        for k, line in enumerate(lines):
            m = LINE.match(line)
            if not m or 'ncaa:' in line:
                continue
            indent, was_off, raw, shared, addr, rest = m.groups()
            v = hm.get(f'{name}:{k + 1}:{addr}')
            if v is None:
                raise SystemExit(f'{name}:{k + 1}: not in the hook map (run tools/renut_hook_map_ncaa.py on this tree)')
            target = None if was_off else v['target']
            if target and target in used:
                dup.append(f'{name}:{k + 1} {addr} -> {target}, already {used[target]}')
                target = None
            code, _, comment = rest.partition('//')
            code = code.rstrip()
            suffix = f'{raw or ""}{shared or ""}'
            if target:
                used[target] = f'{name}:{k + 1}'
                head = f'{indent}BANJO_RENUT_HOOK{suffix}(sub_{target}{code}'
                note = f'ncaa: Katamari sub_{addr}; {",".join(v["routes"])}'
                placed += 1
            else:
                if raw and code.endswith('{'):
                    raise SystemExit(f'{name}:{k + 1}: a raw hook body has no place: give it one by hand')
                head = f'{indent}BANJO_RENUT_UNHOOKED_HOOK{suffix}(unlinked_{addr}{code}'
                note = f'ncaa: unhooked, {"as in Katamari" if was_off else "no place found"}'
                off += 1
            lines[k] = f'{head}  // {note}' + (f' |{comment}' if comment.strip() else '')
        if not a.dry_run:
            open(path, 'w', encoding='utf-8', newline='').write(nl.join(lines))
    print(f'{placed} hooks placed, {off} unhooked')
    for d in dup:
        print('  duplicate:', d)


if __name__ == '__main__':
    main()
