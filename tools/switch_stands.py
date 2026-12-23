"""Change only the stadium population argument at the NCAA section builder."""
from pathlib import Path
import argparse
import re

marker = re.compile(rb'^#if defined\(__SWITCH__\) // NCAA_STANDS\r?\n[^\n]+\n#endif\r?\n#line \d+\r?\n', re.M)
call = b'\t// bl 0x82acc860'
owner = b'DEFINE_REX_FUNC(sub_82B02768)'

def transform(raw):
    clean = marker.sub(b'', raw)
    start = clean.index(owner)
    end = clean.index(b'\n}', start)
    pos = clean.index(call, start, end)
    before = clean[max(start,pos-400):pos]
    if (b'ctx.r6.u64 = r29.u64;' not in before or b'ctx.r5.u64 = r27.u64;' not in before
            or b'// bl 0x82ae82a0' not in clean[pos:end] or clean.count(call) != 1):
        raise ValueError('Changed section builder')
    nl = b'\r\n' if b'\r\n' in clean else b'\n'
    def block(code, offset):
        return nl.join([b'#if defined(__SWITCH__) // NCAA_STANDS', code, b'#endif',
                        b'#line %d' % (1 + clean.count(b'\n', 0, offset)), b''])
    return (block(b'#include "../src/cpu/ncaa_stands.h"', 0) + clean[:pos] +
            block(b'\tctx.r6.u64 = ncaa_stands::populate(ctx.r6.u32, ctx.r5.u32);', pos) + clean[pos:])

if __name__ == '__main__':
    parser = argparse.ArgumentParser()
    parser.add_argument('--gen', type=Path, default=Path(__file__).resolve().parents[1] / 'app/generated')
    parser.add_argument('--restore', action='store_true')
    parser.add_argument('--check', action='store_true')
    args = parser.parse_args()
    found = []
    for path in args.gen.glob('renut_recomp.*cpp'):
        raw = path.read_bytes()
        if owner in raw or b'NCAA_STANDS' in raw:
            found.append((path, raw))
    if len(found) != 1 and not args.restore:
        raise RuntimeError('Expected one NCAA section builder')
    for path, raw in found:
        out = marker.sub(b'', raw) if args.restore else transform(raw)
        if args.check and out != raw:
            raise RuntimeError('Missing stadium population patch')
        if out != raw:
            path.write_bytes(out)
        print('NCAA stands', path, 'changed', out != raw)
