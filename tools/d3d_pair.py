#!/usr/bin/env python3
"""NCAA 2014-nx (2026-12-03): pairs a reference game's functions with this game's by shape and call sites, to move
Renut's Direct3D hooks from a port whose addresses are known. Adapted from pacman-nx's tools/d3d_propagate.py
(GPL-3.0; bangaio-nx's, from nights-nx's), with the reference and the target given on the command line.

  seeds   the render / sampler state tables ({getter, setter, default} rows, paired row by row where the defaults
          are equal), and functions whose shape (opcodes and registers, no immediates) is unique in both images;
  calls   for a paired function whose token sequences align (difflib over the tokens), each aligned `bl` pairs its
          two targets; to a fixpoint. A reference function paired two ways by calls is a conflict and dropped.

  python -I tools/d3d_pair.py --ref-image <img> --ref-gen <dir> --ref-code 820F0000,82458B7C
         --ref-tables 8246A250,8246A710 [--out out/renut_map/pac_pairs.json]
Writes {reference: {target, how}}. A pair is a lead to be read, not a proof.
"""
import argparse
import difflib
import glob
import hashlib
import json
import os
import re
import struct
from collections import Counter

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
BASE = 0x82000000
MAX_INSNS = 3000
TGT_CODE = (0x82440000, 0x83DB1BFC)
TGT_TABLES = (0x83E46C20, 0x83E470E0)


def starts_of(gen):
    s = set()
    for path in glob.glob(os.path.join(gen, '*_recomp.*.cpp')):
        with open(path, errors='replace') as f:
            for line in f:
                m = re.match(r'DEFINE_REX_FUNC\(sub_([0-9A-F]+)\)', line)
                if m:
                    s.add(int(m.group(1), 16))
    return sorted(s)


def token(x):
    op = x >> 26
    rd, ra, rb = (x >> 21) & 31, (x >> 16) & 31, (x >> 11) & 31
    if op in (16, 18):
        return (op, x & 1, rd if op == 16 else 0, ra if op == 16 else 0)
    if op in (19, 31, 63):
        return (op, (x >> 1) & 0x3FF, rd, ra, rb)
    if op == 59:
        return (op, (x >> 1) & 0x1F, rd, ra, rb)
    if op == 30:
        return (op, (x >> 2) & 7, rd, ra)
    if op == 4:
        return (op, x & 0x7FF, rd)
    return (op, rd, ra)


class Img:
    def __init__(self, path, starts, lo, hi):
        self.b = open(path, 'rb').read()
        self.starts = [s for s in starts if lo <= s < hi]
        self.f = {}
        self.hash = {}
        for i, s in enumerate(self.starts):
            e = self.starts[i + 1] if i + 1 < len(self.starts) else s + 256
            n = max(0, min((e - s) // 4, MAX_INSNS, (len(self.b) - (s - BASE)) // 4))
            words = struct.unpack_from('>%dI' % n, self.b, s - BASE)
            self.f[s] = words
            self.hash[s] = hashlib.sha1(repr([token(w) for w in words]).encode()).digest()

    def tokens(self, s):
        return [token(w) for w in self.f[s]]

    def calls(self, s):
        """{index: target} of the bl instructions of function s."""
        out = {}
        for k, w in enumerate(self.f[s]):
            if w >> 26 == 18 and w & 1:
                d = w & 0x03FFFFFC
                if d & 0x02000000:
                    d -= 0x04000000
                out[k] = (s + 4 * k + d) & 0xFFFFFFFF
        return out


def hexpair(s):
    return tuple(int(v, 16) for v in s.split(','))


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--ref-image', required=True)
    ap.add_argument('--ref-gen', required=True)
    ap.add_argument('--ref-code', type=hexpair, required=True)
    ap.add_argument('--ref-tables', type=hexpair, required=True)
    ap.add_argument('--min-ratio', type=float, default=0.6)
    ap.add_argument('--out', default=os.path.join(ROOT, 'out', 'renut_map', 'pac_pairs.json'))
    a = ap.parse_args()
    P = Img(a.ref_image, starts_of(a.ref_gen), *a.ref_code)
    N = Img(os.path.join(ROOT, 'out', 'renut_image.bin'), starts_of(os.path.join(ROOT, 'app', 'generated')), *TGT_CODE)
    pairs, how = {}, {}
    for ref, tgt, rows in zip(a.ref_tables, TGT_TABLES, (101, 20)):
        for i in range(rows):
            pr = struct.unpack_from('>3I', P.b, ref - BASE + 12 * i)
            nr = struct.unpack_from('>3I', N.b, tgt - BASE + 12 * i)
            if pr[2] != nr[2]:
                print('table', hex(ref), 'row', i, 'defaults differ', hex(pr[2]), hex(nr[2]))
                continue
            for c in range(2):
                if pr[c] and nr[c]:
                    pairs[pr[c]] = nr[c]
                    how[pr[c]] = f'table row {i} col {c}'
    ph, nh = Counter(P.hash.values()), Counter(N.hash.values())
    nby = {h: s for s, h in N.hash.items()}
    for s, h in P.hash.items():
        if s not in pairs and ph[h] == 1 and nh.get(h) == 1 and len(P.f[s]) >= 8:
            pairs[s] = nby[h]
            how[s] = 'unique shape'
    conflicts, done = set(), set()
    changed = True
    while changed:
        changed = False
        for p in list(pairs):
            n = pairs.get(p)
            if p in done or p not in P.f or n not in N.f:
                continue
            done.add(p)
            pc, nc = P.calls(p), N.calls(n)
            if not pc or not nc:
                continue
            if P.hash[p] == N.hash[n]:
                idx = [(k, k) for k in pc]
            else:
                sm = difflib.SequenceMatcher(None, P.tokens(p), N.tokens(n), autojunk=False)
                if sm.ratio() < a.min_ratio:
                    continue
                idx = []
                for tag, i1, i2, j1, j2 in sm.get_opcodes():
                    if tag == 'equal' or (tag == 'replace' and i2 - i1 == j2 - j1):
                        idx += [(i1 + k, j1 + k) for k in range(i2 - i1) if i1 + k in pc]
            for i, j in idx:
                if j not in nc:
                    continue
                tp, tn = pc[i], nc[j]
                if tp in conflicts:
                    continue
                if tp in pairs:
                    if pairs[tp] != tn and how[tp].startswith('call'):
                        conflicts.add(tp)
                        pairs.pop(tp)
                    continue
                pairs[tp] = tn
                how[tp] = f'call at +{4 * i:#x} of {p:08X}->{n:08X}'
                changed = True
    os.makedirs(os.path.dirname(a.out), exist_ok=True)
    json.dump({f'{k:08X}': {'target': f'{v:08X}', 'how': how[k]} for k, v in sorted(pairs.items())},
              open(a.out, 'w'), indent=1)
    print('pairs', len(pairs), 'conflicts', len(conflicts), dict(Counter(h.split(' ')[0] for h in how.values())))


if __name__ == '__main__':
    main()
