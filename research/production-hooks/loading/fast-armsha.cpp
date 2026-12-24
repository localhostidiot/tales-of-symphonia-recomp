#include "gcrt/runtime.hpp"
#include "gcrt/gx.hpp"
#include "lzx.hpp"
#include "known-cabs.hpp"
#include <algorithm>
#include <array>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <sys/auxv.h>
#include <asm/hwcap.h>
#include <cstring>
#include <vector>
namespace gcbe {void sha1(const std::uint8_t*,std::size_t,std::uint8_t[20]);}
extern "C" void tos_sha1_arm(const std::uint8_t*,std::size_t,std::uint8_t[20]);
namespace {
void verify_hash(const unsigned char* in,std::size_t n,unsigned char out[20]){
 static const bool accelerated=[](){
   if(!(getauxval(AT_HWCAP)&HWCAP_SHA1))return false;
   std::array<unsigned char,257> test{};for(unsigned i=0;i<test.size();++i)test[i]=(i*17u+9u)&255;
   unsigned char a[20],b[20];gcbe::sha1(test.data(),test.size(),a);tos_sha1_arm(test.data(),test.size(),b);
   if(std::memcmp(a,b,20))return false;
   std::fprintf(stderr,"TOS LZX native: ARM SHA1 available, parity verified\n");return true;
 }();
 if(accelerated)tos_sha1_arm(in,n,out);else gcbe::sha1(in,n,out);
}
struct Block{unsigned src,dst,in,out,offset;};
std::vector<Block> blocks;
std::vector<unsigned char> cipher;
std::vector<gc_ctx> history;
std::array<unsigned char,32768> output;
tos::LzxDecoder decoder;
unsigned bits=0,window=0,started=0,accepted=0,rejected=0,replayed=0,replay_bad=0;
unsigned long long elapsed=0,bytes=0;
bool enabled(){static bool e=std::getenv("TOS_QA_LZX_NATIVE")!=nullptr;return e;}
bool ram(unsigned a,unsigned n){return a>=0x80000000u&&a<0x81800000u&&n<=0x81800000u-a;}
bool overlap(unsigned a,unsigned n,unsigned b,unsigned m){return a<b+m&&b<a+n;}
unsigned le16(const unsigned char*p){return unsigned(p[0])|(unsigned(p[1])<<8);}
void clear(){blocks.clear();cipher.clear();history.clear();}
bool make_plan(gc_ctx*c){
 if(bits!=15&&bits!=16)return false;
 if(!ram(c->r[1]+12,2)||c->r[20]!=0||c->r[5]<0x80000008u)return false;
 const unsigned count=gcrt::read16(c->r[1]+12);
 if(!count||count>256||!ram(window,1u<<bits))return false;
 unsigned pos=c->r[5]-8,base=pos,dst=c->r[3],start=dst,output_total=0;
 blocks.clear();blocks.reserve(count);
 for(unsigned i=0;i<count;i++){
  if(!ram(pos,8))return false;
  auto*h=reinterpret_cast<const unsigned char*>(gcrt::host(pos));
  unsigned m=le16(h+4),n=le16(h+6);
  if(!m||!n||n>32768||!ram(pos+8,m)||!ram(dst,n)||output_total+n>8u*1024*1024)return false;
  if(i==0&&(m!=c->r[6]||n!=c->r[4]))return false;
  blocks.push_back({pos+8,dst,m,n,pos+8-base});
  pos+=8+m;dst+=n;output_total+=n;
 }
 const unsigned len=pos-base;
 if(!ram(base,len)||!ram(start,output_total)||overlap(base,len,start,output_total)||overlap(window,1u<<bits,start,output_total)||overlap(window,1u<<bits,base,len))return false;
 const auto sp=c->r[1];if(sp<0x80000200u||overlap(start,output_total,sp-512,1024)||overlap(base,len,sp-512,1024))return false;
 gcrt::gx_before_dma(base&0x01ffffffu,len,false);
 unsigned char hash[20];auto* raw=reinterpret_cast<const unsigned char*>(gcrt::host(base));
 verify_hash(raw,len,hash);
 const auto it=std::lower_bound(std::begin(known_cabs),std::end(known_cabs),hash,[](const KnownCab& p,const auto* q){return std::memcmp(p.sha,q,20)<0;});
 if(it==std::end(known_cabs)||std::memcmp(it->sha,hash,20)||it->len!=len||it->frames!=count||it->out!=output_total||it->bits!=bits)return false;
 cipher.assign(raw,raw+len);history.clear();history.reserve(count);
 return decoder.init(bits);
}
void report(const char* why){std::fprintf(stderr,"TOS LZX native: %s cabinets=%u accepted=%u fallback=%u replayed=%u replay_bad=%u bytes=%llu total_cpu_ms=%.3f\n",why,started,accepted,rejected,replayed,replay_bad,bytes,elapsed/1e6);}
unsigned long long cpu(){timespec t{};clock_gettime(CLOCK_THREAD_CPUTIME_ID,&t);return 1000000000ull*t.tv_sec+t.tv_nsec;}
void replay(gc_func original){
 for(auto& ctx:history){
  const unsigned dst=ctx.r[3],n=ctx.r[4]; unsigned char before[20],after[20];
  verify_hash(reinterpret_cast<const unsigned char*>(gcrt::host(dst)),n,before);
  original(&ctx);++replayed;
  verify_hash(reinterpret_cast<const unsigned char*>(gcrt::host(dst)),n,after);
  if(ctx.r[3]!=0||std::memcmp(before,after,20))++replay_bad;
 }
 report("replay fallback");
 clear();bits=0;
}
}
extern "C" void wrap_TosLzxInit(gc_ctx*c,gc_func original){
 if(!enabled()){original(c);return;}
 if(!history.empty())report("previous cabinet");
 const unsigned b=c->r[4],w=c->r[3];
 const bool match=c->lr==0x8015abccu&&gcrt::read32(0x8015abc4u)==0x7ea3ab78u&&gcrt::read32(0x8015abc8u)==0x480027c5u;
 original(c);clear();bits=match?b:0;window=w;
 if(match)++started;
}
extern "C" void wrap_TosLzxFrame(gc_ctx*c,gc_func original){
 if(!enabled()){original(c);return;}
 const bool match=c->lr==0x8015acacu&&gcrt::read32(0x8015af34u)==0x9421ff90u&&gcrt::read32(0x8015af38u)==0x7c0802a6u&&gcrt::read32(0x8015aca8u)==0x4800028du;
 const auto t=cpu();
 if(!match||gcrt::virtual_time){if(!history.empty())replay(original);original(c);return;}
 if(history.empty()&&blocks.empty()){
  if(!make_plan(c)){clear();bits=0;++rejected;original(c);return;}
 }
 const auto i=history.size();
 static bool forced=false;
 if(!forced&&i>=2&&std::getenv("TOS_QA_LZX_REPLAY_TEST")){
  forced=true; replay(original);++rejected;original(c);return;
 }
 if(i>=blocks.size()||c->r[20]!=i){replay(original);++rejected;original(c);return;}
 const auto b=blocks[i];
 if(c->r[3]!=b.dst||c->r[4]!=b.out||c->r[5]!=b.src||c->r[6]!=b.in||c->r[31]!=b.src||c->r[30]!=b.dst||
    std::memcmp(gcrt::host(b.src),cipher.data()+b.offset,b.in)!=0||
    !decoder.decode_frame(cipher.data()+b.offset,b.in,output.data(),b.out)){
  replay(original);++rejected;original(c);return;
 }
 history.push_back(*c);
 gcrt::gx_before_dma(b.dst&0x01ffffffu,b.out,true);
 gcrt::ram_will_write(b.dst&0x01ffffffu,b.out);
 std::memcpy(gcrt::host(b.dst),output.data(),b.out);c->r[3]=0;
 elapsed+=cpu()-t;bytes+=b.out;++accepted;
 if(accepted<=4||accepted%64==0)report("frame");
}
