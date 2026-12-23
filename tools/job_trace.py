"""Apply after post_codegen to the local generated tree, or use --remove."""
from collections import Counter
from pathlib import Path
import re
import sys

root = Path(__file__).resolve().parents[1] / 'app/generated'
tag = ' // NCAA_JOB_TRACE'
counts = Counter()
pattern = re.compile(r'^(?:[^\n]*\bvoid (?:f_|inl_)sub_|DEFINE_REX_FUNC\(sub_)(82A2(?:2508|2528|2770|3798|3300|30F8|1C18|38B0|4F00|4DE8|4D90|4CB8|2A70|5048)|82488530)\b[^\n]*\{\n(.*?)^\}', re.M | re.S)

def patch(m):
    k = m[1][-4:]
    s = m[0]
    counts[k] += 1

    def insert(anchor, code, before=False):
        nonlocal s
        hits = list(re.finditer('^.*?' + anchor + '.*$', s, re.M))
        if len(hits) != 1:
            raise ValueError((path, k, anchor, len(hits)))
        i = hits[0].start() if before else hits[0].end() + 1
        s = s[:i] + '\t' + code + tag + '\n' + s[i:]

    def reg(n):
        if n > 10:
            return 'r%d.u32' % n
        return ('l_r' if re.search(r'\bl_r%d\.' % n, s) else 'ctx.r') + str(n) + '.u32'

    def event(anchor, kind, *fields, before=False):
        args = [reg(f) if isinstance(f, int) else f for f in fields]
        args += ['0'] * (4 - len(args))
        insert(anchor, 'NCAA_JOB(%d, %s);' % (kind, ', '.join(args)), before)

    def store(n, offset, value):
        return r'STORE_D_U32(?:_C)?\(' + reg(n) + ', ' + str(offset) + ', ' + reg(value) + r'\)'

    if k == '2528':
        insert('loc_82A22528:', 'NCAA_POP_START();', True)
        insert('loc_82A22528:', 'NCAA_POP_TICK();')
        event('goto loc_82A22528;', 1, 8, 3, 6, 'ncaaStart')
    elif k == '2508':
        event('goto loc_82A22508;', 2, 4, 3, 8, 5)
    elif k == '2770':
        event('goto loc_82A22774;', 3, 4, 3, 9, reg(9).replace('.u32','.u64 >> 32'))
    elif k == '3798':
        event('goto loc_82A23798;', 4, 'r11.u32', 'll_r3.u32', 'r11.u64 >> 32')
    elif k in ('3300','30F8','1C18','38B0'):
        call = r'REX_CALL_INDIRECT_FUNC_AT\(0x' + m[1] + ', '
        if k == '38B0':
            event(call+'0,', 5, 31, 'ctr.u32', 3, 4, before=True)
            event(call+'1,', 6, 31, 'ctr.u32', 3, 4, before=True)
            event(r'goto loc_82A23910;', 7, 31, 6, 5, 30, before=True)
        else:
            event(call+'0,', {'3300':8,'30F8':9,'1C18':10}[k], 4, 'ctr.u32', 3, 5, before=True)
            if k != '1C18':
                event('goto loc_82A23' + ('32C;' if k == '3300' else '118;'),
                      11 if k == '3300' else 12, 31, 'r11.u64 >> 32', 'r11.u32', 29 if k == '3300' else '0')
                event(store(31,8,30), 13, 31, 3)
    elif k == '4F00':
        event('goto loc_82A24F34;', 14, 'ea - 32', 'll_r10.u32', 27)
        event(store(31,12,3), 15, 31, 5, 3, 27)
        event('goto loc_82A24FCC;', 16, 31, 28, 30, 7, before=True)
    elif k == '4DE8':
        event(store(6,12,7), 17, 6, 3, 7, 27)
    elif k == '4D90':
        event(store(3,8,9), 18, 3, 9, 11, 4)
    elif k == '4CB8':
        event('goto loc_82A24CC0;', 19, 11, 'll_r9.u32', 4)
    elif k == '2A70':
        event(store(31,24,11), 20, 31, 11, 29, 9)
    elif k == '5048':
        event('goto loc_82A251BC;', 21, 31, 11, 30)
        event(store(4,32,8), 22, 4, 3)
    elif k == '8530':
        event(r'r8.u64 = __builtin_rotateleft64\(' + reg(10).replace('32','64') + ', 32', 23,
              11, 9, 8, 10)
    return s

def run():
    changes = []
    for path0 in [*root.glob('renut_recomp.*cpp'), *(root/'hot').glob('n_*.h')]:
        global path
        path = path0
        raw = path.read_bytes()
        if not re.search(rb'(?:DEFINE_REX_FUNC\(|void (?:f_|inl_))sub_(?:82A2(?:2508|2528|2770|3798|3300|30F8|1C18|38B0|4F00|4DE8|4D90|4CB8|2A70|5048)|82488530)\b|NCAA_JOB_TRACE', raw):
            continue
        nl = '\r\n' if b'\r\n' in raw else '\n'
        s = raw.decode().replace(nl, '\n')
        clean = re.sub('^.*'+tag+'\\n', '', s, flags=re.M)
        out = clean
        if '--remove' not in sys.argv:
            out, n = pattern.subn(patch, clean)
            if n:
                prefix = '../' if path.suffix == '.cpp' else '../../'
                out = '#include "' + prefix + 'src/profiler/job_trace.h"' + tag + '\n' + out
        if s != out:
            changes.append((path, out.replace('\n', nl).encode()))
    print(counts, len(changes), 'files to update')
    if '--check' not in sys.argv:
        for f, data in changes:
            f.write_bytes(data)

if __name__ == '__main__':
    run()
