"""Run the production portable converter with the same packet and pacing headers."""
from pathlib import Path
from tempfile import TemporaryDirectory
import subprocess
root=Path(__file__).resolve().parents[1]
gpu=root/'app/src/renut_engine/gpu'
src=(gpu/'banjo_renut_record.cpp').read_text()
start=src.index('void SwapWordsInPlace(')
with TemporaryDirectory() as tmp:
    exe=Path(tmp,'test.exe')
    Path(tmp,'swap_words.inc').write_text(src[start:src.index('\n}',start)+2])
    subprocess.run(['g++','-std=c++20','-O2','-static','-I'+tmp,'-I'+str(gpu),
                    '-I'+str(root/'app/src/cpu'),str(root/'tools/test_ncaa_perf7.cpp'),'-o',str(exe)],check=True)
    subprocess.run([str(exe)],check=True)
