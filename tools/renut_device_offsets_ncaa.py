#!/usr/bin/env python3
"""NCAA 2014-nx (2026-12-03): Renut's Direct3D device offsets, from Beautiful Katamari's layout (XDK 2.0.5632) to NCAA
Football 14's (XDK 2.0.21250).

Every literal Katamari moved carries N&B's value in its comment: `katamari-nx: X->Y`. The new value comes from X by
pacman-nx's two zone tables (its tools/renut_device_offsets_pacman.py: N&B -> XDK 2.0.11164, and
tools/renut_device_offsets_tu3.py: 11164 -> 21250; GPL-3.0). The named constants of d3d.h and d3d_native.h come out
equal to pacman-nx's 21250 values (checked below), and this game's own code shows 0x6080 / 11016 / 11020 / 24392 /
0x2FD0 / 0x3220 / TileCount 13124 / CommandBuffer 13920.

  python -I tools/renut_device_offsets_ncaa.py [--dry-run] [--list]
Rewrites the annotated literals and the named constants; --list prints the other literals in the moved range, to read.
"""
import argparse
import os
import re

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
GPU = os.path.join(ROOT, 'app', 'src', 'renut_engine', 'gpu')
PAC_ZONES = [(11776, 13192, 168), (13193, 13227, 176), (13228, 13255, 176), (13256, 13443, 180),
             (13444, 13515, 208), (13516, 24063, 212)]
PAC_EXPLICIT = {0x5E00: 0x5F00}
TU3_ZONES = [(0x2A8C, 0x2AC7, 0x80), (0x2AC8, 0x2AFF, 0x84), (0x2B00, 0x2C8F, 0x8C), (0x2C90, 0x2EE7, 0xF8),
             (0x2EE8, 0x2F43, 0x100), (0x2F5E, 0x2F91, 0xE6), (0x2FAC, 0x2FFF, 0xCC), (0x3000, 0x345F, 0xC8),
             (0x3460, 0x4183, 0xC0), (0x4184, 0x552F, 0xC4), (0x5530, 0x5EFF, 0xC8)]
TU3_EXPLICIT = {0x5F00: 0x6080, 0x2F44: 0x2A70, 0x2F92: 0x2A8A, 0x2A88: 0x2B08}
# pacman-nx's d3d.h / d3d_native.h at 21250, by name: what the composition must give.
EXPECT = {
    'kDeviceAllocSize': 0x6080, 'kDeviceOffsetCreationThreadId': 11016, 'kDeviceOffsetIsTitleProcess': 11020,
    'kDeviceOffsetBehaviorFlags': 24392, 'kDeviceOffsetVertexDeclaration': 0x2FD0, 'kDeviceOffsetIndexBuffer': 0x320C,
    'kDeviceOffsetRenderTargets': 0x3210, 'kDeviceOffsetDepthStencil': 0x3220, 'kDeviceOffsetStreamSources': 0x3224,
    'kDeviceOffsetStreamStrides': 0x3268, 'kDeviceOffsetTextures': 0x3278, 'kDeviceOffsetPixelShader': 0x330C,
    'kDeviceOffsetVertexShader': 0x3310, 'kDeviceOffsetPredication': 0x331C, 'kDeviceOffsetCommandBuffer': 13920,
    'kDeviceSnapshotSize': 0x3320, 'kDeviceOffsetVerticesRingEnd': 0x3614, 'kDeviceOffsetSwapCount': 0x4248,
    'kDeviceOffsetFenceTag': 0x2B1C, 'kDeviceOffsetSwapFenceTag': 0x2B30, 'kDeviceOffsetPresentFenceTag': 0x3BF0,
    'kDeviceOffsetSwapFlags': 0x2B3D,
    'FenceCompletion': 0x2B10, 'FenceTag': 0x2B1C, 'CommandBufferTagMask': 0x2B20, 'TilePredication': 0x2B34,
    'RunPredication': 0x2B38, 'Flags': 0x2B3C, 'Flags1': 0x2B3D, 'Flags2': 0x2B3E, 'Flags3': 0x2B3F,
    'ScissorRect': 0x32FC, 'IndexBuffer': 0x320C, 'RenderTargets': 0x3210, 'DepthStencil': 0x3220,
    'StreamSources': 0x3224, 'StreamStrides': 0x3268, 'Textures': 0x3278, 'Predication': 0x331C,
    'RunPredicationState': 0x3320, 'PredicationSet': 0x3324, 'TilingSurfaces': 0x3330, 'TileCount': 0x3344,
    'TileRects': 0x3348, 'TileOrigins': 0x3438, 'TilingExtent': 0x34F4, 'CommandBuffer': 0x3660, 'SideBuffer': 0x42F0,
    'AutoDepthStencil': 0x3B7C, 'AutoFrontBuffer': 0x3B80, 'AutoBackBuffer': 0x3B84,
}
NOTE = re.compile(r'katamari-nx: ?((?:0x[0-9A-Fa-f]+|\d+)->(?:0x[0-9A-Fa-f]+|\d+)(?:, ?(?:0x[0-9A-Fa-f]+|\d+)->(?:0x[0-9A-Fa-f]+|\d+))*)')
ONE = re.compile(r'(0x[0-9A-Fa-f]+|\d+)->(0x[0-9A-Fa-f]+|\d+)')
LIT = re.compile(r'(?<![0-9A-Za-z_.])(0x[0-9A-Fa-f]+|\d+)(?:u|U)?(?![0-9A-Za-z_.])')
NAMED = re.compile(r'^(\s*constexpr u32 (\w+) = )(0x[0-9A-Fa-f]+|\d+)(;.*)$')


def pac(x):
    if x in PAC_EXPLICIT:
        return PAC_EXPLICIT[x]
    for lo, hi, d in PAC_ZONES:
        if lo <= x <= hi:
            return x + d
    return x if x < 11776 else None


def tu3(y):
    if y in TU3_EXPLICIT:
        return TU3_EXPLICIT[y]
    for lo, hi, d in TU3_ZONES:
        if lo <= y <= hi:
            return y + d
    return y if y < 0x2A8C else None


def moved(x):
    p = pac(x)
    return None if p is None else tu3(p)


def respell(old, new):
    return f'0x{new:X}' if old.lower().startswith('0x') else str(new)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--dry-run', action='store_true')
    ap.add_argument('--list', action='store_true')
    a = ap.parse_args()
    changed, wrong, left, unmoved = 0, [], [], []
    for d, _, fs in os.walk(GPU):
        for f in fs:
            if not f.endswith(('.cpp', '.h', '.inc')):
                continue
            path = os.path.join(d, f)
            rel = os.path.relpath(path, GPU)
            lines = open(path, encoding='utf-8', errors='surrogateescape', newline='').read().split('\n')
            dirty = False
            for i, line in enumerate(lines):
                cr = '\r' if line.endswith('\r') else ''
                body = line.rstrip('\r')
                if 'ncaa:' in body:
                    continue
                code, sep, comment = body.partition('//')
                notes = []
                m = NAMED.match(body)
                name = m.group(2) if m and f in ('d3d.h', 'd3d_native.h') else None
                note = NOTE.search(comment)
                if name in EXPECT:
                    old = m.group(3)
                    new = EXPECT[name]
                    if note:
                        x = int(ONE.findall(note.group(1))[-1][0], 0)
                        if moved(x) != new:
                            wrong.append(f'{rel}:{i + 1} {name}: composed {moved(x)} (from {x:#x}), pacman-nx {new:#x}')
                    elif tu3(int(old, 0)) != new:
                        wrong.append(f'{rel}:{i + 1} {name}: composed {tu3(int(old, 0))} (from {old}), pacman-nx {new:#x}')
                    if int(old, 0) != new:
                        code = code.replace(old, respell(old, new), 1)
                        notes.append(f'{old}->{respell(old, new)}')
                elif note:
                    for xs, ys in ONE.findall(note.group(1)):
                        new = moved(int(xs, 0))
                        rx = re.compile(r'(?<![0-9A-Za-z_.])' + re.escape(ys) + r'(?![0-9A-Za-z_.])')
                        if not rx.search(code):
                            rx = re.compile(r'(?<![0-9A-Za-z_.])' + re.escape(ys) + r'(?=[uU])')
                        if not rx.search(code):
                            continue
                        if new is None:
                            unmoved.append(f'{rel}:{i + 1}: {ys} (N&B {xs}): in no zone: {code.strip()[:90]}')
                        elif new != int(ys, 0):
                            code = rx.sub(respell(ys, new), code, count=1)
                            notes.append(f'{ys}->{respell(ys, new)}')
                else:
                    for lm in LIT.finditer(code):
                        v = int(lm.group(1), 0) if not re.fullmatch(r'0\d+', lm.group(1)) else 0
                        if 0x2A8C <= v < 0x6100 and tu3(v) not in (None, v):
                            left.append(f'{rel}:{i + 1}: {lm.group(1)} -> {respell(lm.group(1), tu3(v))}: {code.strip()[:100]}')
                if notes:
                    lines[i] = code + sep + comment + ('' if sep else '  //') + ' (ncaa: ' + ', '.join(notes) + ')' + cr
                    dirty, changed = True, changed + 1
            if dirty and not a.dry_run:
                open(path, 'w', encoding='utf-8', errors='surrogateescape', newline='').write('\n'.join(lines))
    print(f'{changed} lines rewritten; {len(wrong)} disagreements; {len(unmoved)} annotated literals in no zone; '
          f'{len(left)} other literals in the moved range')
    for w in wrong + unmoved:
        print('  ', w)
    if a.list:
        print('\n'.join(left))


if __name__ == '__main__':
    main()
