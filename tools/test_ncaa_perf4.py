"""Run with MSYS UCRT64 g++ on PATH from the project root."""
from switch_perf4 import patches
from pathlib import Path
import subprocess, tempfile
code=r'''
#define SIMDE_ENABLE_NATIVE_ALIASES
#include <simde/arm/neon.h>
#include <random>
#include <cassert>
#include <cstdio>
#include <cstring>
#include <bit>
struct Reg { union { uint64_t u64; int64_t s64; uint32_t u32; int32_t s32; }; };
struct {struct {void enableFlushMode(){}} fpscr;} ctx;
struct {float f32[4];} l_v0;
#define simde_mm_load_ps vld1q_f32
#define simde__m128_from_neon_f32(x) (x)
#define simde__m128_to_neon_f32(x) (x)
#define REX_VMADDFP(g,a,b) vfmaq_f32(b,g,a)
#define REX_RAW_ADDR(x) (mem+(x))
#define REX_CARD(x) (marks[(x)>>12]=true)
alignas(16) unsigned char mem[32768], ref[32768];
bool marks[8];
float read(unsigned char* p){
 uint32_t u; memcpy(&u,p,4);return std::bit_cast<float>(__builtin_bswap32(u));
}
void write(unsigned char* p,float x){
 auto u=__builtin_bswap32(std::bit_cast<uint32_t>(x));memcpy(p,&u,4);
}
#define REX_LOAD_U32(x) table[(x)/4]
#define REX_LOAD_D_U32(x,y) 0
#define REX_LOAD_D_U8(x,y) visible[x]
#define REX_PREFETCH(x,y) ((void)0)
int main(){
 std::mt19937 g(518);
 for(unsigned trial=0;trial<4000;trial++){
  unsigned bias=trial&1?32:0, n=(1+g()%32)*128;
  unsigned d=4096-16*(g()%128), a=trial%3?16384:d;
  float gain=(int(g()%8192)-4096)/1024.f;
  for(auto &v:l_v0.f32)v=gain;
  for(unsigned i=0;i<n;i+=4)for(auto k:{a,d})write(mem+k+i,(int(g()%8192)-4096)/2048.f);
  memcpy(ref,mem,sizeof mem);
  for(unsigned i=0;i<n-128;i+=4)write(ref+d+i,gain*read(ref+a+i)+read(ref+d+i));
  Reg l_r10{a+bias},r11{d+bias},r30{a+n};
  for(auto &v:marks)v=false;
  if(bias){MIXA}else{MIXB}
  assert(!memcmp(ref,mem,sizeof mem));
  assert(l_r10.u32==a+bias+n-128 && r11.u32==d+bias+n-128);
  for(unsigned i=0;i<n-128;i+=16)assert(marks[(d+i)>>12]);
 }
 for(unsigned bits=0;bits<65536;bits++){
  unsigned table[16],visible[17]={};
  for(unsigned i=0;i<16;i++){table[i]=i+1;visible[i+1]=(bits>>i)&1;}
  Reg r26{},r27{},r22{16},r29{},r30{},r28{16};
  unsigned x=0,y=0;
  for(;r26.u32<16;r26.u64++,r27.u64+=4){CROWD
    if(visible[table[r27.u32/4]]) x|=1u<<r26.u32;
  }
  for(;r29.u32<16;r29.u64++,r30.u64+=4){SEATS
    if(visible[table[r30.u32/4]]) y|=1u<<r29.u32;
  }
  assert(x==bits && y==bits);
 }
 puts("4000 mixer cases and 65536 visibility masks passed");
}
'''
for name,k in zip(('MIXA','MIXB','CROWD','SEATS'),patches):
    code=code.replace(name,patches[k])
with tempfile.TemporaryDirectory() as tmp:
    src=Path(tmp,'test.cpp')
    src.write_text(code)
    exe=src.with_suffix('.exe')
    subprocess.run(['g++','-Isdk/thirdparty/simde','-static','-std=c++20','-O2',str(src),'-o',str(exe)],check=True)
    subprocess.run([str(exe)],check=True)

