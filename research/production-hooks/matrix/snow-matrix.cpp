#include "gcrt/runtime.hpp"
#include <arm_neon.h>
#include <cstring>
#include <cstdlib>
#include <cstdio>
// A snow-only exact matrix upload. Nonfinite or atypical input uses original function.
extern "C" bool tos_snow_matrix(gc_ctx*c) {
 const auto a=c->r[3];const unsigned fill=gc_gp.fill;
 if(c->lr!=0x8002b104u||c->r[4]!=0||c->gqr[0]!=0||(a&3u)||a<0x80000000u||a>0x817fffd0u||fill>=GC_GATHER_BATCH)return false;
 uint8_t bytes[53]; bytes[0]=0x10; bytes[1]=0;bytes[2]=0x0b;bytes[3]=0;bytes[4]=0;
 double f[6],p[6];
 const uint32x4_t mask=vdupq_n_u32(0x7f800000u);
 #pragma GCC unroll 3
 for(unsigned row=0;row<3;row++){
  auto raw=vld1q_u8(gcrt::host(a+16*row));
  auto bits=vreinterpretq_u32_u8(vrev32q_u8(raw));
  if(vmaxvq_u32(vandq_u32(bits,mask))==0x7f800000u)return false;
  vst1q_u8(bytes+5+16*row,raw);
  auto fl=vreinterpretq_f32_u32(bits);
  auto lo=vcvt_f64_f32(vget_low_f32(fl));auto hi=vcvt_f64_f32(vget_high_f32(fl));
  vst1q_f64(f+4-2*row,vzip1q_f64(hi,lo));
  vst1q_f64(p+4-2*row,vzip2q_f64(hi,lo));
 }
 if(fill+53<GC_GATHER_BATCH){memcpy(gc_gp.bytes+fill,bytes,53);gc_gp.fill=fill+53;}
 else {
  // At most one threshold crossing. Retain the exact store boundary.
  unsigned split=fill+5>=GC_GATHER_BATCH?5:5+8*((GC_GATHER_BATCH-fill-5+7)/8);
  memcpy(gc_gp.bytes+fill,bytes,split);gc_gp.fill=fill+split;gc_gather_burst();
  memcpy(gc_gp.bytes+gc_gp.fill,bytes+split,53-split);gc_gp.fill+=53-split;
 }
 c->f[1]=f[1];c->f[2]=f[2];c->ps1[1]=p[1];c->ps1[2]=p[2];
 c->r[4]=0xcc008000u;
 return true;
}
extern "C" void wrap_TosSnowMatrix(gc_ctx*c,gc_func original){
 static const bool on=getenv("TOS_QA_SNOW_MATRIX")!=nullptr;
 if(!on||!tos_snow_matrix(c))original(c);
}
