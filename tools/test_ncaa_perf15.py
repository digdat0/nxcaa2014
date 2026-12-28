"""Exercise Build 15's production scan, wait accounting and nested run lookup."""
import re,subprocess,tempfile
from pathlib import Path
from switch_perf15 import scan
app=Path(__file__).resolve().parents[1]/'app'
for root,unit,first,count in [('82B64A28',170,0,23),('8247E820',3,32,60)]:
    def slots(file):
        return re.findall(r'Detail child15\((\d+),([^)]+)\)',file.read_text())
    hot=slots(app/'generated/hot'/f'n_{root}.h')
    cold=slots(app/'generated'/f'renut_recomp.{unit}.cpp')
    assert hot==cold and list(map(int,dict(hot)))==list(range(first,first+count))
code=r'''
#define NCAA_POOL_HOST_TEST
#include "ncaa_pacing.h"
#include "ncaa_perf9.h"
#include <cassert>
#include <random>
#include <cstdio>
namespace banjo::hot {struct Fast{};}
using S=banjo::hot::Fast;
union R {uint64_t u64; uint32_t u32;};
uint32_t mem[1030];
#define REX_LOAD_D_U32(a,b) mem[((a)+(b))/4]
#define REX_RAW_ADDR(a) (&mem[(a)/4])
int main(){
 std::mt19937 rng(15);
 for(int trial=0;trial<50000;trial++){
    R owner{},cursor{};
    mem[1]=16;
    unsigned count=mem[2]=1+rng()%1024, pos=rng()%count;
    cursor.u64=16+pos*4;
    for(unsigned j=pos+1;j<count;j++)mem[4+j]=rng()%19 ? 0 : rng();
    mem[4+count]=1;
    unsigned expected=pos;
    while(!mem[4+ ++expected]){}
    SCAN
    do cursor.u64+=4;while(!mem[cursor.u32/4]);
    assert(cursor.u32==16+expected*4);
 }
 using namespace ncaa_pacing;
 {
    Detail d(1,123);
    JobSample w;
    for(int i=1;i<=20;i++){
      w.beginAssist();w.endAssist(false,true);
      int n=0;while(w.probe())++n;
      assert(n==(i<2?0:i<5?3:8));
    }
    { JobSample nested; assert(waitDepth==2); }
    w.beginAssist();w.endAssist(true,true);
    assert(!w.probe());
    for(int i=0;i<50;++i){w.beginAssist();w.endAssist(false,false);assert(!w.probe());}
 }
 assert(!waitDepth && detail[1].wait==waitTicks && detail[1].ticks>=waitTicks);
 ncaa9::Recordings<unsigned> table;
 for(unsigned n=1;n<=300;++n){
   table.clear();
   for(unsigned j=0;j<n;++j)table.emplace((n+j)*128,std::make_shared<unsigned>(j));
   for(unsigned j=0;j<n;++j)assert(*table.find((n+j)*128)->second==j);
   assert(!table.contains(0));
 }
 puts("83 child sites match, 50000 sparse walks, wait bounds and recording index reuse passed");
}
'''
with tempfile.TemporaryDirectory() as temp:
    d=Path(temp)
    (d/'check.cpp').write_text(code.replace('SCAN',scan.replace('CUR','cursor').replace('OWNER','owner')))
    subprocess.run(['g++','-std=c++20','-O2','-static','-I'+str(app/'src/cpu'),'-I'+str(app/'src/renut_engine/gpu'),str(d/'check.cpp'),'-o',str(d/'check.exe')],check=True)
    subprocess.run([str(d/'check.exe')],check=True)
