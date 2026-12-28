"""Build Switch Release Candidate (perf19_rel): PGO-use + LTO (4 jobs) +
48 PC-verified genuine leaf/compute hand natives (0 indirect calls, SSASR_MEMBER_REFS_HAND=1) +
42 fixed prefetch rules + 40 silent stores + clean renut.toml (deferred_chain=false, profile_stacks=false)."""
from pathlib import Path
import hashlib, os, shutil, subprocess, sys

os.chdir(Path(__file__).resolve().parents[1])
dst = Path('out/perf19_rel')
dst.mkdir(parents=True, exist_ok=True)
src = Path('app/out/switch-pgo-use')

base_cfg_bytes = Path('out/perf14/renut.toml').read_bytes()
assert hashlib.sha256(base_cfg_bytes).hexdigest() == '7a0fed02f7caa9321a1c58765b34b77f4b817e22a66871ab2b2442ae373fdbea'

clean_extra = (
    '\r\n# perf19 clean release (deferred_chain OFF, stack sampler OFF)\r\n'
    'renut_edram_stencil = false\r\n'
    'sasrt_gpu_skip_cull_both = false\r\n'
    'banjo_renut_deferred_chain = false\r\n'
    'switch_profile_stacks = false\r\n'
).encode('utf-8')
cfg_bytes = base_cfg_bytes + clean_extra

prof_extra = (
    '\r\n# perf19 stack-profile check (verify >=15.0% hand-native gate on release ELF)\r\n'
    'renut_edram_stencil = false\r\n'
    'sasrt_gpu_skip_cull_both = false\r\n'
    'banjo_renut_deferred_chain = false\r\n'
    'switch_profile_stacks = true\r\n'
).encode('utf-8')
prof_cfg_bytes = base_cfg_bytes + prof_extra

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
(dst / 'renut_profile.toml').write_bytes(prof_cfg_bytes)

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
    f'Switch Release Candidate (perf19_rel) Verification\n'
    f'Build ID: {nro[64:84].hex()}\n'
    f'NRO Path: out/perf19_rel/nxcaa2014.nro\n'
    f'NRO Size: {len(nro)} bytes\n'
    f'NRO SHA256: {hashlib.sha256(nro).hexdigest()}\n'
    f'TOML Size: {len(cfg_bytes)} bytes\n'
    f'TOML SHA256: {hashlib.sha256(cfg_bytes).hexdigest()}\n'
    f'Prefetch Rules: {len(rules)}\n'
    f'Silent Stores: {len(silent)}\n'
    f'Hand Natives: {len(hands)}\n\n'
    f'=== fixed_ctx_check ===\n{fctx_out}\n'
    f'=== pgo_profile_check ===\n{pgo_chk}\n'
)
(dst / 'verified.txt').write_text(verified, encoding='utf-8')
print(verified)
