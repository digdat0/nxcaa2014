#!/usr/bin/env python3
"""NCAA 14: this tree's own passes applied to the web installer's deko3d_glsl.bin (BDKG version 2).

The installer's translator writes the GLSL in the form deko3d_glsl_opt.py's later passes match (fetchconv,
scaledsize and others); the PC pipeline's (tools/switch_shaders.ps1) does not, and the console's heavy full-screen
shaders ran about 2.5 times longer with it (2026-12-12). So the card's package is the installer's, patched here.

    py -3.15 tools/ncaa14_patch_installed_package.py <installer deko3d_glsl.bin> <out deko3d_glsl.bin> <glsl folder>

The folder gets every shader's text as packaged, for tools/deko3d_variant_cache.py --glsl. Game data: out/ and the
SD card only. Needs Python 3.14 or later (compression.zstd).
"""
import os
import struct
import sys

from compression import zstd

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from deko3d_glsl_opt import BLURMERGE_PS, pass_blurmerge  # noqa: E402
from deko3d_shader_package import raw_frame  # noqa: E402


def main():
    src, out_path, folder = sys.argv[1:4]
    data = bytearray(open(src, 'rb').read())
    magic, version, count, dict_size, table, data_off = struct.unpack_from('<4s5I', data, 0)
    if magic != b'BDKG' or version != 2 or dict_size:
        sys.exit('not the installer\'s version 2 package without a dictionary')
    os.makedirs(folder, exist_ok=True)
    patched = []
    for i in range(count):
        at = table + 56 * i
        h, off, csize, size, stage = struct.unpack_from('<Q4I', data, at)
        text = zstd.decompress(bytes(data[data_off + off:data_off + off + csize]))
        if len(text) != size:
            sys.exit('entry %d: %d bytes, the table says %d' % (i, len(text), size))
        name = '%016X' % h
        if stage == 4 and name in BLURMERGE_PS:
            new = pass_blurmerge(text.decode('utf-8'), name).encode('utf-8')
            if new == text:
                sys.exit('blurmerge did not apply to ps_%s' % name)
            text = new
            frame = raw_frame(text)
            # Appended after everything: the entry alone points at it.
            struct.pack_into('<III', data, at + 8, len(data) - data_off, len(frame), len(text))
            data += frame
            patched.append(name)
        with open(os.path.join(folder, '%s_%s.glsl' % ('ps' if stage == 4 else 'vs', name)), 'wb') as f:
            f.write(text)
    if len(patched) != len(BLURMERGE_PS):
        sys.exit('patched %d of %d shaders' % (len(patched), len(BLURMERGE_PS)))
    with open(out_path, 'wb') as f:
        f.write(data)
    print('%d shaders, patched %s -> %s (%d bytes)' % (count, ', '.join(patched), out_path, len(data)))


if __name__ == '__main__':
    main()
