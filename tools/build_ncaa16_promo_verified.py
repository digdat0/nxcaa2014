"""Build Performance 16 (Build 14 baseline + 343 indirect promotions + 53 no-cache + ncaa16 diag) into out/perf16_promo."""
from pathlib import Path
import os, sys, subprocess, hashlib, shutil

os.chdir(Path(__file__).resolve().parents[1])
dst = Path('out/perf16_promo')
dst.mkdir(parents=True, exist_ok=True)
src = Path('app/out/switch-pgo-use')
cfg = Path('out/perf14/renut.toml').read_bytes()
assert hashlib.sha256(cfg).hexdigest() == '7a0fed02f7caa9321a1c58765b34b77f4b817e22a66871ab2b2442ae373fdbea'

with (dst / 'release.log').open('wb') as log:
    subprocess.run(
        ['cmd.exe', '/d', '/c', r'tools\build_switch_release.bat'],
        env=dict(os.environ, JOBS='2'),
        stdout=log, stderr=subprocess.STDOUT, check=True,
    )

for name in ['renut', 'renut.map', 'nxcaa2014.nro']:
    shutil.copy2(src / name, dst / name)
(dst / 'renut.toml').write_bytes(cfg)

nro = (dst / 'nxcaa2014.nro').read_bytes()
assert nro[16:20] == b'NRO0' and b'[ncaa16] split 1/16' in nro and b'bucket_82465E30' in nro
output = subprocess.check_output(
    [sys.executable, '-B', 'tools/check_ncaa_predictor.py', str(dst / 'renut'),
     '--baseline', 'out/pool-gpu-diag-c735da86/renut'],
    text=True,
)
assert 'Build ID: ' + nro[64:84].hex() in output
output += '\nNRO SHA256 ' + hashlib.sha256(nro).hexdigest() + '\nTest C SHA256 ' + hashlib.sha256(cfg).hexdigest()
(dst / 'verified.txt').write_text(output)
print(output[-350:])
