#include "reverb-model.hpp"
#include <cstdlib>
#include <algorithm>
namespace {
bool rev_parallel_safe(unsigned in,unsigned rv){
    struct Span{unsigned a,b;};
    Span spans[20];unsigned count=0;
    auto add=[&](unsigned a,unsigned len){if(!len||count>=20)return false;for(unsigned j=0;j<count;++j)if(a<spans[j].b&&spans[j].a<a+len)return false;spans[count++]={a,a+len};return true;};
    if(!add(in,1920)||!add(rv,316)||!add(0x8035e38c,20))return false;
    unsigned n=gcrt::read32(rv+288);
    for(unsigned ch=0;ch<3;++ch){
        if(n&&!add(gcrt::read32(rv+292+4*ch),4*n))return false;
        for(unsigned bank=0;bank<2;++bank)for(unsigned line=0;line<2;++line){
            auto a=rv+bank*120+ch*40+line*20;
            if(!add(gcrt::read32(a+12),gcrt::read32(a+8)))return false;
        }
    }
    return true;
}

bool stack_safe(unsigned sp,unsigned in,unsigned rv){
 if(sp<0x80000090u||sp>=0x81800000u||sp&7u)return false;
 const unsigned lo=sp-144,hi=sp;
 auto overlap=[&](unsigned a,unsigned n){return a<hi&&lo<a+n;};
 if(overlap(in,1920)||overlap(rv,316)||overlap(0x8035e38c,20))return false;
 const unsigned n=gcrt::read32(rv+288);
 for(unsigned ch=0;ch<3;ch++){
  if(n&&overlap(gcrt::read32(rv+292+4*ch),4*n))return false;
  for(unsigned bank=0;bank<2;bank++)for(unsigned line=0;line<2;line++){
   const unsigned a=rv+bank*120+ch*40+line*20;
   if(overlap(gcrt::read32(a+12),gcrt::read32(a+8)))return false;
  }
 }
 return true;
}
}
static unsigned fast_reverb(gc_ctx*c,unsigned pc){
 static const bool enabled=std::getenv("TOS_QA_AX_REVERB_RAW")!=nullptr;
 static unsigned accepted=0,fallback=0;static uint64_t ns=0;
 if(!enabled)return 1;
 const unsigned in=c->r[3],rv=c->r[4],sp=c->r[1];
 if(gcrt::virtual_time || c->attn || gc_attn || pc!=0x80151530u||c->lr!=0x801518f8u||gcrt::read32(pc)!=0x9421ff70u||
    gcrt::read32(pc+4)!=0xbe210008u||gcrt::read32(0x801518f4u)!=0x4bfffc3du||
    !rev_safe(in,rv)||!rev_parallel_safe(in,rv)||!stack_safe(sp,in,rv)){
  if(++fallback<=4||fallback%2048==0)gcrt::log("AX raw reverb fallback=%u accepted=%u\n",fallback,accepted);
  return 1;
 }
 const auto t=gcrt::now_ns();
 // The guest's stack frame is scratch, but preserve its exact stores too.
 const unsigned q=sp-144;gcrt::write32(q,sp);
 for(unsigned r=17;r<32;r++)gcrt::write32(q+8+4*(r-17),c->r[r]);
 for(unsigned r=14;r<=20;r++)gc_st64(gc_mem,q+88+8*(r-14),gc_d2u(c->f[r]));
 gcrt::write32(q+80,0x43300000u);gcrt::write32(q+84,gcrt::read32(in+1916)^0x80000000u);
 ReverbRam mem; RevExit out{};
 #if defined(__aarch64__)
 std::uint64_t fpcr; asm volatile("mrs %0, fpcr":"=r"(fpcr));
 // Exact bias subtraction yields the signed integer; only normal FPCR can
 // use direct SCVTF (non-default rounding/flush/exception modes retain original).
 if(fpcr==0 && gc_ld64(gc_mem,0x8035e398u)==0x4330000080000000ULL)
   rev_model<true>(mem,in,rv,&out);
 else
 #endif
   rev_model(mem,in,rv,&out);
 c->r[3]=in+1920;c->r[5]=3;
 c->r[6]=gcrt::read32(rv+112);c->r[7]=gcrt::read32(rv+212);c->r[8]=gcrt::read32(rv+232);
 c->r[9]=out.r9;c->r[10]=out.r10;c->r[11]=out.r11;c->r[12]=out.r12;
 c->ctr=0;
 auto cmp=[&](unsigned cr,int x,int y){c->cr[4*cr]=x<y;c->cr[4*cr+1]=x>y;c->cr[4*cr+2]=x==y;c->cr[4*cr+3]=c->so!=0;};
 cmp(0,3,3);cmp(1,out.cr1r,out.cr1n);cmp(5,out.cr5r,out.cr56n);cmp(6,out.cr6r,out.cr56n);cmp(7,gcrt::read32(rv+288),0);
 auto single=[&](unsigned reg,float f){c->f[reg]=c->ps1[reg]=double(f);};
 single(2,gc_u2f(gcrt::read32(rv+240)));single(3,out.f3);single(4,out.f4);
 c->f[5]=gc_u2d(gc_ld64(gc_mem,0x8035e398));single(6,gc_u2f(gcrt::read32(0x8035e38c)));
 c->f[7]=out.f7;c->ps1[7]=out.ps7;single(8,out.f8);single(9,out.f9);c->f[10]=gc_u2d(out.f10);
 single(11,gc_u2f(gcrt::read32(rv+284)));single(12,out.f12);c->f[13]=out.f13;if(gcrt::read32(rv+288))c->ps1[13]=out.f13;
 c->ps1[14]=out.ps14;c->ps1[15]=out.ps15;c->ps1[16]=out.ps16;c->ps1[17]=out.ps17;
 c->ps1[18]=out.ps18;c->ps1[19]=out.ps19;c->ps1[20]=out.ps20;
 ns+=gcrt::now_ns()-t;
 if(++accepted==1||accepted%2048==0){gcrt::log("AX raw reverb accepted=%u fallback=%u avg_us=%.3f\n",accepted,fallback,ns/1000.0/(accepted==1?1:2048));ns=0;}
 return 0;
}

extern "C" void wrap_TosRawReverb(gc_ctx* c,gc_func original){if(fast_reverb(c,0x80151530u))original(c);}
