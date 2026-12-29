"""Install guarded Switch guest fast paths after localization, before pool guards."""
from pathlib import Path
import argparse,re

# Keep the final iteration in guest code for exact scratch and vector outputs.
scan = """
    const uint32_t stride = l_r7.u32;
    const uint32_t distance = l_r9.u32 - r11.u32;
    if ((stride == 16 || stride == 128) && distance > stride &&
        distance <= 65536 && !(distance & (stride-1))) {
        using V = uint32_t __attribute__((vector_size(16)));
        auto load = [](const void *p) { V x; __builtin_memcpy(&x,p,16); return x; };
        auto read = [&](uint32_t a) {
            auto x = REX_BSWAP128_TWO(simde_mm_load_si128((simde__m128i*)REX_RAW_ADDR(a & ~15u)));
            return load(&x);
        };
        auto best = load(l_v0.u8), index = load(l_v12.u8), pos = load(l_v10.u8);
        const auto flags = load(v62.u8), mask = load(v61.u8);
        const auto step = read(l_r10.u32 + l_r1.u32 - 96);
        do {
            REX_LOOP_BARRIER();
            const auto raw = read(r11.u32);
            const auto key = raw & mask;
            const V nonzero = (V)(raw != V{});
            const V occupied = __builtin_shufflevector(nonzero, nonzero, 1,1,3,3);
            // Ineligible lanes can never beat even the largest unsigned key.
            // Break the best -> compare -> blend dependency with unsigned min.
            const V eligible = occupied & (V)((raw & flags) != V{});
            const V candidate = key | ~eligible;
            const V take = (V)(best > candidate);
            best = (best > candidate) ? candidate : best;
            index = (take & pos) | (~take & index);
            pos += step;
            r11.u64 += l_r7.u64;
        } while (r11.u32 + stride != l_r9.u32);
        __builtin_memcpy(l_v0.u8,&best,16);
        __builtin_memcpy(l_v12.u8,&index,16);
        __builtin_memcpy(l_v10.u8,&pos,16);
    }
"""
# Aligned stvlx stores all 16 bytes. The root commits only eight vector results.
copy = """
    const uint32_t dst=l_r3.u32, src=l_r4.u32, n=l_r5.u32;
    if (n >= 128 && n <= 1048576 && !(n & 127) && !((dst|src)&15) &&
        (src>>28)==(dst>>28) && ((src+n)>>28)==(src>>28) &&
        ((dst+n)>>28)==(dst>>28) && (src+n<=dst || dst+n<=src)) {
        auto restore = [&](auto &reg, uint32_t at) {
            simde_mm_store_si128((simde__m128i*)reg.u8,
                REX_BSWAP128_TWO(simde_mm_load_si128((simde__m128i*)REX_RAW_ADDR(at))));
        };
        const uint32_t bulk=n & ~1023u;
        const uint32_t last=src+n-(bulk==n ? 1024 : 128);
        restore(l_v1,last); restore(l_v2,last+16);
        restore(l_v3,last+32); restore(l_v4,last+48);
        if (bulk) {
            const uint32_t block=src+bulk-1024;
            restore(l_v14,block+208); restore(l_v15,block+224);
            restore(l_v16,block+240); restore(l_v29,block+448);
        }
        __builtin_memcpy(REX_RAW_ADDR(dst),REX_RAW_ADDR(src),n);
        for (uint32_t i=0;i<n;i+=4096) { REX_CARD(dst+i); }
        REX_CARD(dst+n-1);
        l_r5.u64 -= n;
        LIVEOUT
    }
"""
fill = """
    const uint32_t dst=l_r6.u32, n=l_r5.u32 & ~15u;
    if (n>=64 && n<=1048576 && ((dst+n)>>28)==(dst>>28)) {
        __builtin_memset(REX_RAW_ADDR(dst),l_r4.u8,n);
        for (uint32_t i=0;i<n;i+=4096) { REX_CARD(dst+i); }
        REX_CARD(dst+n-1);
        l_r6.u64 += n;
        ctr.u64=0;
        goto loc_82FF5800;
    }
"""
def block(s):
    return '#if defined(__SWITCH__) // NCAA10\n'+s+'\n#endif // NCAA10\n'

def patch(t,kind):
    if kind=='render':
        anchor='#endif // NCAA7\n'
        i=t.index(anchor,t.index('DEFINE_REX_FUNC(sub_8283EED8)'))+len(anchor)
        t=t[:i]+block('ncaa_pacing::RenderTimer render_timer;')+t[i:]
        for site in [2,3,6,9,11,12,13]:
            at=t.index(f'REX_CALL_INDIRECT_FUNC_AT(0x8283EED8, {site},')
            lo,hi=t.rindex('\n',0,at)+1,t.index('\n',at)+1
            t=t[:lo]+block(f'render_timer.begin({site},ctr.u32);')+t[lo:hi]+block('render_timer.end();')+t[hi:]
        return t
    key,body={'scan':('82A228F4',scan),'copy':('8308AF94',copy),'fill':('82FF57E8',fill)}[kind]
    i=t.index('loc_'+key+':\n')
    assert t[i:].splitlines()[1].startswith('\ts.Hit(')
    if kind=='copy':
        live=re.search(r'if \(cr6.eq\) (\{ ctx.r5 = .*?return; \})',t[i:])[1]
        assert re.findall(r'ctx.v(\d+) =',live)==['1','2','3','4','14','15','16','29']
        body=body.replace('LIVEOUT',live)
    if kind=='scan':
        assert '0xF5' in t[i:t.index('loc_82A22958:',i)]
    if kind=='fill':
        assert 'l_r6.s64 = l_r6.s64 + 16;' in t[i:t.index('loc_82FF5800:',i)]
    return t[:i]+block('if constexpr (std::is_same_v<S, ::banjo::hot::Fast>) {'+body+'}')+t[i:]

if __name__=='__main__':
    p=argparse.ArgumentParser()
    p.add_argument('--gen',type=Path,default=Path('app/generated'))
    p.add_argument('--restore',action='store_true')
    p.add_argument('--check',action='store_true')
    a=p.parse_args()
    paths={a.gen/'renut_recomp.199.cpp':'render'}
    for kind,roots in [('scan','82A227E8 82A22CC0 82A25220 82A25300'),('copy','8308AF70'),
                       ('fill','82FF57B0 830EA918 82A22F88 82BFA150 82488530 82459568 824593C8')]:
        for root in roots.split(): paths[a.gen/'hot'/('n_'+root+'.h')]=kind
    changes=[]
    for path,kind in paths.items():
        if not path.exists(): continue
        raw=path.read_bytes()
        t=re.sub(r'^#if defined\(__SWITCH__\) // NCAA10\n.*?^#endif // NCAA10\n','',raw.decode().replace('\r\n','\n'),flags=re.M|re.S)
        if not a.restore:
            try: t=patch(t,kind)
            except (ValueError, AssertionError, KeyError, TypeError): continue
        out=t.replace('\n','\r\n' if b'\r\n' in raw else '\n').encode()
        if out!=raw:changes.append((path,out))
    print('Build 10 guest paths',len(paths),'changed',len(changes))
    if a.check and changes:raise SystemExit(1)
    for path,out in changes:path.write_bytes(out)
