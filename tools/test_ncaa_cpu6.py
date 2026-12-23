"""Differential test of the localized fast-loop bodies against scalar guest behavior."""
from switch_perf6 import compare, copy
from pathlib import Path
import subprocess,tempfile
source=r'''
#include <cassert>
#include <cstdint>
#include <cstring>
#include <random>
#include <cstdio>
union R { uint32_t u32; int32_t s32; uint64_t u64; int64_t s64; };
uint8_t mem[1<<17], ref[1<<17];
bool marks[32];
#define REX_RAW_ADDR(a) (mem+(a))
#define REX_CARD(x) (marks[(x)/4096]=true)
int main(){
 std::mt19937 gen(6);
 for(int i=0;i<50000;i++){
   unsigned a=gen()%8192,b=16384+gen()%8192,len=gen()%512;
   for(unsigned j=0;j<=len;j++)mem[a+j]=mem[b+j]=j<len?1+gen()%255:0;
   if(i&1)mem[a+gen()%(len+1)]^=uint8_t(1+gen()%255);
   unsigned at=0;while(mem[a+at]&&mem[a+at]==mem[b+at])++at;
   R l_r3{},l_r4{},l_r9{};l_r3.u32=a;l_r4.u32=b;l_r9.u32=mem[a];
   if(mem[a]==mem[b]){COMPARE}
   while(mem[l_r3.u32]&&mem[l_r3.u32]==mem[l_r4.u32]){++l_r3.u32;++l_r4.u32;}
   assert(l_r3.u32==a+at&&l_r4.u32==b+at);
 }
 for(int i=0;i<5000;i++){
   unsigned a=(gen()%256)*16,b=65536+(gen()%256)*128,len=128+gen()%16384;
   for(unsigned j=0;j<len;j++)mem[a+j]=uint8_t(gen());
   memcpy(ref,mem,sizeof mem);
   memcpy(ref+b,ref+a,len);
   memset(marks,0,sizeof marks);
   R r29{},r30{},r31{},l_r4{},ctr{};
   r29.u64=len;r30.u64=a;r31.u64=b;ctr.u64=len/128;
   {COPY}
   assert(ctr.u64==1&&r29.u32==128+len%128);
   assert(l_r4.u64==(len>256?128:0));
   for(unsigned k=b;k<r31.u32;k+=16)assert(marks[k/4096]);
   memcpy(mem+r31.u32,mem+r30.u32,r29.u32);
   assert(!memcmp(mem,ref,sizeof mem));
 }
 puts("50000 string and 5000 aligned copy cases passed");
}
'''
with tempfile.TemporaryDirectory() as tmp:
    p=Path(tmp,'loops.cpp')
    p.write_text(source.replace('COMPARE',compare).replace('COPY',copy))
    subprocess.run(['g++','-O2','-std=c++20','-static',str(p),'-o',str(p.with_suffix('.exe'))],check=True)
    subprocess.run([str(p.with_suffix('.exe'))],check=True)

