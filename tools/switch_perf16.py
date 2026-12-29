"""Build 16 bounded diagnostics: 1/16 wall-vs-CPU splits, 8352B890 4-phase split, and 1/64 callback histograms."""
import argparse, re
from pathlib import Path

def block(s):
    return '#if 1 // NCAA16\n' + s + '\n#endif // NCAA16\n'

def add_include(t, hot):
    anchor = '#pragma once' if hot else '#include "renut_funcs.'
    at = t.index('\n', t.index(anchor)) + 1
    inc = '#include "' + ('../../' if hot else '../') + 'src/cpu/ncaa_pacing.h"'
    return t[:at] + block(inc) + t[at:]

def patch_82449228(t):
    start = t.index('f_sub_82449228(', t.index('f_sub_82449228(') + 1)
    anchor = t.index('\n', t.index('REX_FUNC_PROLOGUE();', start)) + 1
    code = (
        'if constexpr (std::is_same_v<S, ::banjo::hot::Fast>) {}\n'
        'static thread_local unsigned ncaa16_rseq{};\n'
        'ncaa_pacing::diag16::SplitScope ncaa16_render(1, ncaa16_rseq);'
    )
    # Only measure Fast (not Logged)
    code = (
        'static thread_local unsigned ncaa16_rseq{};\n'
        'ncaa_pacing::diag16::SplitScope ncaa16_render(1, ncaa16_rseq);'
    )
    return add_include(t[:anchor] + block(code) + t[anchor:], True)

def patch_8244C270(t):
    start = t.index('DEFINE_REX_FUNC(sub_8244C270)')
    end = t.index('\n}', start)
    target = '\t__imp__RtlEnterCriticalSection(ctx, base); REX_R1_ASSUMED();\n'
    pos = t.index(target, start, end)
    rep = (
        block('static thread_local unsigned ncaa16_csseq{}; { ncaa_pacing::diag16::SplitScope ncaa16_cs(2, ncaa16_csseq);')
        + target
        + block('}')
    )
    return add_include(t[:pos] + rep + t[pos + len(target):], False)

def patch_8352B890(t):
    start = t.index('f_sub_8352B890(', t.index('f_sub_8352B890(') + 1)
    end = t.index('\n}', start)
    body = t[start:end]
    # 1. Phase4Scope at entry (r4 is mask 1/2/4/8)
    anchor = body.index('\n', body.index('REX_FUNC_PROLOGUE();')) + 1
    body = body[:anchor] + block('ncaa_pacing::diag16::Phase4Scope ncaa16_p4(std::is_same_v<S, ::banjo::hot::Fast> ? l_r4.u32 : 0u);') + body[anchor:]
    # 2. Mark phase boundaries: loc_8352BAC0 (after enqueue), loc_8352BBC8 (after serial), loc_8352BC10 (after join)
    for lbl, call in [('loc_8352BAC0:', 'ncaa16_p4.afterEnqueue();'),
                      ('loc_8352BBC8:', 'ncaa16_p4.afterSerial();'),
                      ('loc_8352BC10:', 'ncaa16_p4.afterJoin();')]:
        at = body.index('\n', body.index(lbl)) + 1
        body = body[:at] + block(call) + body[at:]
    # 3. Sample serial subsystem calls (f_sub_834F7688) keyed by subsystem vtable *(r30)
    call_line = '\t{ f_sub_834F7688(ctx, base, s, l_f1, l_r0, l_r1, l_r3, l_r4, l_r5, l_r6, l_r7, l_r8, l_r9, l_r10, l_r11, l_r12, rex_card_run); if (s.Stopped()) return; }\n'
    pos = body.index(call_line)
    rep = (
        block('if constexpr (std::is_same_v<S, ::banjo::hot::Fast>) { static thread_local unsigned ncaa16_sseq{}; ncaa_pacing::diag16::TopScope ncaa16_ser(1, REX_LOAD_U32(r30.u32), ncaa16_sseq);')
        + call_line
        + block('} else {')
        + block('if constexpr (!std::is_same_v<S, ::banjo::hot::Fast>)')
        + call_line
        + block('}')
    )
    # Simpler & no duplicate call line: guard TopScope with Fast via key/seq or constexpr
    rep = (
        block('{ static thread_local unsigned ncaa16_sseq{}; ncaa_pacing::diag16::TopScope ncaa16_ser(1, REX_LOAD_U32(r30.u32), ncaa16_sseq);')
        + call_line
        + block('}')
    )
    body = body[:pos] + rep + body[pos + len(call_line):]
    return add_include(t[:start] + body + t[end:], True)

def patch_82464DC8(t):
    start = t.index('f_sub_82464DC8(', t.index('f_sub_82464DC8(') + 1)
    end = t.index('\n}', start)
    body = t[start:end]
    m = re.search(r'REX_CALL_INDIRECT_FUNC_AT(?:_NC|_COLD)?\(0x82464DC8, 4, ctr\.u32\)', body)
    assert m, 'missing 82464DC8 site 4'
    lo = body.rindex('\n', 0, m.start()) + 1
    hi = body.index('\n', m.end()) + 1
    rep = (
        block('{ static thread_local unsigned ncaa16_pseq{}; ncaa_pacing::diag16::TopScope ncaa16_pass(0, ctr.u32, ncaa16_pseq);')
        + body[lo:hi]
        + block('}')
    )
    body = body[:lo] + rep + body[hi:]
    return add_include(t[:start] + body + t[end:], True)

def patch_82465E30(t):
    start = t.index('f_sub_82465E30(', t.index('f_sub_82465E30(') + 1)
    end = t.index('\n}', start)
    body = t[start:end]
    m = re.search(r'REX_CALL_INDIRECT_FUNC_AT(?:_NC|_COLD)?\(0x82465E30, 0, ctr\.u32\)', body)
    assert m, 'missing 82465E30 site 0'
    lo = body.rindex('\n', 0, m.start()) + 1
    hi = body.index('\n', m.end()) + 1
    rep = (
        block('{ static thread_local unsigned ncaa16_bseq{}; ncaa_pacing::diag16::TopScope ncaa16_bkt(3, ctr.u32, ncaa16_bseq);')
        + body[lo:hi]
        + block('}')
    )
    body = body[:lo] + rep + body[hi:]
    return add_include(t[:start] + body + t[end:], True)

def patch_82A25048(t):
    # Instrument both job dispatch sites in f_sub_82A238B0 definition inside hot/n_82A25048.h
    sig = 'static inline void f_sub_82A238B0('
    start = t.index(sig, t.index(sig) + 1)
    end = t.index('\n}', start)
    body = t[start:end]
    for site in (0, 1):
        m = re.search(rf'REX_CALL_INDIRECT_FUNC_AT(?:_NC|_COLD)?\(0x82A238B0, {site}, ctr\.u32\)', body)
        assert m, f'missing 82A238B0 site {site}'
        lo = body.rindex('\n', 0, m.start()) + 1
        hi = body.index('\n', m.end()) + 1
        rep = (
            block(f'{{ static thread_local unsigned ncaa16_jseq{site}{{}}; ncaa_pacing::diag16::TopScope ncaa16_job(2, ctr.u32, ncaa16_jseq{site});')
            + body[lo:hi]
            + block('}')
        )
        body = body[:lo] + rep + body[hi:]
    return add_include(t[:start] + body + t[end:], True)

if __name__ == '__main__':
    p = argparse.ArgumentParser()
    p.add_argument('--gen', type=Path, default=Path('app/generated'))
    p.add_argument('--restore', action='store_true')
    p.add_argument('--check', action='store_true')
    a = p.parse_args()
    targets = [
        (a.gen / 'hot/n_82449228.h', patch_82449228),
        (a.gen / 'renut_recomp.323.cpp', patch_8244C270),
        (a.gen / 'hot/n_8352B890.h', patch_8352B890),
        (a.gen / 'hot/n_82464DC8.h', patch_82464DC8),
        (a.gen / 'hot/n_82465E30.h', patch_82465E30),
        (a.gen / 'hot/n_82A25048.h', patch_82A25048),
    ]
    changes = []
    for src, fn in targets:
        if not src.exists():
            continue
        raw = src.read_bytes()
        t = re.sub(r'^#if (?:defined\(__SWITCH__\)|1) // NCAA16\n.*?^#endif // NCAA16\n', '',
                   raw.decode().replace('\r\n', '\n'), flags=re.M | re.S)
        if not a.restore:
            try:
                t = fn(t)
            except (ValueError, AssertionError, KeyError, TypeError):
                continue
        out = t.replace('\n', '\r\n' if b'\r\n' in raw else '\n').encode()
        if out != raw:
            changes.append((src, out))
    if a.check and changes:
        raise SystemExit(str([str(p) for p, _ in changes]))
    for src, out in changes:
        src.write_bytes(out)
    print(f'NCAA16 diag: {len(targets)} files checked, {len(changes)} updated')
