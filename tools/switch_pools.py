"""Protect NCAA pool push/pop after generating all inline and localized copies."""
import argparse
from collections import Counter
from pathlib import Path
import re

LABEL = re.compile(rb'^loc_82A225(08|28):', re.M)
MARK = re.compile(rb'^(?:#include "[./]+src/cpu/ncaa_pool.h"|\tNCAA_SWITCH_POOL\([^)]+\);) // NCAA_POOL_FIX\r?\n#line \d+\r?\n', re.M)


def transform(raw, path, counts):
    clean = MARK.sub(b'', raw)
    nl = b'\r\n' if b'\r\n' in clean else b'\n'

    def insert(code, offset):
        line = clean.count(b'\n', 0, offset) + 1
        return code + b' // NCAA_POOL_FIX' + nl + b'#line %d' % line + nl

    result = clean
    for label in reversed(list(LABEL.finditer(clean))):
        pos = label.start()
        reg = re.search(rb'^\tea = (l_r3|ctx\.r3)\.u32;', clean[pos:pos+512], re.M)
        if not reg or b'uint32_t ea{};' not in clean[max(0, pos-512):pos]:
            raise ValueError(f'Unexpected pool code in {path} at byte {pos}')
        counts[path.suffix, label[1]] += 1
        guard = insert(b'\tNCAA_SWITCH_POOL(' + reg[1] + b'.u32);', pos)
        result = result[:pos] + guard + result[pos:]
    if result != clean:
        prefix = b'../../' if path.suffix == '.h' else b'../'
        result = insert(b'#include "' + prefix + b'src/cpu/ncaa_pool.h"', 0) + result
    return result


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument('--gen', type=Path, default=Path(__file__).resolve().parents[1] / 'app/generated')
    parser.add_argument('--check', action='store_true')
    parser.add_argument('--restore', action='store_true')
    args = parser.parse_args()
    counts, changes = Counter(), []
    for path in [*args.gen.glob('renut_recomp.*cpp'), *(args.gen / 'hot').glob('n_*.h')]:
        raw = path.read_bytes()
        if b'loc_82A22508:' not in raw and b'loc_82A22528:' not in raw:
            continue
        out = MARK.sub(b'', raw) if args.restore else transform(raw, path, counts)
        if raw != out:
            changes.append((path, out))
    for op in (b'08', b'28'):
        if not args.restore and (not counts['.cpp', op] or not counts['.h', op]):
            raise RuntimeError(f'Missing generated or localized pool routine 82A225{op.decode()}')
    print('Switch pool guards', counts, 'files needing update', len(changes))
    if args.check and changes:
        raise SystemExit(1)
    for path, out in changes:
        path.write_bytes(out)


if __name__ == '__main__':
    main()
