#include "ax-replay-guard.hpp"
#include <random>
#include <cstdio>
#include <cstdlib>
using gcrt::tos_port::AxReplayGuard;
int n=0;
void check(bool b){++n;if(!b){std::fprintf(stderr,"fail %d\n",n);std::exit(1);}}
int main(){
 std::mt19937 rng(5521);AxReplayGuard guard;
 auto block=[&]{std::vector<std::int16_t> p(320);for(auto&x:p)x=std::int16_t(rng());return p;};
 for(unsigned i=0;i<10000;++i){auto a=block(),b=a;check(!guard.process(b,0x1000,i,32000,false,true,false,true));check(a==b);}
 auto a=block();guard.reset();auto b=a;check(!guard.process(b,0x2000,7,32000,false,true,true,true));check(a==b);
 for(unsigned i=0;i<40;++i){b=a;check(guard.process(b,0x2000,7,32000,false,true,true,true));check(std::all_of(b.begin(),b.end(),[](auto v){return v==0;}));}
 auto next=block();b=next;check(!guard.process(b,0x2000,8,32000,false,true,true,true));for(unsigned i=0;i<32;++i)for(unsigned ch=0;ch<2;++ch)check(b[2*i+ch]==std::int16_t(std::int32_t(next[2*i+ch])*std::int32_t(i+1)/32));check(std::equal(b.begin()+64,b.end(),next.begin()+64));
 b=next;check(!guard.process(b,0x2000,9,32000,false,true,true,true));check(b==next);
 b=block();auto c=b;check(!guard.process(b,0x2000,9,32000,false,true,true,true));check(b==c); // same commit but fresh PCM
 b=c;check(!guard.process(b,0x3000,9,32000,false,true,true,true));check(b==c); // changed DMA address
 b=c;check(!guard.process(b,0x3000,9,32000,true,true,true,true));check(b==c); // movie guard not touched
 b=c;check(!guard.process(b,0x3000,9,48000,false,true,true,true));check(b==c); // other rates not touched
 guard.reset();b=c;check(!guard.process(b,0x3000,9,32000,false,false,true,true));b=c;check(guard.process(b,0x3000,9,32000,false,false,true,true));check(b==c); // observation only
 guard.reset();b=c;check(!guard.process(b,0x3000,9,32000,false,true,true,false));b=c;check(!guard.process(b,0x3000,9,32000,false,true,true,false));check(b==c); // same data, interrupt acknowledged: no suppression
 guard.reset();b.assign(320,0);check(!guard.process(b,0x3000,9,32000,false,true,true,true));check(!guard.process(b,0x3000,9,32000,false,true,true,true));
 std::printf("PASS %d checks; 10000 fresh blocks bit-identical, 40 stale replays entirely silent, movie/other rate/diagnostic-only unchanged\\n",n);
}
