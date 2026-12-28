"""Exercise the Switch producer and worker against full uniform writes."""
from pathlib import Path
import subprocess,tempfile
gpu=Path(__file__).resolve().parents[1]/'app/src/renut_engine/gpu'
draw=(gpu/'render/draw.cpp').read_text()
start=draw.index('  if (packed && push && !verify)')
body=draw[start:draw.index(' else\n  if (packed && push)',start)]
worker=(gpu/'banjo_renut_record.cpp').read_text()
start=worker.index('void SwapWordsInPlace(')
swap=worker[start:worker.index('\n}',start)+2]
code=r'''
#include "ncaa_stage13.h"
#include <array>
#include <random>
#include <cassert>
#include <cstdio>
using Page=std::array<uint8_t,4096>;
struct Source {
  Page data[2]{};
  uint64_t inherit{};
  const uint8_t *Register(unsigned r){
    return data[bool(inherit & ncaa_constants::bit(r/4))].data()+16*r;
  }
} constants;
namespace banjo::renut_gpu {
bool mode;
bool ConstNanFlushOn(){return mode;}
namespace record {
uint8_t buffer[4128];
unsigned length;
uint8_t *EmitInline(unsigned op,unsigned bytes){
 assert(op==58 && bytes<=sizeof(buffer));
 length=bytes;
 return buffer;
}
void EmitDone(){}
}
}
#include "swap.inc"
int main(){
 std::mt19937_64 rng(13);
 constexpr unsigned kFloatConstantsUboBytes=4096;
 struct {uint64_t address;} g_pushed_buffers{4096};
 struct State {uint64_t packet_valid{};} states[2]{};
 bool packed=true,verify=false;
 unsigned g_ncaa_packets=0;
 ncaa13::Stage stage;
 Page gpu[2]{},expected[2]{};
 uint64_t traffic=0,raw=0;
 for(unsigned n=0;n<100000;++n){
    unsigned slot=rng()%2;
    auto &last=states[slot];
    uint64_t ubo=g_pushed_buffers.address+slot*4096;
    if(n%501==0){
       g_pushed_buffers.address+=8192;
       ubo+=8192;
       states[0]=states[1]=State{};
    }
    if(n%7==0){
       unsigned i=rng()%64;
       last.packet_valid &= ~ncaa_constants::bit(i);
       expected[slot][i*64]=gpu[slot][i*64]=rng();
    }
    banjo::renut_gpu::mode=(n/99)%2;
    constants.inherit=rng();
    uint64_t push=n%4 ? rng() : ~uint64_t(0);
    if(n%11==0) push=ncaa_constants::bit(n%64);
    unsigned pushed_bytes=0;
    #include "body.inc"
    namespace rec=banjo::renut_gpu::record;
    assert(rec::length==32+pushed_bytes);
    for(unsigned i=0;i<64;i++) if(push & ncaa_constants::bit(i)){
       auto *p=expected[slot].data()+64*i;
       std::memcpy(p,constants.Register(4*i),64);
       SwapWordsInPlace(p,64,banjo::renut_gpu::mode);
       raw+=64;
    }
    for(int i=0;i<12;i++) constants.data[rng()%2][rng()%4096]=rng();
    unsigned limit=0;
    stage.play(rec::buffer,[&](uint64_t addr,unsigned size,unsigned at,const uint8_t *p,unsigned bytes){
        assert(addr==ubo && size==4096 && at>=limit && at+bytes<=size);
        assert(bytes && !(at%16) && !(bytes%16));
        limit=at+bytes;
        traffic+=bytes;
        std::memcpy(gpu[slot].data()+at,p,bytes);
    },SwapWordsInPlace);
    assert(expected[slot]==gpu[slot]);
 }
 assert(g_ncaa_packets==100000 && stage.omitted && stage.trimmed && ncaa13::plans.hits);
 assert(raw-traffic==stage.omitted*64+stage.trimmed);
 puts("100000 packets passed, including source mutation, literals, address changes and byte totals");
}
'''
with tempfile.TemporaryDirectory() as tmp:
    p=Path(tmp)
    # Exercise the fused Switch path with portable NEON intrinsics on x64.
    if '--neon' in __import__('sys').argv:
        arm=(gpu/'ncaa_stage13.h').read_text().replace('__aarch64__','NCAA14_TEST_NEON')
        simde=gpu.parents[3]/'sdk/thirdparty/simde/simde/arm/neon.h'
        prefix='#define SIMDE_ENABLE_NATIVE_ALIASES\n#define NCAA14_TEST_NEON\n#include <simde/arm/neon.h>\n'
        (p/'ncaa_stage13.h').write_text(prefix+arm)
    (p/'test.cpp').write_text(code)
    (p/'body.inc').write_text(body)
    (p/'swap.inc').write_text(swap)
    subprocess.run(['g++','-static','-std=c++20','-O2','-I'+str(p),'-I'+str(gpu),'-I'+str(gpu.parents[3]/'sdk/thirdparty/simde'),str(p/'test.cpp'),'-o',str(p/'test.exe')],check=True)
    subprocess.run([str(p/'test.exe')],check=True)
