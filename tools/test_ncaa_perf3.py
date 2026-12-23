from pathlib import Path
import sys
sys.path.insert(0,str(Path(__file__).resolve().parents[1]))
from tools.switch_stands import transform,marker,owner
import subprocess,tempfile
import os
os.chdir(Path(__file__).resolve().parents[1])
path=next(p for p in Path('app/generated').glob('renut_recomp.*cpp') if owner in p.read_bytes())
raw=path.read_bytes()
assert transform(raw)==raw
for nl in [b'\r\n',b'\n']:
 clean=marker.sub(b'',raw).replace(b'\r\n',b'\n').replace(b'\n',nl)
 out=transform(clean)
 assert marker.sub(b'',out)==clean and transform(out)==out
 try: transform(clean.replace(b'// bl 0x82ae82a0',b'// unknown'))
 except ValueError: pass
 else: raise AssertionError()
print('Generated patch verified LF and CRLF, repeat, restore and changed-call rejection')
video=Path('app/src/renut_engine/gpu/backend/video.cpp').read_text()
piece=video[video.index('constexpr uint32_t kPiecesAFrame'):video.index('// pgr4-nx (2026-12-08): see RingCleaner')]
source=r'''
#include <algorithm>
#include <cassert>
#include <cstdio>
#include <ncaa_stands.h>
using namespace ncaa_stands;
struct VideoState { uint32_t last_frame_draws, frame=0, kick_lists_used[1]={}; };
#define PLUME_DEKO3D 1
#define __SWITCH__ 1
'''+piece+r'''
int main() {
 for(unsigned cap=0;cap<=4096;++cap){
  unsigned prev=0;
  for(unsigned n=0;n<=cap;++n){
    unsigned r=attendance(n,cap);
    assert(r<=n && r>=prev && r>=std::min(16u,n));
    assert(n<=32 || r==(n+1)/2);
    prev=r;
  }
  assert(attendance(cap+1,cap)==cap+1);
 }
 assert(attendance(~0u,~0u)==~0u);
 assert(populate(1200,1300)==600 && populate(4,8)==4);
 assert(requested.load()==1200 && reduced.load()==600);
 for(unsigned n=0;n<=10000;++n){
    VideoState s{n};
    auto before=std::max(40u,n/4);
    assert(PieceDraws(s)==std::min(160u,before));
    for(unsigned k=1;k<=6;k++){s.kick_lists_used[0]=k;assert(PieceDraws(s)==before);}
 }
 puts("Attendance bounds, counters and first/subsequent list thresholds passed");
}
'''
with tempfile.TemporaryDirectory() as tmp:
 src=Path(tmp,'test.cpp')
 src.write_text(source)
 exe=src.with_suffix('.exe')
 subprocess.run([os.environ.get('CXX','g++'),'-Iapp/src/cpu','-static','-std=c++20','-O2',str(src),'-o',str(exe)],check=True)
 subprocess.run([str(exe)],check=True)
