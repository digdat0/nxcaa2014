#include "ncaa_constant_packet.h"
#include "ncaa_vertices.h"
#include <array>
#include <cassert>
#include <cstdio>
#include <random>
#include <thread>
#include <vector>
using namespace ncaa_constants;
int main(){
 std::mt19937_64 rng(20261222);
 std::array<uint8_t,4096> raw{},ref{},out{},held{};
 uint64_t valid=0;
 for(unsigned i=0;i<50000;++i){
  if(i%31==0)valid=0;
  uint64_t dirty=i==0?~uint64_t(0):i<65?bit(i-1):rng();
  if(i%13==0)dirty=0;
  for(unsigned k=0;k<16;k++)raw[rng()%4096]=uint8_t(rng());
  auto read=[&](unsigned g){return raw.data()+g*64;};
  uint64_t push=filter(dirty,valid,held.data(),read);
  std::vector<uint8_t> data(payloadBytes(push));
  Header h{123,push,4352,0};std::memcpy(data.data(),&h,sizeof h);
  size_t n=sizeof h;
  for(unsigned g=0;g<64;g++){
   if(dirty&bit(g))std::memcpy(ref.data()+64*g,read(g),64);
   if(push&bit(g)){
    std::memcpy(data.data()+n,read(g),64);
    std::memcpy(held.data()+64*g,read(g),64);
    n+=64;
   }
  }
  assert(n==data.size());
  valid|=push;
  play(data.data(),[&](uint64_t a,unsigned s,unsigned off,const uint8_t *p,unsigned bytes){
    assert(a==123&&s==4352&&off+bytes<=4096&&p+bytes<=data.data()+n);
    std::memcpy(out.data()+off,p,bytes);
  },[&](uint8_t* p,unsigned bytes,bool flush){
    assert(p==data.data()+sizeof h && bytes==data.size()-sizeof h && !flush);
  });
  assert(ref==out);
  unsigned g=rng()%64;
  valid&=~bit(g);
  ref[64*g+8]=out[64*g+8]=uint8_t(rng());
 }
 using namespace ncaa_vertices;
 unsigned cursor=0;
 assert(!pool.tryTake(cursor,stride+1));
 for(unsigned i=1;i<=slots;i++)assert(pool.tryTake(cursor,stride)==i);
 assert(!pool.tryTake(cursor,4));
 for(unsigned i=1;i<=slots;i++)pool.give(i);
 std::array<std::atomic<unsigned>,slots> active{};
 std::array<std::thread,4> threads;
 for(auto &t:threads)t=std::thread([&]{
  unsigned c=0;
  for(unsigned i=0;i<200000;i++){
    auto id=pool.tryTake(c,512);if(!id)continue;
    assert(!active[id-1].exchange(1));
    assert(active[id-1].exchange(0)==1);
    pool.give(id);
  }
 });
 for(auto &t:threads)t.join();
 for(auto &v:pool.busy)assert(!v.load());
 puts("50000 constant packets and 800000 concurrent slot attempts passed");
}
