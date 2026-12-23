"""Run from a VS developer shell with cl on PATH."""
from pathlib import Path
import re
import subprocess
import tempfile

tools = Path(__file__).resolve().parent
leaves = []
for path in (tools.parent / 'app/generated').glob('renut_recomp.*cpp'):
    data = path.read_bytes()
    if b'DEFINE_REX_FUNC(sub_82A225' in data:
        leaves.extend(re.findall(rb'^DEFINE_REX_FUNC\(sub_82A225(?:08|28)\).*?^\}', data, re.M | re.S))
assert len(leaves) == 2 and all(b'NCAA_SWITCH_POOL(' in leaf for leaf in leaves)
with tempfile.TemporaryDirectory() as tmp:
    Path(tmp, 'pool_leaves.inc').write_bytes(b'\n'.join(leaves))
    subprocess.run(['cl', '/nologo', '/std:c++20', '/EHsc', '/O2', '/I' + tmp,
                    str(tools / 'test_switch_pools.cpp')], cwd=tmp, check=True)
    subprocess.run([str(Path(tmp, 'test_switch_pools.exe'))], cwd=tmp, check=True, timeout=90)
