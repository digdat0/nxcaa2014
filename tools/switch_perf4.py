"""Switch hot copies only. Leave Logged, Counting and original functions intact."""
import argparse
from pathlib import Path
import re

def mix(offset):
    # Leave the last 128 bytes to the PPC loop for exact live-out registers.
    return '''
    const uint32_t src = l_r10.u32 - OFFSET, dst = r11.u32 - OFFSET;
    const uint32_t bytes = r30.u32 - src;
    if (bytes >= 256 && bytes <= 4096 && !((bytes & 127) | ((src | dst) & 15)) &&
        src <= 0xffffffffu - bytes && dst <= 0xffffffffu - bytes &&
        (src == dst || src + bytes <= dst || dst + bytes <= src)) {
        ctx.fpscr.enableFlushMode();
        const auto gain = simde_mm_load_ps(l_v0.f32);
        const uint32_t count = bytes - 128;
        REX_CARD(dst);
        REX_CARD(dst + count - 1);
        for (uint32_t i = 0; i < count; i += 64) {
            // The stack gain is splatted. Reverse bytes per float only,
            // keeping both input streams in memory lane order.
            #pragma GCC unroll 4
            for (uint32_t j = 0; j < 64; j += 16) {
                const auto a = vrev32q_u8(vld1q_u8((const uint8_t*)REX_RAW_ADDR(src + i + j)));
                auto *out = (uint8_t*)REX_RAW_ADDR(dst + i + j);
                const auto b = vrev32q_u8(vld1q_u8(out));
                const auto sum = REX_VMADDFP(gain, simde__m128_from_neon_f32(vreinterpretq_f32_u8(a)), simde__m128_from_neon_f32(vreinterpretq_f32_u8(b)));
                vst1q_u8(out, vrev32q_u8(vreinterpretq_u8_f32(simde__m128_to_neon_f32(sum))));
            }
        }
        l_r10.u64 += count;
        r11.u64 += count;
    }
'''.replace('OFFSET',str(offset))

def sections(obj, index, limit, offset, nullable):
    # Skip only a prefix of invisible entries. Process at least the last
    # section in the regular loop, which overwrites all touched scratch regs.
    return f'''
    const auto list = REX_LOAD_D_U32({obj}.u32, 12);
    while ({index}.s32 < {limit}.s32 - 1) {{
        const auto section = REX_LOAD_U32(list + {offset}.u32);
        if ({limit}.s32 - {index}.s32 > 8) {{
            const auto next = REX_LOAD_U32(list + {offset}.u32 + 32);
            if (next) REX_PREFETCH(next + 204u, 0);
        }}
        if ({'section && ' if nullable else ''}REX_LOAD_D_U8(section, 204)) break;
        ++{index}.s64;
        {offset}.s64 += 4;
    }}
'''

patches = dict(CF74=mix(32), D2C8=mix(0),
               stadium=sections('r30','r26','r22','r27',True),
               seats=sections('r31','r29','r28','r30',False))
labels = dict(CF74='82BBCF74', D2C8='82BBD2C8', stadium='824674EC', seats='82464760')
marker = re.compile(r'^#if defined\(__SWITCH__\) // NCAA4\n.*?^#endif // NCAA4\n',re.M|re.S)
def apply(t,k):
    tag='loc_'+labels[k]+':\n\ts.Hit('
    if tag not in t: return t
    assert t.count(tag)==1
    pos=t.index(tag)
    if k in ('seats','stadium'):
        pos=t.index('REX_LOOP_BARRIER_W();',pos)+len('REX_LOOP_BARRIER_W();\n')
    else:
        loop=t[pos:t.index('goto loc_'+labels[k],pos)]
        assert loop.count('REX_VMADDFP(')==8 and 'r30.u32' in loop and 'l_v0.f32' in loop
    block='#if defined(__SWITCH__) // NCAA4\nif constexpr (std::is_same_v<S, ::banjo::hot::Fast>) {'+patches[k]+'}\n#endif // NCAA4\n'
    return t[:pos]+block+t[pos:]

if __name__=='__main__':
    p=argparse.ArgumentParser()
    p.add_argument('--gen',type=Path,default=Path('app/generated'))
    p.add_argument('--restore',action='store_true')
    p.add_argument('--check',action='store_true')
    args=p.parse_args()
    counts=dict.fromkeys(labels,0)
    for path in (args.gen/'hot').glob('n_*.h'):
        raw=path.read_bytes()
        if not any(v.encode() in raw for v in labels.values()) and b'NCAA4' not in raw: continue
        t=marker.sub('',raw.decode().replace('\r\n','\n'))
        if not args.restore:
            for k in labels:
                out=apply(t,k)
                counts[k]+=int(out!=t)
                t=out
        new=t.replace('\n','\r\n' if b'\r\n' in raw else '\n').encode()
        if new!=raw:
            if args.check: raise RuntimeError(str(path))
            path.write_bytes(new)
    print('NCAA4',counts)
    if not args.restore and not all(counts.values()): raise RuntimeError('Missing hot loops')
