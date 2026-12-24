"""Host regression test for replay scheduling, child capture and release call sites."""
from pathlib import Path
from tempfile import TemporaryDirectory
import subprocess,re
root=Path(__file__).resolve().parents[1]
gpu=root/'app/src/renut_engine/gpu'
src=(gpu/'guest/command_buffers.cpp').read_text()
i=src.index('void CaptureBuffers(')
capture=src[i:src.index('\n}',i)+2]
for name,start,n in [('82B656B0',0,51),('8250F7D0',64,54)]:
    def sites(p):
        return re.findall(r'ncaa_pacing::Phase phase\((\d+),([^)]+)\)',p.read_text())
    hot=sites(root/'app/generated/hot'/f'n_{name}.h')
    # The fallback timers omit REX_INL calls. Use guest instructions
    # as the oracle for the release build, excluding the save-GPR thunk.
    code=(root/'app/generated'/('renut_recomp.93.cpp' if not start else 'renut_recomp.132.cpp')).read_text()
    body=code.split('DEFINE_REX_FUNC(sub_'+name+')')[1]
    body=re.sub(r'^#if defined\(__SWITCH__\) // NCAA11\n.*?^#endif // NCAA11\n','',body,flags=re.M|re.S).split('\n}')[0]
    calls=re.findall(r'// (bctrl|bl 0x[0-9a-f]{8})',body)
    expected=['ctr.u32' if c=='bctrl' else '0x'+c[5:].upper()+'u' for c in calls if c!='bl 0x82ff572c']
    assert [int(s) for s,_ in hot]==list(range(start,start+n))
    assert [t for _,t in hot]==expected,(name,hot,expected)
print("105 optimized dispatch timers match guest call instructions")
test=r'''
#include "ncaa_submission.h"
#include "ncaa_perf9.h"
#include <cassert>
#include <cstdio>
#include <map>
#include <random>
using u32=uint32_t;
struct PendingVertices { u32 command_buffer; };
struct Recording {std::vector<u32> children;};
std::map<u32,std::shared_ptr<Recording>> g_buffers;
using BufferSet=ncaa9::Recordings<Recording>;
constexpr u32 kMaxRunDepth=8;
template<class F> void FlushPending(F fn) {}
#include "capture.inc"
int main() {
 using ncaa_submission::Cadence;
 Cadence c;
 for (unsigned i=0;i<199;i++) assert(!c.add(1,200));
 assert(c.add(1,200));
 assert(c.add(700,200));
 assert(!c.add(0,200));
 c.swap();
 assert(!c.add(199,200));
 assert(c.add(1,200));
 assert(!c.add(224,200));
 assert(c.add(1,200));
 assert(c.add(225,200));
 assert(c.add(225,200));
 assert(!c.add(700,200));
 c.swap();
 assert(c.frame==0 && c.pieces==0 && c.pending==0);
 assert(!c.add(500,0) && !c.add(500,-1));
 std::mt19937 rng(12);
 for(unsigned trial=0;trial<10000;trial++){
    Cadence a;
    unsigned emitted=0;
    for(unsigned i=0;i<40;i++){
        unsigned draws=rng()%801;
        if(a.add(draws,200)) {
            assert(draws && !a.pending);
            ++emitted;
        }
    }
    assert(emitted<=4 && a.pieces==emitted);
    g_buffers.clear();
    std::vector<std::vector<unsigned>> ops(24);
    for(unsigned j=1;j<24;j++){
       auto b=g_buffers[j]=std::make_shared<Recording>();
       for(unsigned k=0;k<16;k++){
           unsigned child=rng()%6 ? 0 : rng()%28+1;
           ops[j].push_back(child);
           if(child)b->children.push_back(child);
       }
    }
    std::vector<unsigned> ref;
    bool seen[24]{};
    auto scan=[&](auto&& self,unsigned va,unsigned depth)->void{
        if(!va || va>=24 || depth>=kMaxRunDepth || seen[va])return;
        seen[va]=true;
        ref.push_back(va);
        for(auto x:ops[va])self(self,x,depth+1);
    };
    scan(scan,1,0);
    BufferSet result;
    CaptureBuffers(1,0,result);
    assert(result.size()==ref.size());
    auto it=result.begin();
    for(auto x:ref){assert(it->first==x && it->second==g_buffers[x]); ++it;}
 }
 puts("10000 mixed cadence and nested recording cases passed");
}
'''
with TemporaryDirectory() as tmp:
    work=Path(tmp)
    assert capture.startswith('void CaptureBuffers')
    (work/'test.cpp').write_text(test.replace('#include "capture.inc"',capture))
    exe=work/'test.exe'
    subprocess.run(['g++','-std=c++20','-O2','-static','-I'+str(gpu),str(work/'test.cpp'),'-o',str(exe)],check=True)
    subprocess.run([str(exe)],check=True)
