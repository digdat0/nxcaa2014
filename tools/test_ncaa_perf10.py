"""Exercise the injected guest kernels with a portable memory stub."""
from switch_perf10 import scan,fill,copy
from pathlib import Path
import subprocess,tempfile
code=r'''
#include <cstdint>
#include <cassert>
#include <random>
#include <cstring>
#include <cstdio>
#include <emmintrin.h>
union R { uint64_t u64; uint32_t u32; uint8_t u8; };
union alignas(16) Vec { uint8_t u8[16]; uint32_t u32[4]; };
alignas(16) uint8_t mem[131072], ref[131072];
bool marks[32];
#define REX_CARD(a) (marks[(a)/4096]=true)
#define REX_RAW_ADDR(a) (mem+(a))
#define REX_LOOP_BARRIER() asm volatile("":::"memory")
using simde__m128i=__m128i;
#define simde_mm_load_si128 _mm_load_si128
#define simde_mm_store_si128 _mm_store_si128
__m128i REX_BSWAP128_TWO(__m128i x) {
 uint8_t a[16],b[16];memcpy(a,&x,16);
 for(int i=0;i<16;++i)b[i]=a[15-i];
 memcpy(&x,b,16);return x;
}
int main(){
 std::mt19937 rng(10);
 for(unsigned t=0;t<25000;t++){
   unsigned stepBytes=t%2?16:128, count=1+rng()%128;
   R l_r7{stepBytes},l_r9{count*stepBytes},r11{},l_r1{32768},l_r10{t%2?0u:32u};
   Vec v62{},v61{},l_v0{},l_v10{},l_v12{};
   uint32_t scores[4],indices[4],positions[4],steps[4];
   auto set=[&](unsigned a,uint32_t v){v=__builtin_bswap32(v);memcpy(mem+a,&v,4);};
   for(int i=0;i<4;i++){
      v62.u32[i]=(rng()&255)<<24;v61.u32[i]=0xffffff;
      scores[i]=l_v0.u32[i]=rng()%2?~0u:rng()%256;
      indices[i]=l_v12.u32[i]=rng();positions[i]=l_v10.u32[i]=rng();
      steps[i]=rng();set(l_r1.u32+l_r10.u32-96+12-i*4,steps[i]);
   }
   for(unsigned k=0;k<count-1;k++){
      uint32_t raw[4];
      for(int i=0;i<4;i++){
        raw[i]=rng()%3?((rng()&255)<<24)|(rng()%8):0;
        set(k*stepBytes+12-i*4,raw[i]);
      }
      for(int i=0;i<4;i++){
        auto key=raw[i]&0xffffff;
        if(raw[i|1] && (raw[i]&v62.u32[i]) && key<scores[i]){
          indices[i]=positions[i];scores[i]=key;
        }
        positions[i]+=steps[i];
      }
   }
   { SCAN }
   assert(r11.u32==(count-1)*stepBytes);
   assert(!memcmp(scores,l_v0.u8,16)&&!memcmp(indices,l_v12.u8,16)&&!memcmp(positions,l_v10.u8,16));
 }
 for(auto &v:mem)v=rng();
 for(unsigned t=0;t<4096;t++){
   unsigned a=(rng()%256)*16,b=65536+(rng()%256)*16,len=128*(1+t%128);
   if(t%7==0)b=a+16;
   if(t%11==0)++a;
   if(t%13==0)--len;
   R l_r3{b},l_r4{a},l_r5{len};
   Vec l_v1{},l_v2{},l_v3{},l_v4{},l_v14{},l_v15{},l_v16{},l_v29{};
   memset(marks,0,sizeof marks);memcpy(ref,mem,sizeof mem);
   bool ran=false;
   { COPY }
   assert(ran==(!(a&15)&&!(len&127)&&a+len<=b));
   if(ran){
     memcpy(ref+b,ref+a,len);
     assert(!l_r5.u64);
     auto check=[&](Vec v,unsigned offset){for(int j=0;j<16;j++)assert(v.u8[j]==mem[a+offset+15-j]);};
     unsigned end=len-(len%1024?128:1024);
     check(l_v1,end);check(l_v2,end+16);check(l_v3,end+32);check(l_v4,end+48);
     if(len>=1024){
       end=(len&~1023u)-1024;
       check(l_v14,end+208);check(l_v15,end+224);check(l_v16,end+240);check(l_v29,end+448);
     }else assert(!(l_v14.u32[0]|l_v15.u32[0]|l_v16.u32[0]|l_v29.u32[0]));
     for(unsigned i=0;i<32;i++)assert(marks[i]==(i>=b/4096&&i<=(b+len-1)/4096));
   }
   assert(!memcmp(mem,ref,sizeof mem));
   R l_r6{b},ctr{len/16}; l_r5.u64=len;l_r4.u64=rng();
   { FILL }
   assert(len<64);
   continue;
loc_82FF5800:
   memset(ref+b,l_r4.u8,len&~15u);
   assert(!memcmp(mem,ref,sizeof mem)&&!ctr.u64&&l_r6.u32==b+(len&~15u));
 }
 puts("25000 queue scans and 4096 copy/fill cases passed");
}
'''
with tempfile.TemporaryDirectory() as tmp:
    p=Path(tmp)
    (p/'test.cpp').write_text(code.replace('SCAN',scan).replace('COPY',copy.replace('LIVEOUT','ran=true;')).replace('FILL',fill))
    subprocess.run(['g++','-O2','-std=c++20','-static',str(p/'test.cpp'),'-o',str(p/'test.exe')],check=True)
    subprocess.run([str(p/'test.exe')],check=True)
