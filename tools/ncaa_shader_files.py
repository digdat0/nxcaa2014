#!/usr/bin/env python3
"""NCAA 2014-nx (2026-12-03): where the web installer finds the game's shaders in the player's own files (the records
of its tools/make_release.py --records), after katamari-nx's tools/katamari_shader_files.py.

The containers sit in the BGFA archives, whole or inside zlib streams, some streams inside streams
(tools/ncaa_shader_extract.py). Unpacking whole archives in a browser is not needed: this lists few records (file,
offset, stored size, coding, and where each container is in the decoded bytes, with its SHA-256) that together hold every
shader of the dump. Numbers and hashes only, no game data. Codings: "raw", "zlib" (lib/sources.js), and "zlib2" with
"inner": [offset, stored], a stream inside the decoded bytes of a stream.

  python tools/ncaa_shader_files.py --game E:/xbox360/NCAA14/game --wanted out/renut_shader_dump \
      --out out/ncaa_shader_files.json qkl_boot.AST qkl_misc.AST
"""
import argparse
import hashlib
import json
import mmap
import os
import struct
import sys
import zlib

import xxhash

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from ncaa_shader_extract import ZLIB, inflate  # noqa: E402
from renut_shader_dump import find_shader_headers  # noqa: E402


def here(data, wanted):
    out = []
    for h in find_shader_headers(data, aligned=False):
        virt, phys = struct.unpack_from('>II', data, h + 4)
        blob = bytes(data[h:h + virt + phys])
        if len(blob) != virt + phys:
            continue
        kind = 'vs' if struct.unpack_from('>I', blob)[0] & 1 else 'ps'
        name = f'{kind}_{xxhash.xxh3_64_hexdigest(blob)}'
        if name in wanted:
            out.append((name, h, len(blob), hashlib.sha256(blob).hexdigest()))
    return out


def streams(data):
    end = 0
    for m in ZLIB.finditer(data):
        if m.start() < end:
            continue
        out, used = inflate(data, m.start())
        if out is None or len(out) < 16:
            continue
        end = m.start() + used
        yield m.start(), used, out


def records(path, name, wanted):
    """Every possible record of one file: (record, [(shader, at, length, sha256)])."""
    with open(path, 'rb') as h, mmap.mmap(h.fileno(), 0, access=mmap.ACCESS_READ) as data:
        for s, at, length, sha in here(data, wanted):
            yield {'file': name, 'offset': at, 'stored': length, 'size': length, 'codec': 'raw'}, [(s, 0, length, sha)]
        for off, used, out in streams(data):
            found = here(out, wanted)
            if found:
                yield {'file': name, 'offset': off, 'stored': used, 'size': len(out), 'codec': 'zlib'}, found
            for off2, used2, out2 in streams(out):
                found = here(out2, wanted)
                if found:
                    yield ({'file': name, 'offset': off, 'stored': used, 'size': len(out2), 'codec': 'zlib2',
                            'inner': [off2, used2]}, found)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--game', required=True)
    ap.add_argument('--wanted', required=True, help='the folder of every shader of the build (out/renut_shader_dump)')
    ap.add_argument('--out', required=True)
    ap.add_argument('files', nargs='+', help='the files to look in, relative to --game')
    a = ap.parse_args()
    wanted = {n[:-4].lower() for n in os.listdir(a.wanted) if n.endswith('.bin')}
    found = []
    for name in a.files:
        n = len(found)
        found += records(os.path.join(a.game, name), name.replace(os.sep, '/'), wanted)
        print(f'{name}: {len(found) - n} records with a wanted shader', flush=True)
    covered = {c[0] for _, cs in found for c in cs}
    if wanted - covered:
        sys.exit(f'{len(wanted - covered)} of {len(wanted)} shaders are in none of these files')
    # Greedy: the records that cover the most still-missing shaders per stored byte, until none is missing.
    missing = set(wanted)
    chosen = []
    while missing:
        rec, cs = max(found, key=lambda r: len({c[0] for c in r[1]} & missing) / r[0]['stored'])
        new = []
        for shader, at, length, sha in cs:
            if shader in missing:
                missing.discard(shader)
                new.append({'at': at, 'length': length, 'sha256': sha})
        chosen.append(dict(rec, containers=new))
    chosen.sort(key=lambda r: (r['file'], r['offset']))
    with open(a.out, 'w', encoding='utf-8', newline='\n') as f:
        json.dump(chosen, f, separators=(',', ':'))
        f.write('\n')
    codecs = {}
    for r in chosen:
        codecs[r['codec']] = codecs.get(r['codec'], 0) + 1
    print(f'{len(wanted)} shaders in {len(chosen)} records {codecs}, {sum(r["stored"] for r in chosen):,} bytes read '
          f'-> {a.out}')


if __name__ == '__main__':
    main()
