
#include "gcrt/runtime.hpp"
#include <arm_neon.h>
#include <cstring>
// Exact no-burst fast path. All threshold crossings retain the authentic translated routine:
// a header burst precedes source loads and body bursts can expose callbacks/events.
extern "C" bool tos_general_matrix(gc_ctx* c) {
 const uint32_t a=c->r[3],idx=c->r[4];const unsigned fill=gc_gp.fill;
 if(idx>61||c->gqr[0]!=0||(a&3u)||a<0x80000000u||a>0x817fffd0u||fill>=GC_GATHER_BATCH-53)return false;
 const uint8x16_t raw0=vld1q_u8(gcrt::host(a)),raw1=vld1q_u8(gcrt::host(a+16)),raw2=vld1q_u8(gcrt::host(a+32));
 const uint32x4_t bits0=vreinterpretq_u32_u8(vrev32q_u8(raw0)),bits1=vreinterpretq_u32_u8(vrev32q_u8(raw1)),bits2=vreinterpretq_u32_u8(vrev32q_u8(raw2));
 const uint32x4_t ex=vdupq_n_u32(0x7f800000u);
 auto bad=[&](uint32x4_t x){return vceqq_u32(vandq_u32(x,ex),ex);};
 if(vmaxvq_u32(vorrq_u32(vorrq_u32(bad(bits0),bad(bits1)),bad(bits2))))return false;
 const uint32_t header=__builtin_bswap32((idx<<2)|0x000b0000u);
 auto* dst=gc_gp.bytes+fill;
 dst[0]=0x10;std::memcpy(dst+1,&header,4);
 vst1q_u8(dst+5,raw0);vst1q_u8(dst+21,raw1);vst1q_u8(dst+37,raw2);
 gc_gp.fill=fill+53;
 const auto f1=vcvt_f64_f32(vget_low_f32(vreinterpretq_f32_u32(bits2)));
 const auto f2=vcvt_high_f64_f32(vreinterpretq_f32_u32(bits1));
 c->f[1]=vgetq_lane_f64(f1,0);c->ps1[1]=vgetq_lane_f64(f1,1);
 c->f[2]=vgetq_lane_f64(f2,0);c->ps1[2]=vgetq_lane_f64(f2,1);
 c->r[4]=0xcc008000u;
 return true;
}
extern "C" void wrap_TosSnowMatrix(gc_ctx*,gc_func);
extern "C" void wrap_TosGeneralMatrix(gc_ctx* c,gc_func original){
 if(c->lr==0x8002b104u)return wrap_TosSnowMatrix(c,original);
 if(!tos_general_matrix(c))original(c);
}
