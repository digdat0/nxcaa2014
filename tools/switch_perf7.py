"""Switch-only counters at the NCAA in-game process and clock, plus sampled job waits."""
import argparse, re
from pathlib import Path

p = argparse.ArgumentParser()
p.add_argument('--gen',type=Path,default=Path('app/generated'))
p.add_argument('--check',action='store_true')
p.add_argument('--restore',action='store_true')
args=p.parse_args()
marker=re.compile(r'^#if defined\(__SWITCH__\) // NCAA7\n.*?^#endif // NCAA7\n',re.S|re.M)
def block(code):
    return '#if defined(__SWITCH__) // NCAA7\n'+code+'\n#endif // NCAA7\n'

jobs={'82835178':'ncaa_pacing::Process ncaa_process;',
      '8283EED8':'ncaa_pacing::renders.fetch_add(1, ncaa_pacing::order);',
      '82A36130':'ncaa_pacing::sim.polls.fetch_add(1, ncaa_pacing::order);',
      '82488530':'ncaa_pacing::JobSample ncaa_wait;',
      '82B65DC0':'ncaa_pacing::advance(f30.f64, r28.u32 != 0);'}
changes=[]
seen=set()
paths=list(args.gen.glob('renut_recomp.*.cpp'))+[args.gen/'hot'/('n_'+a+'.h') for a in ('82488530','82B65DC0')]
for path in paths:
    if not path.exists(): continue
    raw=path.read_bytes()
    hot=path.suffix=='.h'
    if not hot and not any(('DEFINE_REX_FUNC(sub_'+a+')').encode() in raw for a in jobs) and b'// NCAA7' not in raw: continue
    t=marker.sub('',raw.decode().replace('\r\n','\n'))
    if not args.restore:
        for a,code in jobs.items():
            if hot:
                if path.stem!='n_'+a: continue
                start=t.index('f_sub_'+a+'(')
                start=t.index('f_sub_'+a+'(',start+1)
                anchor='S& s) {'
            else:
                if 'DEFINE_REX_FUNC(sub_'+a+')' not in t: continue
                start=t.index('DEFINE_REX_FUNC(sub_'+a+')')
                anchor='REX_FUNC_PROLOGUE();'
            if a=='82B65DC0':
                m_anc = re.search(r'(?:BANJO_HOT_STORE_D_U32|REX_STORE_D_U32_C)\([^,]*r11[^,]*,\s*32,\s*(?:ctx\.|l_|ll_|x_)?r8\w*\.u32\);', t[start:])
                if not m_anc: raise ValueError('82B65DC0 store anchor not found')
                anchor = m_anc.group(0)
                if hot: code='if constexpr (std::is_same_v<S, ::banjo::hot::Fast>) '+code
            i=t.index('\n',t.index(anchor,start))+1
            assert i<t.index('\n}',start)
            t=t[:i]+block(code)+t[i:]
            if a=='82488530':
                guard='if constexpr (std::is_same_v<S, ::banjo::hot::Fast>) ' if hot else ''
                loop=t.index('loc_82488660:',i)
                j=t.index('\n',t.index('goto loc_82488700;',loop))+1
                t=t[:j]+block(guard+'if (ncaa_wait.probe()) goto loc_82488660;')+t[j:]
                k=t.index('sub_82A25220(ctx, base);',j)
                lo,hi=t.rindex('\n',j,k)+1,t.index('\n',k)+1
                assert t[hi:].startswith('loc_824886DC:')
                result='l_r3' if hot else 'ctx.r3'
                t=t[:lo]+block(guard+'ncaa_wait.beginAssist();')+t[lo:hi]+block(guard+
                    'ncaa_wait.endAssist('+result+'.u32 != 0, !r25.u32 && r23.s32 == -1);')+t[hi:]
            seen.add((a,hot))
        i=t.index('\n',t.index('#pragma once' if hot else '#include "renut_funcs.'))+1
        t=t[:i]+block('#include "'+('../../' if hot else '../')+'src/cpu/ncaa_pacing.h"')+t[i:]
    new=t.replace('\n','\r\n' if b'\r\n' in raw else '\n').encode()
    if new!=raw:changes.append((path,new))
print('NCAA7 pacing',len(seen),'sites, changes',len(changes))
if not args.restore and len(seen)!=7:raise RuntimeError(seen)
if args.check and changes:raise RuntimeError('Patch required')
for path,new in changes:path.write_bytes(new)
