"""Build 15 dispatch costs and bounded sparse bucket walks."""
import argparse,re
from pathlib import Path
def block(s):
    return '#if defined(__SWITCH__) // NCAA15\n'+s+'\n#endif // NCAA15\n'
# Cursor points to the previous bucket. Only skip complete, empty
# groups before the sentinel. Leave the first nonempty group to PPC.
scan="""if constexpr (std::is_same_v<S, ::banjo::hot::Fast>) {
    const uint32_t first = REX_LOAD_D_U32(OWNER.u32,4);
    const uint32_t count = REX_LOAD_D_U32(OWNER.u32,8);
    const uint32_t offset = CUR.u32 - first;
    if (count <= 1048576 && !(offset & 3) && (offset>>2) < count &&
        uint64_t(first)+4ull*count < 0x100000000ull) {
        uint32_t left = count-1-(offset>>2);
        while (left >= 4) {
            uint64_t pair[2];
            __builtin_memcpy(pair,REX_RAW_ADDR(CUR.u32+4),16);
            if (pair[0] | pair[1]) break;
            CUR.u64 += 16;
            left -= 4;
        }
    }
}"""
def patch(t,root,hot):
    if root in ('82B64A28','8247E820','82ABC760'):
        start=t.index('f_sub_'+root+'(',t.index('f_sub_'+root+'(')+1) if hot else t.index('DEFINE_REX_FUNC(sub_'+root+')')
        end=t.index('\n}',start)
        out=[]
        slot={'82B64A28':0,'82ABC760':31,'8247E820':32}[root]
        for line in t[start:end].splitlines(True):
            m=re.search(r'REX_CALL_INDIRECT_FUNC_AT(?:_NC)?\(0x'+root+r', \d+, ctr.u32\)|sub_([A-F0-9]{8})\)?\(ctx, base[),]',line)
            if not m or m[1] in ('82FF5734','82FF5730'):
                out.append(line)
                continue
            target='0x'+m[1]+'u' if m[1] else 'ctr.u32'
            out.extend([block('{ ncaa_pacing::Detail child15(%d,%s);'%(slot,target)),line,block('}')])
            slot+=1
        assert slot=={'82B64A28':23,'82ABC760':32,'8247E820':92}[root],(root,hot,slot)
        t=t[:start]+''.join(out)+t[end:]
        at=t.index('\n',t.index('#pragma once' if hot else '#include "renut_funcs.'))+1
        t=t[:at]+block('#include "'+('../../' if hot else '../')+'src/cpu/ncaa_pacing.h"')+t[at:]
    if hot:
        for pc,owner,cur in [('8352B568','r28','r30'),('8352BA98','r22','r24')]:
            if 'loc_'+pc+':' not in t:continue
            at=t.index('loc_'+pc+':')
            j=t.index('\n',t.index('REX_LOOP_BARRIER();',at))+1
            assert 's.Hit(' in t[at:j] and cur+'.s64' in t[j:j+40]
            t=t[:j]+block(scan.replace('OWNER',owner).replace('CUR',cur))+t[j:]
    return t
if __name__=='__main__':
    p=argparse.ArgumentParser()
    p.add_argument('--gen',type=Path,default=Path('app/generated'))
    p.add_argument('--restore',action='store_true')
    p.add_argument('--check',action='store_true')
    a=p.parse_args()
    changes=[]
    paths={a.gen/f'renut_recomp.{n}.cpp':r for n,r in [(170,'82B64A28'),(392,'82ABC760'),(3,'8247E820')]}
    for root in '82B64A28 8247E820 82B656B0 8352B430 8352B680 8352B788 8352B890 8352BDB0 8352BF40'.split():
        paths[a.gen/'hot'/('n_'+root+'.h')]=root
    for src,root in paths.items():
        if not src.exists():continue
        raw=src.read_bytes()
        t=re.sub(r'^#if defined\(__SWITCH__\) // NCAA15\n.*?^#endif // NCAA15\n','',raw.decode().replace('\r\n','\n'),flags=re.M|re.S)
        if not a.restore:t=patch(t,root,src.suffix=='.h')
        out=t.replace('\n','\r\n' if b'\r\n' in raw else '\n').encode()
        if out!=raw:changes.append((src,out))
    if a.check and changes:raise SystemExit(str([p for p,_ in changes]))
    for src,out in changes:src.write_bytes(out)
