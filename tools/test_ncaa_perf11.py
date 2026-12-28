"""Differential host tests of the injected Build 11 fast paths and scheduling."""
from pathlib import Path
import re,subprocess,tempfile
root=Path(__file__).resolve().parents[1]
def blocks(name):
    t=(root/'app/generated/hot'/('n_'+name+'.h')).read_text()
    return re.findall(r'#if defined\(__SWITCH__\) // NCAA11\n(.*?)#endif // NCAA11',t,re.S)
word,=blocks('82FF6E88')
vector,=blocks('8308C010')
clamp,=blocks('82BC1E50')
header=(root/'app/src/renut_engine/gpu/banjo_renut_record.h').read_text()
i=header.index('constexpr uint16_t kEmitIndexedPacket')
packet=header[i:header.index('\n}',i)+2]
src=r'''
#define NCAA_POOL_HOST_TEST
#define NCAA11_TEST
#include "ncaa_pacing.h"
#include <cassert>
#include <cstdio>
#include <cstring>
#include <random>
#include <bit>
namespace banjo::hot { struct Fast {}; }
using S=banjo::hot::Fast;
union Reg { uint64_t u64; uint32_t u32; double f64; };
uint8_t mem[65536], ref[65536];
bool cards[16];
#define REX_RAW_ADDR(a) (mem+(a))
#define REX_CARD(a) (cards[(a)/4096]=true)
#define REX_FLUSH_KNOWN_OFF()
int prio=0x3b;
extern "C" int RexSwitchCurrentThreadPriority(){return prio;}
extern "C" bool RexSwitchSetCurrentThreadPriorityOk(int p){prio=p;return true;}
namespace plume { struct RenderIndexBufferView {uint64_t a,b,c;}; }
uint8_t buf[48];
int publishes;
uint8_t *EmitInline(uint16_t op, unsigned bytes){assert(op==57 && bytes==48);return buf;}
void EmitDone(){publishes++;}
PACKET
int main(){
 using namespace ncaa_pacing;
 for(int i=0;i<4;i++){
   Process process;
   assert(prio==0x3a);
   {
     JobSample j;
     for(int k=0;k<8;k++){
       j.endAssist(false,i!=3);
       int count=0;
       while(j.probe()) assert(++count<=8);
       assert(count==(i==3 || !k ? 0 : k<4 ? 3 : 8));
     }
     assert(prio==0x3a);
     if(i==0)j.endAssist(true,true);
     if(i==1)j.endAssist(false,false);
     if(i!=2)assert(prio==0x3a);
   }
   assert(prio==0x3a);
 }
 assert(prio==0x3b);
 std::mt19937 rng(11);
 for(auto &x:mem)x=rng();
 for(int trial=0;trial<10000;trial++){
   bool vec=trial%2;
   uint32_t step=vec?128:4, n=1+rng()%(16384/step);
   uint32_t src=rng()%10000, dst=32768+(rng()%80)*step;
   Reg l_r3{dst},l_r4{src},l_r5{n*step},l_r6{dst},ctr{n};
   memset(cards,0,sizeof(cards));
   memcpy(ref,mem,sizeof(mem));
   memcpy(ref+dst,ref+src,n*step);
   if(vec){ VECTOR } else { WORD }
   unsigned left=vec?l_r5.u32:ctr.u32*4;
   unsigned moved=l_r4.u32-src;
   assert(left>=step && moved+left==n*step && (vec?l_r3:l_r6).u32==dst+moved);
   if(n*step>=256) assert(left==step);
   for(unsigned i=0;i<moved;i++)assert(cards[(dst+i)/4096]);
   memcpy(mem+dst+moved,mem+src+moved,left);
   assert(!memcmp(ref,mem,sizeof(mem)));
   plume::RenderIndexBufferView v{rng(),rng(),rng()};
   IndexedPacket(v,n,2,src,-123,dst);
   uint32_t expected[]={n,2,src,uint32_t(-123),dst,0};
   assert(!memcmp(buf,&v,24) && !memcmp(buf+24,expected,24) && publishes==trial+1);
 }
 for(int trial=0;trial<3000;trial++){
   unsigned src=4000, dst=trial%2?src:12112;
   Reg r11{dst}, l_r10{src-dst}, ctr{256},l_f13{},l_f12{};
   l_f13.f64=1.;l_f12.f64=-1.;
   for(int k=0;k<256;k++) {
     float x=int(rng()%5000-2500)*0.001f;
     if(k==2)x=-0.f;
     if(k==39 && trial%3==0)x=std::bit_cast<float>(0x7fc00001u);
     auto be=[](float x){return __builtin_bswap32(std::bit_cast<uint32_t>(x));};
     auto a=be(x),b=be(x>1?1:x< -1?-1:x);
     memcpy(mem+src+4*k,&a,4);memcpy(ref+dst+4*k,&b,4);
   }
   CLAMP
   assert(ctr.u32==(trial%3==0?220:4));
   assert(r11.u32==dst+(256-ctr.u32)*4);
   assert(!memcmp(ref+dst,mem+dst,r11.u32-dst));
 }
 puts("Passed stable scoped simulation priority, 10000 copies and indexed packets, 3000 vector rows");
}
'''
with tempfile.TemporaryDirectory() as tmp:
    test=Path(tmp)/'test.cpp'
    test.write_text(src.replace('PACKET',packet).replace('VECTOR',vector).replace('WORD',word).replace('CLAMP',clamp))
    subprocess.run(['g++','-std=c++20','-O2','-static','-I'+str(root/'app/src/cpu'),str(test),'-o',str(test.with_suffix('.exe'))],check=True)
    subprocess.run([str(test.with_suffix('.exe'))],check=True)
