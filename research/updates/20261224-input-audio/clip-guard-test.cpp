#include "starlet/dsp/microcode.hpp"
#include <vector>
#include <memory>
#include <cstdint>
#include <cstdlib>
#include <cassert>
#include <cstdio>
#include <algorithm>
using namespace starlet::dsp;
namespace starlet::dsp {std::unique_ptr<Microcode> create_ax(Host&,uint32_t,const Options&);std::unique_ptr<Microcode> create_ax_reference(Host&,uint32_t,const Options&);}
struct H:Host {
 std::vector<uint8_t> mem=std::vector<uint8_t>(65536),a=std::vector<uint8_t>(kAramBytes);
 std::vector<uint32_t> mails;
 uint8_t* main_memory(uint32_t addr,uint32_t len) override {return addr<=mem.size()&&len<=mem.size()-addr?mem.data()+addr:nullptr;}
 const uint8_t* aram() override{return a.data();}
 void send_mail(uint32_t v,bool irq) override{assert(irq);mails.push_back(v);}
 void raise_interrupt() override{assert(false);}void post_interrupt() override{assert(false);}
 void w16(unsigned addr,uint16_t v){mem[addr]=v>>8;mem[addr+1]=v;}
 void w32(unsigned addr,uint32_t v){w16(addr,v>>16);w16(addr+2,v);}
 int16_t read16(unsigned addr){return int16_t(uint16_t(mem[addr])<<8|mem[addr+1]);}
};
std::vector<int16_t> scenario(bool reference,bool guard){
 H h; Options opt;opt.render_inline=true;
 if(guard)setenv("TOS_AX_CLIP_GUARD","1",1);else unsetenv("TOS_AX_CLIP_GUARD");
 auto m=reference?create_ax_reference(h,0x249ff028,opt):create_ax(h,0x249ff028,opt);
 m->start();assert(h.mails.back()==0xdcd10000);
 std::vector<uint16_t> list={7,0,0x1000,0xe,0,0x2000,0,0x2400,0xf};
 for(unsigned i=0;i<list.size();++i)h.w16(0x100+2*i,list[i]);
 std::vector<int16_t> out;
 for(int block=0;block<16;++block){
  int peak=(block==0?10000:block<4?60000:10000);
  for(int i=0;i<160;++i)h.w32(0x1000+4*i,uint32_t(i%2?peak:-peak));
  m->mail(0xbabe0000|(list.size()*2));m->mail(0x100);
  assert(h.mails.back()==0xdcd10002);
  for(unsigned i=0;i<320;++i)out.push_back(h.read16(0x2400+2*i));
  m->mail(0);assert(h.mails.back()==0xdcd10001);
 }
 return out;
}
int main(int argc,char** argv){
 bool enabled=argc>1;
 auto ref=scenario(true,false);
 auto candidate=scenario(false,enabled);
 auto clips=[](const auto& v){return std::count_if(v.begin(),v.end(),[](int16_t x){return x==32767||x==-32768;});};
 assert(clips(ref)>0);
 if(enabled){
  assert(clips(candidate)==0);
  assert(std::equal(ref.begin(),ref.begin()+320,candidate.begin()));
  assert(candidate[320] < 0 && candidate[322] > 0);
  std::printf("Headroom guard: %ld -> %ld synthetic clipped samples; quiet pre-overload block identical; original DSP mail/state cadence maintained.\n",(long)clips(ref),(long)clips(candidate));
 }else{assert(ref==candidate);std::puts("Headroom disabled: original output bit-identical, including saturation.");}
}
