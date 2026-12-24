#include <arm_neon.h>
#include <cstddef>
#include <cstdint>
#include <cstring>
namespace {
void block(std::uint32_t h[5],const std::uint8_t* p){
 std::uint32_t w[80];
 for(unsigned i=0;i<16;++i){std::uint32_t v;std::memcpy(&v,p+4*i,4);w[i]=__builtin_bswap32(v);}
 for(unsigned i=16;i<80;++i){auto x=w[i-3]^w[i-8]^w[i-14]^w[i-16];w[i]=(x<<1)|(x>>31);}
 auto abcd=vld1q_u32(h);const auto old=abcd;auto e=h[4];
 for(unsigned i=0;i<80;i+=4){
  const auto next=vsha1h_u32(vgetq_lane_u32(abcd,0));
  auto k=vdupq_n_u32(i<20?0x5a827999u:i<40?0x6ed9eba1u:i<60?0x8f1bbcdcu:0xca62c1d6u);
  auto wk=vaddq_u32(vld1q_u32(w+i),k);
  if(i<20)abcd=vsha1cq_u32(abcd,e,wk);
  else if(i<40||i>=60)abcd=vsha1pq_u32(abcd,e,wk);
  else abcd=vsha1mq_u32(abcd,e,wk);
  e=next;
 }
 vst1q_u32(h,vaddq_u32(old,abcd));h[4]+=e;
}
}
extern "C" void tos_sha1_arm(const std::uint8_t* in,std::size_t size,std::uint8_t out[20]){
 std::uint32_t h[5]={0x67452301u,0xefcdab89u,0x98badcfeu,0x10325476u,0xc3d2e1f0u};
 const auto length=static_cast<std::uint64_t>(size)*8;
 while(size>=64){block(h,in);in+=64;size-=64;}
 std::uint8_t tail[128]={};if(size)std::memcpy(tail,in,size);tail[size]=0x80;unsigned n=size<56?64:128;
 for(unsigned i=0;i<8;++i)tail[n-1-i]=static_cast<std::uint8_t>(length>>(8*i));
 block(h,tail);if(n==128)block(h,tail+64);
 for(unsigned i=0;i<5;++i){const auto x=__builtin_bswap32(h[i]);std::memcpy(out+4*i,&x,4);}
}
