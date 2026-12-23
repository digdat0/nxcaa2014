#define NCAA_POOL_HOST_TEST
#include "ncaa_pacing.h"
#include "ncaa_constant_packet.h"
#include <cassert>
#include <cstdio>
#include <random>
int main() {
  using namespace ncaa_pacing;
  using namespace ncaa_constants;
  JobSample::seq=63;
  {
    JobSample j;
    auto assist=[&](bool job,bool spin) {
      j.beginAssist();
      j.endAssist(job,spin);
    };
    for(int k=0;k<10;++k) {
      assist(false,false);
      assert(!j.probe());
    }
    assist(false,true);
    assert(!j.probe());
    assist(false,true);
    for(int k=0;k<3;++k) assert(j.probe());
    assert(!j.probe());
    assist(true,true);
    assist(false,true);
    assert(!j.probe());
  }
  assert(waits[2].jobs==1 && waits[2].empty==13 && waits[2].probes==3);
  std::mt19937_64 rng(8);
  for(unsigned first=0;first<256;++first) {
    uint64_t span=0;
    for(unsigned end=first;end<256;++end) {
      span |= bit(end/4);
      for(auto mask : {span,~span,rng(),bit(first/4),bit(end/4)})
        assert(touches(mask,first,end-first+1)==bool(span&mask));
    }
  }
  // All combinations of source factor, destination factor and equation.
  for(unsigned v=0;v<8192;++v) {
    unsigned src=v&31, dest=v>>8, op=(v>>5)&7;
    bool ok=dest==0 && op==0 && ((0xf0f3u>>src)&1);
    assert(replacesUnorm(0x10000u|v)==ok);
    assert(replacesUnorm((v<<16)|1)==ok);
    assert(!replacesUnorm((v<<16)|0x101u));
    assert(!replacesUnorm((v<<16)|8u));
  }
  puts("Build 8 bounded probes, sampling, literal ranges and blend equations passed");
}
