"""Run the compact packet producer against the whole-group filter and stage converter."""
from pathlib import Path
import subprocess, tempfile
root=Path(__file__).resolve().parents[1]
gpu=root/'app/src/renut_engine/gpu'
src=(gpu/'render/draw.cpp').read_text()
start=src.index('  if (packed && push) {')
body=src[start:src.index(' else\n#endif',start)]
copy=src.index('inline void CopyGroupRaw(')
code=r'''
#include "ncaa_perf9.h"
#include "ncaa_constant_packet.h"
#include <array>
#include <random>
#include <cassert>
#include <cstdio>
using u8=uint8_t;
using u32=uint32_t;
constexpr u32 kConstantGroupBytes=64,kFloatConstantsUboBytes=4096;
using Page=std::array<u8,4096>;
struct Source { Page data; const u8* Register(unsigned r) {return data.data()+16*r;} } constants;
struct Cache { u8 bytes[4096]; uint64_t packet_valid; } last;
namespace banjo::renut_gpu {
bool flushMode=false;
bool ConstNanFlushOn() {return flushMode;}
namespace record {
u8 buffer[4200];
struct Cursor { u8 *wp,*publish_at; unsigned commands,publish_commands; bool due; } g_emit;
u8* EmitInline(uint16_t op, unsigned bytes) {
 assert(bytes+8<=sizeof(buffer));
 g_emit.commands++;
 g_emit.wp=buffer+8+bytes;
 return buffer+8;
}
void EmitDone() {}
}
}
#include "copy.inc"
#include "swap.inc"
int main(){
 namespace mock=banjo::renut_gpu::record;
 using namespace ncaa_constants;
 std::mt19937_64 rand(9);
 Page device{},ref{};
 bool packed=true,tracked=true;
 uint64_t g_ncaa_candidates=0,g_ncaa_packets=0,g_ncaa_omitted=0,g_n8_replay=0,ubo=123;
 for(unsigned i=0;i<50000;i++){
   if(i==25000) {
     banjo::renut_gpu::flushMode=true;
     last.packet_valid=0;
   }
   mock::g_emit={mock::buffer,mock::buffer+2048,0,1+unsigned(i%3),false};
   for(int j=0;j<16;j++) constants.data[rand()%4096]=u8(rand());
   last.packet_valid &= rand() | rand();
   uint64_t requested=i%7==0?~0ull:i%7==1?0:rand();
   uint64_t push=requested,pending=~0ull,pushed_bytes=0;
   const auto expected=filter(requested,last.packet_valid,last.bytes,[&](unsigned g){return constants.Register(4*g);});
   for(unsigned g=0;g<64;g++) if(requested&bit(g))
   {
     std::memcpy(ref.data()+64*g,constants.Register(4*g),64);
     SwapWordsInPlace(ref.data()+64*g,64,banjo::renut_gpu::flushMode);
   }
#include "body.inc"
   assert(push==expected && pending==~requested);
   auto &c=mock::g_emit;
   assert(c.commands==bool(expected));
   if(expected){
     uint64_t h;std::memcpy(&h,mock::buffer,8);
     assert((h>>32)==payloadBytes(expected)+8 && (h&0xffff)==opcode);
     assert(c.wp==mock::buffer+(h>>32));
     assert(c.due==(c.wp>=c.publish_at || c.commands>=c.publish_commands));
     unsigned consumed=32;
     play(mock::buffer+8,[&](auto a,auto size,auto at,const u8 *data,auto bytes){
        assert(a==ubo && at+bytes<=size && size==4096);
        assert(mock::buffer+consumed==data && bytes && bytes%64==0 && at%64==0);
        consumed+=bytes;
        std::memcpy(device.data()+at,data,bytes);
     },SwapWordsInPlace);
     assert(consumed==(h>>32));
   }
   assert(device==ref);
 }
 assert(g_ncaa_packets && g_ncaa_omitted && g_ncaa_omitted<g_ncaa_candidates);
 for(unsigned i=0;i<50000;i++){
   unsigned first=rand()%25, end=std::min(1552u,64*(first+1+unsigned(rand()%(25-first))));
   Page before=device;
   for(unsigned k=0;k<i%12;k++) before[first*64+rand()%(end-first*64)]^=1;
   auto span=ncaa9::changed(device.data(),before.data(),first*64,end);
   assert(span.offset>=first*64 && span.offset+span.bytes<=end && !(span.bytes%16));
   std::memcpy(device.data()+span.offset,before.data()+span.offset,span.bytes);
   assert(device==before);
 }
 ncaa9::Recordings<int> runs;
 for(int i=0;i<128;i++) runs.emplace(i,std::make_shared<int>(i));
 for(int i=0;i<128;i++) assert(*runs.find(i)->second==i);
 auto held=runs.find(55)->second;
 runs.clear();assert(held.unique() && !runs.contains(55));
 puts("50000 packet comparisons, 50000 shared spans and recording lifetimes passed");
}
'''
with tempfile.TemporaryDirectory() as tmp:
    p=Path(tmp)
    stage=(gpu/'banjo_renut_record.cpp').read_text()
    start=stage.index('void SwapWordsInPlace(')
    (p/'swap.inc').write_text(stage[start:stage.index('\n}',start)+2])
    (p/'copy.inc').write_text(src[copy:src.index('\n}',copy)+2])
    (p/'body.inc').write_text(body)
    (p/'test.cpp').write_text(code)
    subprocess.run(['g++','-O2','-static','-std=c++20','-I'+str(p),'-I'+str(gpu),str(p/'test.cpp'),'-o',str(p/'test.exe')],check=True)
    subprocess.run([str(p/'test.exe')],check=True)
