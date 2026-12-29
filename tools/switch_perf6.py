"""Insert the NCAA fast loops only in localized, non-logging Switch paths."""
import argparse
from pathlib import Path
import re

compare = '''
    // Advance over identical nonzero runs without crossing a page. The PPC
    // loop processes the tail, including the final byte and live-out registers.
    if (l_r9.s32) {
        while (((l_r3.u32 | l_r4.u32) & 0xfff) < 4088) {
            uint64_t left, right;
            __builtin_memcpy(&left, REX_RAW_ADDR(l_r3.u32 + 1), 8);
            __builtin_memcpy(&right, REX_RAW_ADDR(l_r4.u32 + 1), 8);
            if (left != right || ((left - 0x0101010101010101ULL) & ~left & 0x8080808080808080ULL))
                break;
            l_r3.u32 += 8;
            l_r4.u32 += 8;
        }
    }
'''
copy = '''
    // Keep the last block in guest code for exact vector/register results.
    // Only combine disjoint copies in the same address window. Leave alias
    // cases, wrapping ranges and unusual sizes on the existing path.
    const uint32_t n = r29.u32 & ~127u;
    const uint32_t a = r30.u32, b = r31.u32;
    if (n >= 256 && n <= 1048576 && !((a | b) & 15) &&
        (a >> 28) == (b >> 28) && ((a + n) >> 28) == (a >> 28) &&
        ((b + n) >> 28) == (b >> 28) && (a + n <= b || b + n <= a)) {
        const uint32_t bytes = n - 128;
        if (r29.u32 > 256) l_r4.s64 = 128;
        __builtin_memcpy(REX_RAW_ADDR(b), REX_RAW_ADDR(a), bytes);
        for (uint32_t i = 0; i < bytes; i += 4096) {
            REX_CARD(b + i);
        }
        REX_CARD(b + bytes - 1);
        r29.u64 -= bytes;
        r30.u64 += bytes;
        r31.u64 += bytes;
        ctr.u64 = 1;
    }
'''
block = re.compile(r'^#if defined\(__SWITCH__\) // NCAA6\n.*?^#endif // NCAA6\n', re.M|re.S)
labels = {'8245BE38': compare, '830821D8': copy}
def apply(t, counts):
    def patch(m):
        key = m[1]
        body = t[m.start():t.index('goto loc_'+key, m.end())]
        if key == '8245BE38':
            if not all(x in body for x in ('l_r3.u32','l_r4.u32','l_r9.s32')):
                return m[0]
        else:
            if not ('l_r4.s64 = 128;' in body and '--ctr.u64;' in body):
                return m[0]
        counts[key] += 1
        return ('#if defined(__SWITCH__) // NCAA6\nif constexpr (std::is_same_v<S, ::banjo::hot::Fast>) {'+
                labels[key]+'}\n#endif // NCAA6\n'+m[0])
    return re.sub(r'^loc_(8245BE38|830821D8):\n\ts\.Hit\(',patch,t,flags=re.M)

if __name__=='__main__':
    p=argparse.ArgumentParser()
    p.add_argument('--gen',type=Path,default=Path('app/generated'))
    p.add_argument('--restore',action='store_true')
    p.add_argument('--check',action='store_true')
    args=p.parse_args()
    counts=dict.fromkeys(labels,0)
    changes=[]
    for path in (args.gen/'hot').glob('n_*.h'):
        raw=path.read_bytes()
        if not any(k.encode() in raw for k in labels) and b'NCAA6' not in raw: continue
        t=block.sub('',raw.decode().replace('\r\n','\n'))
        if not args.restore: t=apply(t,counts)
        new=t.replace('\n','\r\n' if b'\r\n' in raw else '\n').encode()
        if new!=raw: changes.append((path,new))
    print('NCAA6',counts,'files changed',len(changes))
    if not args.restore and not any(counts.values()): raise RuntimeError('Missing localized loops')
    if args.check and changes: raise RuntimeError('Patch required')
    for path,new in changes: path.write_bytes(new)

