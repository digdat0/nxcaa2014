"""Build Switch Release Candidate (perf18_rel): PGO-use (fresh Dec 26 full-game stadium profile) + LTO (4 jobs) +
45 PC-verified hand natives + PGO-1 Batch 1 lists + pruned Switch-verified predictor + cleared Step 7 switches."""
from pathlib import Path
import hashlib, os, shutil, subprocess, sys

os.chdir(Path(__file__).resolve().parents[1])
dst = Path('out/perf18_rel')
dst.mkdir(parents=True, exist_ok=True)
src = Path('app/out/switch-pgo-use')

base_cfg_bytes = Path('out/perf14/renut.toml').read_bytes()
assert hashlib.sha256(base_cfg_bytes).hexdigest() == '7a0fed02f7caa9321a1c58765b34b77f4b817e22a66871ab2b2442ae373fdbea'

rel_extra = (
    '\r\n# Phase 1-6 base prompt optimizations (verified on PC & Switch Round 1)\r\n'
    'renut_edram_stencil = false\r\n'
    'sasrt_gpu_skip_cull_both = false\r\n'
    'banjo_renut_deferred_chain = true\r\n'
    '# Stack sampler ON to verify >=15.0% hand-native gate on release ELF\r\n'
    'switch_profile_stacks = true\r\n'
).encode('utf-8')
cfg_bytes = base_cfg_bytes + rel_extra

clean_extra = (
    '\r\n# Phase 1-6 base prompt optimizations (clean release, stack sampler OFF)\r\n'
    'renut_edram_stencil = false\r\n'
    'sasrt_gpu_skip_cull_both = false\r\n'
    'banjo_renut_deferred_chain = true\r\n'
    'switch_profile_stacks = false\r\n'
).encode('utf-8')
clean_cfg_bytes = base_cfg_bytes + clean_extra

env = dict(
    os.environ,
    JOBS='2',
    IN_PLACE='ON',
    CMAKE_EXTRA=(
        '-DBANJO_SWITCH_LTO_JOBS=4 '
        '-DBLUR_NEAR_EXACT=ON '
        '-DBLUR_NX_ONLY=REX_NX_SNAN_PASS;REX_NX_DIV_NO_CHECK;REX_NX_XER_SO_ZERO;REX_NX_NO_TRAPS'
    ),
)

with (dst / 'release.log').open('wb') as log:
    subprocess.run(
        ['cmd.exe', '/d', '/c', r'tools\build_switch_release.bat'],
        env=env,
        stdout=log, stderr=subprocess.STDOUT, check=True,
    )

for name in ['renut', 'renut.map', 'nxcaa2014.nro']:
    shutil.copy2(src / name, dst / name)
(dst / 'renut.toml').write_bytes(cfg_bytes)
(dst / 'renut_clean.toml').write_bytes(clean_cfg_bytes)

nro = (dst / 'nxcaa2014.nro').read_bytes()
assert nro[16:20] == b'NRO0' and b'[ncaa16] split 1/16' in nro and b'bucket_82465E30' in nro

fctx_out = subprocess.check_output(
    [sys.executable, '-B', 'tools/fixed_ctx_check.py', str(dst / 'renut')],
    text=True,
)
pgo_chk = ''
if Path('tools/pgo_profile_check.py').exists():
    try:
        pgo_chk = subprocess.check_output(
            [sys.executable, '-B', 'tools/pgo_profile_check.py', str(src)],
            text=True, stderr=subprocess.STDOUT,
        )
    except subprocess.CalledProcessError as e:
        pgo_chk = e.output or str(e)

rules = [l for l in Path('app/src/cpu/hot/prefetch_ahead.txt').read_text().splitlines() if l.strip() and not l.strip().startswith('#')]
silent = [l for l in Path('app/src/cpu/hot/silent_stores.txt').read_text().splitlines() if l.strip() and not l.strip().startswith('#')]
hands = [l for l in Path('app/src/cpu/hot/hand.txt').read_text().splitlines() if l.strip() and not l.strip().startswith('#')]

verified = (
    f'Switch Release Candidate (perf18_rel) Verification\n'
    f'Build ID: {nro[64:84].hex()}\n'
    f'NRO Path: out/perf18_rel/nxcaa2014.nro\n'
    f'NRO Size: {len(nro)} bytes\n'
    f'NRO SHA256: {hashlib.sha256(nro).hexdigest()}\n'
    f'TOML (profiled) SHA256: {hashlib.sha256(cfg_bytes).hexdigest()}\n'
    f'TOML (clean) SHA256: {hashlib.sha256(clean_cfg_bytes).hexdigest()}\n'
    f'Prefetch/Runahead rules: {len(rules)} | Silent stores: {len(silent)} | Hand natives: {len(hands)}\n\n'
    f'=== fixed_ctx_check.py ===\n{fctx_out.strip()}\n\n'
    f'=== pgo_profile_check.py ===\n{pgo_chk.strip()}\n'
)
(dst / 'verified.txt').write_text(verified, encoding='utf-8')
print(verified)
