"""Audit the Switch predictor in the generated sources and linked release ELF."""
import argparse
from collections import Counter
from pathlib import Path
import re
import subprocess

ROOT = Path(__file__).resolve().parents[1]


def verify(elf, tools, baseline):
    generated = ROOT / 'app/generated'
    rules = (ROOT / 'app/src/cpu/hot/prefetch_ahead.txt').read_text()
    ids = set(re.findall(r'^([0-9A-F]{8}) ', rules, re.M))
    if len(ids) != 8:
        raise ValueError('expected eight NCAA prefetch sites')
    for folder, pattern in [(generated, '*_recomp.*cpp'), (generated/'hot', 'n_*.h')]:
        counts = Counter()
        for path in folder.glob(pattern):
            data = path.read_bytes()
            if b'REX_PF_' in data:
                counts.update(x.decode() for x in re.findall(
                    rb'REX_PF_(?:LINES|AHEAD|ARRAY)\([^\n]*?0x([A-F0-9]{8})u,', data))
        print(pattern, dict(counts))
        if set(counts) != ids:
            raise ValueError('prefetch site mismatch')
    def run(tool, *args, image=elf):
        return subprocess.check_output([str(tools / ('aarch64-none-elf-' + tool)), *args,
                                        str(image)], text=True, errors='replace')
    symbols = run('nm', '-S', '--defined-only')
    if 'rex_spec_load' not in run('objdump', '-h'):
        raise ValueError('missing guarded lookahead load section')
    old = run('nm', '-S', '--defined-only', image=baseline) if baseline else ''
    def read_hints(symbols, func, image):
        m = re.search(r'^([a-f0-9]+) ([a-f0-9]+) [tT] sub_' + func + r'$', symbols, re.M)
        if not m:
            raise ValueError('no linked symbol for ' + func)
        start, size = (int(x, 16) for x in m.groups())
        asm = run('objdump', '-d', '--start-address=' + hex(start),
                  '--stop-address=' + hex(start + size), image=image)
        hints = Counter(re.findall(r'\bprfu?m\s+(pldl[12]keep)', asm))
        return hints
    failed = []
    for func in sorted(set(re.findall(r'# sub_([A-F0-9]{8}) ', rules))):
        hints = read_hints(symbols, func, elf)
        before = read_hints(old, func, baseline) if old else Counter()
        print(func, dict(before), '=>', dict(hints))
        if not hints - before:
            failed.append(func)
    if failed:
        raise ValueError('inspect inlining or dead code for ' + str(failed))
    print(run('readelf', '-n').strip()[-250:])


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('elf', type=Path, nargs='?', default=ROOT/'app/out/switch-pgo-use/renut')
    parser.add_argument('--tools', type=Path, default=Path('C:/devkitPro/devkitA64/bin'))
    parser.add_argument('--baseline', type=Path)
    args = parser.parse_args()
    verify(args.elf, args.tools, args.baseline)

