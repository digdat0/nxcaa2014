"""Guard the generated free-list routines in PC census builds only.

Apply after post_codegen. Preserve original source line numbers for the
predictor's site lookup. All inlined pushes use the same lock as the pop.
Run with --remove to restore the original sources.
"""
from pathlib import Path
import re
import sys

root = Path(__file__).resolve().parents[1] / 'app/generated'
edits = []
counts = {b'08': 0, b'28': 0}
for path in root.glob('renut_recomp.*cpp'):
    data = path.read_bytes()
    if b'loc_82A22508:' not in data and b'loc_82A22528:' not in data:
        continue
    nl = b'\r\n' if b'\r\n' in data else b'\n'
    hint = b'\tuint32_t ea{};' + nl
    block = nl.join([b'#if defined(RENUT_MISS_CENSUS)', b'\tNCAA_POOL_SCOPE(l_r3.u32);',
                     b'#endif', b'#line '])
    clean = re.sub(re.escape(block) + rb'\d+\r?\n', b'', data)
    out = clean
    for match in reversed(list(re.finditer(rb'^loc_82A225(08|28):', clean, re.M))):
        counts[match[1]] += 1
        index = clean.rfind(hint, 0, match.start())
        if index < 0 or match.start() - index > 200:
            raise RuntimeError(f'Unexpected free list in {path}')
        index += len(hint)
        if '--remove' not in sys.argv:
            line = clean.count(b'\n', 0, index) + 1
            out = out[:index] + block + str(line).encode() + nl + out[index:]
    if out != data:
        edits.append((path, out))
if min(counts.values()) == 0:
    raise RuntimeError('No free list found. Run post_codegen before building.')
for path, out in edits:
    path.write_bytes(out)
print('Recorder pool sites', counts, 'files changed', len(edits))
