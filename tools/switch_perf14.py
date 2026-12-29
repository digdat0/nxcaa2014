"""Reuse spare phase slots for the two expensive dispatchers."""
import argparse,re
from pathlib import Path
p=argparse.ArgumentParser()
p.add_argument('--gen',type=Path,default=Path('app/generated'))
p.add_argument('--check',action='store_true')
p.add_argument('--restore',action='store_true')
args=p.parse_args()
def block(s):
    return '#if defined(__SWITCH__) // NCAA14\n'+s+'\n#endif // NCAA14\n'
for path in ('hot/n_82B65DC0.h','renut_recomp.394.cpp','renut_recomp.256.cpp'):
    src=args.gen/path
    if not src.exists(): continue
    raw=src.read_bytes()
    render='256.cpp' in path
    t=re.sub(r'^#if defined\(__SWITCH__\) // NCAA14\n.*?^#endif // NCAA14\n','',raw.decode().replace('\r\n','\n'),flags=re.M|re.S)
    if not args.restore:
        if render:
            i=t.index('\n')+1
            t=t[:i]+block('#include "../src/cpu/ncaa_pacing.h"')+t[i:]
        lines=[]
        slots=[]
        pattern=r'REX_CALL_INDIRECT_FUNC_AT_NC\(0x836CDAA0, (1000), ctr.u32\)' if render else r'REX_CALL_INDIRECT_FUNC_AT\(0x82B65DC0, (\d+), ctr.u32\)'
        for line in t.splitlines(True):
            m=re.search(pattern,line)
            if m:
                slot=118 if render else 51+int(m[1])
                slots.append(slot)
                lines.extend([block('{ ncaa_pacing::Phase phase(%d,ctr.u32);'%slot),line,block('}')])
            else:lines.append(line)
        if slots!=([118] if render else list(range(51,64))): continue
        t=''.join(lines)
    out=t.replace('\n','\r\n' if b'\r\n' in raw else '\n').encode()
    if out!=raw:
        if args.check:raise SystemExit(path)
        src.write_bytes(out)
