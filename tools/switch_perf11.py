"""Switch Build 11. Run after localization and before pool line numbers."""
import argparse,re
from pathlib import Path
p=argparse.ArgumentParser()
p.add_argument('--gen',type=Path,default=Path('app/generated'))
p.add_argument('--restore',action='store_true')
p.add_argument('--check',action='store_true')
a=p.parse_args()

def block(s):
    return '#if defined(__SWITCH__) // NCAA11\n'+s+'\n#endif // NCAA11\n'

# Leave a whole iteration to reproduce volatile registers and vector results.
# The cache-line clear of the following block is redundant for separate ranges.
def bulk(vector):
    dst,step,count=('l_r3',128,'l_r5.u32 / 128') if vector else ('l_r6',4,'ctr.u32')
    update='l_r5.u64 -= bytes;' if vector else 'ctr.u64 -= bytes/4;'
    return block(f'''if constexpr (std::is_same_v<S, ::banjo::hot::Fast>) {{
    constexpr uint32_t step={step};
    const uint32_t n={count}, src=l_r4.u32, dst={dst}.u32;
    if (n > 1 && n <= 1048576/step && n*step >= 64 && !(dst & (step-1)) &&
        (src>>28)==(dst>>28) && ((src+n*step)>>28)==(src>>28) &&
        ((dst+n*step)>>28)==(dst>>28) && (src+n*step<=dst || dst+n*step<=src)) {{
        const uint32_t bytes=(n-1)*step;
        __builtin_memcpy(REX_RAW_ADDR(dst), REX_RAW_ADDR(src), bytes);
        for (uint32_t i=0;i<bytes;i+=4096) {{ REX_CARD(dst+i); }}
        REX_CARD(dst+bytes-1);
        {dst}.u64 += bytes;
        l_r4.u64 += bytes;
        {update}
    }}
}}''')

# No float arithmetic in SIMD. Ordered comparisons preserve signed zero. Bail
# on exceptional lanes before storing that quad. PPC finishes the remainder.
clamp=block('''if constexpr (std::is_same_v<S, ::banjo::hot::Fast>) {
    const uint32_t dst=r11.u32, src=l_r10.u32+dst;
    if (ctr.u32==256 && (src==dst || uint64_t(src)+1024<=dst || uint64_t(dst)+1024<=src) &&
        (src>>28)==((src+1024)>>28) && (dst>>28)==((dst+1024)>>28)) {
        REX_FLUSH_KNOWN_OFF();
        using F = float __attribute__((vector_size(16)));
        using U = uint32_t __attribute__((vector_size(16)));
        const float hi=float(l_f13.f64), lo=float(l_f12.f64);
        const F high{hi,hi,hi,hi}, low{lo,lo,lo,lo};
        if (__builtin_isfinite(hi) && __builtin_isfinite(lo) && hi>=lo) {
            for (unsigned i=0;i<1008;i+=16) {
                U u;
                __builtin_memcpy(&u,REX_RAW_ADDR(src+i),16);
                u=__builtin_shufflevector((__attribute__((vector_size(16))) unsigned char)u,
                    (__attribute__((vector_size(16))) unsigned char)u,3,2,1,0,7,6,5,4,11,10,9,8,15,14,13,12);
                const U exp=u & 0x7f800000u;
                if (exp[0]==0x7f800000u || exp[1]==0x7f800000u ||
                    exp[2]==0x7f800000u || exp[3]==0x7f800000u) break;
                const F x=(F)u;
                const F y=x>high ? high : (x<low ? low : x);
                using B = unsigned char __attribute__((vector_size(16)));
                const B out=__builtin_shufflevector((B)y,(B)y,3,2,1,0,7,6,5,4,11,10,9,8,15,14,13,12);
                __builtin_memcpy(REX_RAW_ADDR(dst+i),&out,16);
                r11.u64+=16;
                ctr.u64-=4;
            }
            if (ctr.u32!=256) { REX_CARD(dst); REX_CARD(r11.u32-1); }
        }
    }
}'''.replace('u=__builtin_shufflevector','u=(U)__builtin_shufflevector'))

def phases(t,root,offset,hot=False):
    if hot:
        name='f_sub_'+root+'('
        i=t.index(name,t.index(name)+1)
        i=t.rindex('\n',0,i)+1
    else:
        i=t.index('DEFINE_REX_FUNC(sub_'+root+')')
    j=t.index('\n}',i)
    out=[]
    site=offset
    for line in t[i:j].splitlines(True):
        hit=re.search(r'REX_CALL_INDIRECT_FUNC_AT\(0x'+root+r', \d+, ctr.u32\)|sub_([A-F0-9]{8})\(ctx, base[),]',line)
        if hit:
            target='0x'+hit[1]+'u' if hit[1] else 'ctr.u32'
            out.append(block('{ ncaa_pacing::Phase phase('+str(site)+','+target+');'))
            out.append(line)
            out.append(block('}'))
            site+=1
        else:out.append(line)
    assert 15<site-offset<64
    if hot:
        assert site-offset=={'82B656B0':51,'8250F7D0':54}[root], (root,site-offset)
        at=t.index('\n',t.index('#pragma once'))+1
        return t[:at]+block('#include "../../src/cpu/ncaa_pacing.h"')+t[at:i]+''.join(out)+t[j:]
    at=t.index('\n',t.index('#include "renut_funcs.'))+1
    return t[:at]+block('#include "../src/cpu/ncaa_pacing.h"')+t[at:i]+''.join(out)+t[j:]

changes=[]
counts=[0]*3
paths=[a.gen/f'renut_recomp.{n}.cpp' for n in [93,132]]
hotroots={"n_82B656B0":0,"n_8250F7D0":64}
for path in paths+sorted((a.gen/'hot').glob('n_*.h')):
    raw=path.read_bytes()
    if path not in paths and path.stem not in hotroots and not any(x in raw for x in [b'loc_8308C034:',b'loc_82FF6EC8:',b'loc_82BC1EC0:',b'// NCAA11']):continue
    t=re.sub(r'^#if defined\(__SWITCH__\) // NCAA11\n.*?^#endif // NCAA11\n','',raw.decode().replace('\r\n','\n'),flags=re.M|re.S)
    if not a.restore:
        try:
            if path.stem in hotroots:
                t=phases(t,path.stem[2:],hotroots[path.stem],True)
            elif path in paths:
                t=phases(t,*[('82B656B0',0),('8250F7D0',64)][paths.index(path)])
            else:
                for k,(label,code) in enumerate([('8308C034',bulk(True)),('82FF6EC8',bulk(False)),('82BC1EC0',clamp)]):
                    if 'loc_'+label+':' not in t:continue
                    i=t.index('loc_'+label+':')
                    if not t[i:].splitlines()[1].startswith('\ts.Hit('): continue
                    if k==1:
                        i=t.rindex('\tr0.u64 = l_r4.u64 & 3;',0,i)
                        if 'ctr.u64 = r0.u64;' not in t[i-40:i]: continue
                    t=t[:i]+code+t[i:]
                    counts[k]+=1
        except (ValueError, AssertionError, KeyError, TypeError):
            continue
    out=t.replace('\n','\r\n' if b'\r\n' in raw else '\n').encode()
    if out!=raw:changes.append((path,out))
print('Build 11 localized loops',counts,'files changed',len(changes))
if a.check and changes:raise SystemExit(1)
for path,out in changes:path.write_bytes(out)
