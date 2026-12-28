"""Host unit test for Build 16 bounded diagnostics and restored Build 14 backoff/cadence."""
import subprocess, tempfile
from pathlib import Path

app = Path(__file__).resolve().parents[1] / 'app'
# Verify generated hooks exist in all 5 target files
for rel, marker in [
    ('generated/hot/n_82449228.h', 'ncaa16_render(1,'),
    ('generated/renut_recomp.323.cpp', 'ncaa16_cs(2,'),
    ('generated/hot/n_8352B890.h', 'ncaa16_p4('),
    ('generated/hot/n_82464DC8.h', 'ncaa16_pass(0,'),
    ('generated/hot/n_82A25048.h', 'ncaa16_job(2,'),
]:
    txt = (app / rel).read_text(errors='ignore')
    assert marker in txt, f'Missing {marker} in {rel}'
    assert '// NCAA15' not in txt, f'Stale NCAA15 marker in {rel}'

code = r'''
#define NCAA_POOL_HOST_TEST
#include "ncaa_pacing.h"
#include "ncaa_submission.h"
#include <cassert>
#include <cstdio>

int main() {
  using namespace ncaa_pacing;
  // 1. Verify Build 14 backoff restored (max 3 probes, not 8)
  {
    JobSample w;
    for (int i = 1; i <= 20; ++i) {
      w.beginAssist();
      w.endAssist(false, true);
      int n = 0;
      while (w.probe()) ++n;
      assert(n == (i < 2 ? 0 : 3));
    }
    w.beginAssist();
    w.endAssist(true, true);
    assert(!w.probe());
  }
  // 2. Verify Build 14 immediate cadence (pieces cap 4, reset on swap)
  {
    ncaa_submission::Cadence c;
    int kicks = 0;
    for (int i = 0; i < 1200; ++i) kicks += c.immediate(200);
    assert(kicks == 4);
    c.swap();
    kicks = 0;
    for (int i = 0; i < 1200; ++i) kicks += c.immediate(200);
    assert(kicks == 4);
  }
  // 3. Verify diag16 SplitScope (1/16 sampling)
  {
    unsigned seq = 0;
    for (int i = 0; i < 32; ++i) {
      diag16::SplitScope s(1, seq);
    }
    assert(diag16::splits[1].n.load() == 2);
  }
  // 4. Verify diag16 Phase4Scope (1/16 sampling across masks 1/2/4/8)
  {
    for (int i = 0; i < 64; ++i) {
      uint32_t m = 1u << (i & 3);
      diag16::Phase4Scope p(m);
      p.afterEnqueue();
      p.afterSerial();
      p.afterJoin();
    }
    uint64_t tot = 0;
    for (auto &p : diag16::phase4) tot += p.n.load();
    assert(tot == 4);
  }
  // 5. Verify diag16 TopTable (1/64 sampling + overflow safety)
  {
    unsigned seq = 0;
    for (int i = 0; i < 64 * 40; ++i) {
      uint32_t k = 0x82000000u + uint32_t(i % 40) * 4u;
      diag16::TopScope t(0, k, seq);
    }
    uint64_t calls = 0;
    for (auto &e : diag16::tables[0].slots) calls += e.calls.load();
    assert(calls == 40);
  }
  puts("NCAA16 host tests passed: Build 14 backoff/cadence + 1/16 splits + 4-phase + 1/64 top histograms");
  return 0;
}
'''
with tempfile.TemporaryDirectory() as td:
    d = Path(td)
    (d / 'check.cpp').write_text(code)
    subprocess.run([
        'g++', '-std=c++20', '-O2', '-static',
        '-I' + str(app / 'src/cpu'),
        '-I' + str(app / 'src/renut_engine/gpu'),
        str(d / 'check.cpp'), '-o', str(d / 'check.exe')
    ], check=True)
    subprocess.run([str(d / 'check.exe')], check=True)
