#include "gcrt/runtime.hpp"
#include <cstdio>
#include <cstdlib>
namespace {
bool ram(unsigned a,unsigned n){return a>=0x80000000u&&a<0x81800000u&&n<=0x81800000u-a;}
unsigned state_wait(gc_ctx*c){
 if(c->lr!=0x800ef2ccu||gcrt::read32(0x8016db50)!=0x9421fff0u||
    gcrt::read32(0x800ef2c8)!=0x4807e889u||gcrt::read32(0x800ef2cc)!=0x2c030003u||
    gcrt::read32(0x800ef2d0)!=0x41820014u||gcrt::read32(0x800ef2e0)!=0x4bffffe4u||
    !(gc_msr&0x8000u))return 0;
 if(c->r[3]!=gcrt::read32(0x8034d11cu))return 0;
 auto q=gcrt::read32(0x8034d120u);
 if(!ram(q,2)||gcrt::read8(q)!=1||gcrt::read8(q+1)!=2)return 0;
 return q;
}
}
extern "C" void wrap_TosSoundLoadWait(gc_ctx*c,gc_func original){
 static const bool enabled=std::getenv("TOS_QA_SOUND_WAIT")!=nullptr;
 static unsigned calls=0;
 if(enabled&&state_wait(c)){
  if(++calls<=4||(calls&(calls-1u))==0)std::fprintf(stderr,"TOS sound loader wait: pump %u id=%u\n",calls,c->r[3]);
  gc_spin(c);
 }
 original(c);
}

