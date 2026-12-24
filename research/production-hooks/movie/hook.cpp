
#include "gcrt/runtime.hpp"
#include "gcrt/gx.hpp"
#include <algorithm>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <vector>
#include <iterator>
#include "packet-fingerprints.hpp"
extern "C" void *native_init(unsigned,unsigned,unsigned,unsigned);
extern "C" void native_free(void*);
extern "C" void native_decode(void*,unsigned,const void*,void*,void*,void*);
namespace gcrt { unsigned tos_qa_movie_media(unsigned); }
namespace {
struct NativeSession {void* context=nullptr;unsigned seq=0,work=0,w=0,h=0,media=0;unsigned count=0;std::uint64_t ns=0;};
NativeSession session;
std::vector<std::uint8_t> seed_picture;
unsigned seeds=0;
unsigned accepted=0,rejected=0;
bool ram(unsigned a,unsigned n){return a>=0x80000000u && a<0x81800000u && n<=0x81800000u-a;}
bool overlap(unsigned a,unsigned n,unsigned b,unsigned m){return a<b+m && b<a+n;}
void reset_session(){native_free(session.context);session=NativeSession{};}
unsigned reject(const char* reason){
 if(++rejected<=8 || rejected%300==0)gcrt::log("HVQM native fallback #%u reason=%s accepted=%u\n",rejected,reason,accepted);
 reset_session();return 1;
}
std::uint64_t fingerprint(const std::uint8_t*p,unsigned n){
 std::uint64_t h=0x9e3779b97f4a7c15ull;
 while(n>=8){std::uint64_t x;std::memcpy(&x,p,8);h=(h^x)*0x100000001b3ull;p+=8;n-=8;}
 while(n--)h=(h^*p++)*0x100000001b3ull;
 return h;
}
bool known(const std::uint8_t*p,unsigned n,unsigned typ,unsigned w,unsigned h,unsigned hs,unsigned vs,unsigned media){
 const auto hash=fingerprint(p,n);
 auto a=std::lower_bound(std::begin(known_packets),std::end(known_packets),hash,[](const KnownPacket&k,std::uint64_t h){return k.hash<h;});
 for(;a!=std::end(known_packets)&&a->hash==hash;++a)
  if(a->size==n && a->type==typ && a->w==w && a->h==h && a->hs==hs && a->vs==vs&&a->media==(media&255u))return true;
 return false;
}
}
extern "C" unsigned hle_TosQaHVQM(gc_ctx*c,unsigned pc){
 static const bool enabled=std::getenv("TOS_QA_HVQM_NATIVE")!=nullptr;
 if(!enabled)return 1;
 const unsigned typ=pc==0x801567c8u?0x10u:pc==0x80156c1cu?0x20u:0u;
 if(!typ)return reject("pc");
 const unsigned lr=typ==0x10?0x8015762cu:0x80157668u;
 if(c->lr!=lr||gcrt::read32(lr-4)!=(typ==0x10?0x4bfff1a1u:0x4bfff5b9u))return reject("dispatch call");
 if(gcrt::read32(pc)!=(typ==0x10?0x9421ffe0u:0x9421fff0u)||gcrt::read32(pc+4)!=0x7c0802a6u)return reject("entry");
 const unsigned seq=c->r[3],frame=c->r[4],out=c->r[5],past=c->r[6],sp=c->r[1];
 if(seq<72 || frame<4 || !ram(seq-72,1120)||!ram(sp,48)||!ram(frame-4,8))return reject("header bounds");
 const unsigned player=seq-72,work=gcrt::read32(seq),w=gcrt::read16(seq+4),h=gcrt::read16(seq+6),hs=gcrt::read8(seq+8),vs=gcrt::read8(seq+9);
 const unsigned media=gcrt::tos_qa_movie_media(player);if(!media)return reject("disc/file");
 if(w!=640||(h!=336&&h!=480)||hs!=2||vs!=2||!ram(work,0x819e))return reject("layout");
 if(c->r[29]!=player||(c->r[30]&0xffff)!=typ||c->r[31]!=gcrt::read32(frame-4))return reject("dispatch registers");
 const unsigned n=gcrt::read32(sp+44),capacity=gcrt::read32(player+916),buf=gcrt::read32(player+920);
 if(gcrt::read16(sp+40)!=1||gcrt::read16(sp+42)!=typ||n<80||n>capacity||n>0x80000u||frame!=buf+4||!ram(buf,n+3))return reject("packet bounds");
 const unsigned desc=gcrt::read32(player+1016),pastdesc=gcrt::read32(player+1012),planes=w*h*3/2;
 if(!ram(desc,20)||gcrt::read32(desc+12)!=out||!ram(out,planes)||overlap(buf,n,out,planes))return reject("output layout");
 if(typ==0x20&&(!ram(pastdesc,20)||gcrt::read32(pastdesc+12)!=past||!ram(past,planes)||overlap(past,planes,out,planes)||overlap(past,planes,buf,n)))return reject("reference layout");
 if(!known(gcrt::host(buf),n,typ,w,h,hs,vs,media))return reject("unverified packet");
 if(typ==0x10){
  reset_session();session.context=native_init(w,h,hs,vs);session.seq=seq;session.work=work;session.w=w;session.h=h;session.media=media;
  if(!session.context)return reject("native allocation");
  seed_picture.resize(planes);
  native_decode(session.context,typ,gcrt::host(frame),seed_picture.data(),nullptr,nullptr);
  ++seeds;
  if(seeds==1||seeds%30==0)gcrt::log("HVQM native seed #%u (original I retained)\n",seeds);
  return 1; // Original guest I is essential: it maintains guest scratch for safe P fallback.
 }
 if(!session.context||session.seq!=seq||session.work!=work||session.w!=w||session.h!=h||session.media!=media)return reject("missing I frame context");
 const auto t=gcrt::now_ns();
 gcrt::gx_before_dma(out&0x01ffffffu,planes,true);gcrt::ram_will_write(out&0x01ffffffu,planes);
 native_decode(session.context,typ,gcrt::host(frame),gcrt::host(out),gcrt::host(past),nullptr);
 session.ns+=gcrt::now_ns()-t;++session.count;
 ++accepted;if(accepted==1||accepted%300==0)gcrt::log("HVQM native decoded=%u fallback=%u current GOP n=%u decode_ns=%llu\n",accepted,rejected,session.count,(unsigned long long)session.ns);
 return 0;
}
