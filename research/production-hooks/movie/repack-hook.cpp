
#include <cstdint>
#include <cstring>
#include "yuv-lut.hpp"
static inline void pair(std::uint8_t*ar,std::uint8_t*gb,const std::uint8_t*y,int rr,int gg,int bb) {
 const int y0=values[0][y[0]], y1=values[0][y[1]];const auto* c=original_lut+2560;
 const std::uint32_t a=0x00ff00ffu|(std::uint32_t(c[y0+rr])<<8)|(std::uint32_t(c[y1+rr])<<24);
 const std::uint32_t g=std::uint32_t(c[y0+gg])|(std::uint32_t(c[y0+bb])<<8)|(std::uint32_t(c[y1+gg])<<16)|(std::uint32_t(c[y1+bb])<<24);
 std::memcpy(ar,&a,4);std::memcpy(gb,&g,4);
}
extern "C" void native_yuv(const std::uint8_t*src,std::uint8_t*dst,unsigned w,unsigned h){
 const auto*Y=src;const auto*U=Y+w*h;const auto*V=U+w*h/4;
 for(unsigned row=0;row<h;row+=4){
  const auto*y0=Y+row*w;const auto*y1=y0+w;const auto*y2=y1+w;const auto*y3=y2+w;
  const auto*u0=U+(row/2)*(w/2);const auto*u1=u0+w/2;
  const auto*v0=V+(row/2)*(w/2);const auto*v1=v0+w/2;
  for(unsigned x=0;x<w;x+=4,dst+=64){
   for(unsigned col=0;col<4;col+=2){
    unsigned j=(x+col)/2;unsigned u=u0[j],v=v0[j];int rr=values[1][v],gg=values[2][v]+values[3][u],bb=values[4][u];
    pair(dst+col*2,dst+32+col*2,y0+x+col,rr,gg,bb);pair(dst+8+col*2,dst+40+col*2,y1+x+col,rr,gg,bb);
    u=u1[j];v=v1[j];rr=values[1][v];gg=values[2][v]+values[3][u];bb=values[4][u];
    pair(dst+16+col*2,dst+48+col*2,y2+x+col,rr,gg,bb);pair(dst+24+col*2,dst+56+col*2,y3+x+col,rr,gg,bb);
   }
  }
 }
}

#include "gcrt/runtime.hpp"
#include "gcrt/gx.hpp"
#include <cstdlib>
namespace gcrt { unsigned tos_qa_movie_media(unsigned); }
namespace {
bool valid_ram(unsigned a,unsigned n){return a>=0x80000000u&&a<0x81800000u&&n<=0x81800000u-a;}
bool overlap(unsigned a,unsigned n,unsigned b,unsigned m){return a<b+m&&b<a+n;}
unsigned repack_hits=0,repack_fallbacks=0;
std::uint64_t repack_ns=0;
unsigned reject_repack(const char* why){
 if(++repack_fallbacks<=8||repack_fallbacks%300==0)gcrt::log("HVQM repack fallback #%u %s native=%u\n",repack_fallbacks,why,repack_hits);return 1;
}
}
extern "C" unsigned tos_qa_native_repack(gc_ctx*c,unsigned pc){
 static const bool enabled=std::getenv("TOS_QA_MOVIE_REPACK")!=nullptr;
 if(!enabled)return 1;
 if(pc!=0x800f063cu||gcrt::read32(pc)!=0x9421ffd0u||gcrt::read32(pc+4)!=0x7c0802a6u||gcrt::read32(0x800f0b4c)!=0x48003c09u||gcrt::read32(0x800f0b60)!=0x4e800020u)return reject_repack("function");
 if(!((c->lr==0x8007d8d4u&&gcrt::read32(0x8007d8d0u)==0x48072d6du)||(c->lr==0x8007db9cu&&gcrt::read32(0x8007db98u)==0x48072aa5u)))return reject_repack("caller");
 const unsigned src=c->r[3],dst=c->r[4],w=c->r[5],h=c->r[6],desc=c->r[28],r13=c->r[13];
 if(w!=640u||(h!=336u&&h!=480u)||(dst&31u)||c->r[26]!=src||c->r[27]!=w)return reject_repack("dimensions/registers");
 if(r13<31012u||!valid_ram(r13-31012u,48)||!valid_ram(desc,20))return reject_repack("descriptor bounds");
 const unsigned player=gcrt::read32(r13-31012u);
 if(!gcrt::tos_qa_movie_media(player)||!valid_ram(player,1120)||!gcrt::read32(player+924)||gcrt::read32(player+932)||gcrt::read32(player+84)!=w||gcrt::read32(player+88)!=h||gcrt::read32(r13-30968u)!=dst||gcrt::read32(desc+16)!=src)return reject_repack("player identity");
 const unsigned in=w*h*3/2,out=w*h*4;constexpr unsigned lut=0x802a3178u, n=sizeof(original_lut);
 if(!valid_ram(src,in)||!valid_ram(dst,out)||overlap(src,in,dst,out)||overlap(src,in,lut,n)||overlap(dst,out,lut,n))return reject_repack("memory overlap/bounds");
 if(std::memcmp(gcrt::host(lut),original_lut,n))return reject_repack("live LUT");
 const auto t=gcrt::now_ns();
 gcrt::gx_before_dma(src&0x01ffffffu,in,false);gcrt::gx_before_dma(dst&0x01ffffffu,out,true);gcrt::ram_will_write(dst&0x01ffffffu,out);
 native_yuv(gcrt::host(src),gcrt::host(dst),w,h);
 repack_ns+=gcrt::now_ns()-t;
 if(++repack_hits==1||repack_hits%300==0)gcrt::log("HVQM native repack #%u fallback=%u cumulative_ns=%llu\n",repack_hits,repack_fallbacks,(unsigned long long)repack_ns);
 return 0;
}
