#!/usr/bin/env python3
"""NCAA 2014-nx (2026-12-03): every Xenos shader container in the game's data files, for Renut's shader cache.

The executable holds none. They sit in EA's BGFA archives (qkl_*.AST), nearly all inside zlib streams. This tool scans
each file for containers stored whole and for zlib streams (and zlib streams inside those), and writes each container as
<out>/{vs,ps}_<xxh3_64>.bin, the name Renut looks a shader up by. The scan for containers is renut_shader_dump.py's.

  python tools/ncaa_shader_extract.py --assets E:/xbox360/NCAA14/game --out out/renut_shader_dump
"""
import argparse
import mmap
import multiprocessing
import os
import re
import struct
import zlib

import xxhash

from renut_shader_dump import find_shader_headers

ZLIB = re.compile(rb'\x78[\x01\x5e\x9c\xda]')
MAX_OUT = 1 << 28
CHUNK = 1 << 16


def inflate(data, at):
    """The stream at data[at:] and its compressed length, or (None, 0) where those bytes are not one."""
    d = zlib.decompressobj()
    parts, size, pos = [], 0, at
    try:
        while not d.eof:
            piece = data[pos:pos + CHUNK]
            if not piece:
                return None, 0
            pos += len(piece)
            out = d.decompress(piece, MAX_OUT)
            size += len(out)
            if size >= MAX_OUT or d.unconsumed_tail:
                return None, 0
            parts.append(out)
    except zlib.error:
        return None, 0
    return b''.join(parts), pos - len(d.unused_data) - at


def containers(data, found, stats, depth):
    for h in find_shader_headers(data, aligned=False):
        virt, phys = struct.unpack_from('>II', data, h + 4)
        blob = bytes(data[h:h + virt + phys])
        if len(blob) != virt + phys:
            stats['truncated'] += 1
            continue
        kind = 'vs' if struct.unpack_from('>I', blob)[0] & 1 else 'ps'
        found[f'{kind}_{xxhash.xxh3_64_hexdigest(blob)}.bin'] = blob
    if depth == 2:
        return
    end = 0
    for m in ZLIB.finditer(data):
        if m.start() < end:
            continue
        out, used = inflate(data, m.start())
        if out is None or len(out) < 16:
            continue
        end = m.start() + used
        stats[f'streams at depth {depth + 1}'] = stats.get(f'streams at depth {depth + 1}', 0) + 1
        containers(out, found, stats, depth + 1)


def scan(path):
    found, stats = {}, {'truncated': 0}
    if os.path.getsize(path):
        with open(path, 'rb') as h, mmap.mmap(h.fileno(), 0, access=mmap.ACCESS_READ) as m:
            containers(m, found, stats, 0)
    return path, found, stats


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--assets', required=True)
    ap.add_argument('--out', required=True)
    ap.add_argument('--jobs', type=int, default=4)
    a = ap.parse_args()
    files = [os.path.join(d, f) for d, _, fs in os.walk(a.assets) if '$SystemUpdate' not in d for f in fs]
    files.sort(key=os.path.getsize, reverse=True)
    os.makedirs(a.out, exist_ok=True)
    names = set()
    with multiprocessing.Pool(a.jobs) as pool:
        for path, found, stats in pool.imap_unordered(scan, files):
            fresh = 0
            for name, blob in found.items():
                if name not in names:
                    names.add(name)
                    fresh += 1
                    with open(os.path.join(a.out, name), 'wb') as o:
                        o.write(blob)
            if found:
                print(f'{os.path.relpath(path, a.assets)}: {len(found)} containers ({fresh} new) {stats}', flush=True)
    vs = sum(n.startswith('vs') for n in names)
    print(f'ncaa_shader_extract: {vs} vertex and {len(names) - vs} pixel shader containers from {len(files)} files '
          f'in {a.out}')


if __name__ == '__main__':
    main()
