"""Build Switch Round 1 (PGO-1 instrumented + stack profiler + Phase 2-4 base optimizations) into out/perf17_pgo1."""
from pathlib import Path
import hashlib, os, shutil, subprocess, sys

os.chdir(Path(__file__).resolve().parents[1])
dst = Path('out/perf17_pgo1')
dst.mkdir(parents=True, exist_ok=True)
src = Path('app/out/switch-pgo-gen')

base_cfg_bytes = Path('out/perf14/renut.toml').read_bytes()
assert hashlib.sha256(base_cfg_bytes).hexdigest() == '7a0fed02f7caa9321a1c58765b34b77f4b817e22a66871ab2b2442ae373fdbea'

round1_extra = (
    '\r\n# Phase 1-4 base prompt optimizations (verified on PC & Switch logs)\r\n'
    'renut_edram_stencil = false\r\n'
    'sasrt_gpu_skip_cull_both = false\r\n'
    'banjo_renut_deferred_chain = true\r\n'
    '# Round 1 stack profiler ON so profile_by_thread.py / profile_run_breakdown.py measure exact >=15% hand-native share\r\n'
    'switch_profile_stacks = true\r\n'
).encode('utf-8')
cfg_bytes = base_cfg_bytes + round1_extra

env = dict(
    os.environ,
    JOBS='2',
    IN_PLACE='ON',
    CMAKE_EXTRA='-DBLUR_NEAR_EXACT=ON -DBLUR_NX_ONLY=REX_NX_SNAN_PASS;REX_NX_DIV_NO_CHECK;REX_NX_XER_SO_ZERO;REX_NX_NO_TRAPS',
)

with (dst / 'pgo1.log').open('wb') as log:
    subprocess.run(
        ['cmd.exe', '/d', '/c', r'tools\build_switch_pgo_record.bat'],
        env=env,
        stdout=log, stderr=subprocess.STDOUT, check=True,
    )

for name in ['renut', 'renut.map', 'nxcaa2014.nro']:
    shutil.copy2(src / name, dst / name)
(dst / 'renut.toml').write_bytes(cfg_bytes)

nro = (dst / 'nxcaa2014.nro').read_bytes()
assert nro[16:20] == b'NRO0' and b'[ncaa16] split 1/16' in nro and b'bucket_82465E30' in nro

pred_out = subprocess.check_output(
    [sys.executable, '-B', 'tools/check_ncaa_predictor.py', str(dst / 'renut'),
     '--baseline', 'out/pool-gpu-diag-c735da86/renut'],
    text=True,
)
assert 'Build ID: ' + nro[64:84].hex() in pred_out

fctx_out = subprocess.check_output(
    [sys.executable, '-B', 'tools/fixed_ctx_check.py', str(dst / 'renut')],
    text=True,
)

verified = (
    pred_out.strip()
    + '\n\n=== fixed_ctx_check.py ===\n' + fctx_out.strip()
    + '\n\nNRO SHA256 ' + hashlib.sha256(nro).hexdigest()
    + '\nNRO Size ' + str(len(nro))
    + '\nTOML SHA256 ' + hashlib.sha256(cfg_bytes).hexdigest()
    + '\n'
)
(dst / 'verified.txt').write_text(verified, encoding='utf-8')
print(verified[-700:])
