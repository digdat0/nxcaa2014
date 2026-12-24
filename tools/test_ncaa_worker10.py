"""Run the production stage loop with numbered mock commands, drains and stop."""
from pathlib import Path
from tempfile import TemporaryDirectory
import subprocess
src=(Path(__file__).resolve().parents[1]/'app/src/renut_engine/gpu/banjo_renut_record.cpp').read_text()
start=src.index('  Chunk *ready = nullptr;')
body=src[start:src.index('\n}',start)]
state=src[src.index('std::mutex g_mutex;'):src.index('// Statistics.',src.index('std::mutex g_mutex;'))]
code=r'''
#include <cassert>
#include <thread>
#include <mutex>
#include <memory>
#include <vector>
#include <deque>
#include <condition_variable>
#include <cstdio>
#include <atomic>
#define NCAA_PERF5 1
struct Chunk { std::unique_ptr<unsigned char[]> bytes{new unsigned char[1]}; unsigned target,used; };
STATE
bool g_deko3d_stage=true;
std::atomic<int> g_ab_off{};
std::atomic<uint64_t> g_worker_busy_us{};
unsigned nextID{};
void FollowStageCores(int&) {}
void Play(unsigned target,unsigned char *begin,unsigned char *end){
    assert(end-begin==1 && target==nextID);
    ++nextID;
}
void worker(int poll_us,bool notify_waiters_only) {
BODY
}
int main(){
 for(int run=0;run<4;run++){
    g_stop=g_exited=false;
    std::thread thread(worker,(run&1)?200:0,run&2);
    for(int i=0;i<25000;i++){
        std::unique_lock lock(g_mutex);
        Chunk *c;
        if(g_free.empty())c=new Chunk();
        else { c=g_free.back();g_free.pop_back(); }
        assert(!c->used);
        c->target=g_published++;c->used=1;
        g_queue.push_back(c);
        if(g_worker_waiting)g_work.notify_one();
        if(i%379==0){
            ++g_done_waiters;
            g_done.wait(lock,[]{return g_played==g_published;});
            --g_done_waiters;
            assert(nextID==g_published);
        }
    }
    { std::lock_guard lock(g_mutex); g_stop=true; }
    g_work.notify_one();
    thread.join();
    assert(g_exited && g_queue.empty() && nextID==g_published && g_played==g_published);
 }
 for(auto c:g_free)delete c;
 puts("100000 recorded commands, FIFO order, drains, stop and restart passed");
}
'''
with TemporaryDirectory() as tmp:
    p=Path(tmp)
    (p/'test.cpp').write_text(code.replace('STATE',state).replace('BODY',body))
    subprocess.run(['g++','-std=c++20','-static','-O2','-pthread',str(p/'test.cpp'),'-o',str(p/'test.exe')],check=True)
    subprocess.run([str(p/'test.exe')],check=True,timeout=60)
