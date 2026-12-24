#include "starlet/dsp/microcode.hpp"
#include "starlet/dsp/recording.hpp"
#include <algorithm>
#include <array>
#include <cassert>
#include <cstdint>
#include <cstdlib>
#include <cstdio>
#include <memory>
#include <vector>
using namespace starlet::dsp;
namespace starlet::dsp {void finish_gamecube_ax(Microcode*); std::unique_ptr<Microcode> create_ax_reference(Host&,std::uint32_t,const Options&);std::unique_ptr<Microcode> create_ax(Host&,std::uint32_t,const Options&);}
using U8=std::uint8_t; using U16=std::uint16_t; using U32=std::uint32_t;
struct Console:Host {
  std::vector<U8> mem=std::vector<U8>(65536), samples=std::vector<U8>(kAramBytes);
  std::vector<U32> mails; Recorder rec{65536};
  U8* main_memory(U32 a,U32 n) override {if(a<=mem.size() && n<=mem.size()-a){rec.main_access(a,&mem[a],n);return &mem[a];}return nullptr;}
  const U8* aram() override {return samples.data();}
  void send_mail(U32 m,bool irq) override {assert(irq); mails.push_back(m); rec.mail_out(m,irq);}
  void raise_interrupt() override {assert(false);}
  void post_interrupt() override {assert(false);}
  void w(U32 a,U16 v) {mem[a]=v>>8;mem[a+1]=v;}
};
std::vector<U8> run(bool worker,bool neon,bool reference) {
  Console h;
  assert(h.rec.open("synthetic-voices-output.rec")); Options o; o.full_reads=true; o.render_inline=true;
  if (worker) setenv("TOS_QA_AX_WORKER","1",1); else unsetenv("TOS_QA_AX_WORKER");
  if(neon)setenv("TOS_QA_AX_NEON","1",1); else unsetenv("TOS_QA_AX_NEON");
  auto ax=reference?create_ax_reference(h,0x249ff028,o):create_ax(h,0x249ff028,o);
  assert(ax);
  ax->start();
  assert(h.mails.back()==0xdcd10000);
  // Studio, first voice, process voices, dump stereo buses, final DSP mail.
  const std::vector<U16> list={0,0,0x0200,2,0,0x300,3,6,0,0x1000,0xE,0,0x2000,0,0x2800,0xf};
  for(std::size_t i=0;i<list.size();++i) h.w(0x100+2*i,list[i]);
  std::vector<U8> out;
  auto pb=[&](int at,U16 v){h.w(0x300+(at-0xb80)*2,v);};
  pb(0xb83,0x0300); // parameter block write-back address
  pb(0xb84,2); // native sample rate
  pb(0xb86,3); // left/right
  pb(0xb87,1);
  pb(0xb89,0x3800);
  pb(0xb8b,0x4800);
  pb(0xba8,0x0600);
  pb(0xbb2,0x7000);
  pb(0xbb7,1);
  pb(0xbb8,0xa);
  pb(0xbba,0x0100);
  pb(0xbbc,0x7fff);
  pb(0xbbe,0x0100);
  pb(0xbcf,0x0800);
  for(int i=0x100;i<0x8000;++i) {
      U16 value=U16((i*431u)^(i>>2));
      h.samples[i*2]=value>>8; h.samples[i*2+1]=value;
  }
  // Synthetic ADPCM transition test, not captured game audio. Valid headers and short end positions.
  for(unsigned addr=0x100;addr<0x4000;addr+=8) {
      h.samples[addr]=0x04;
      for(unsigned j=1;j<8;++j) h.samples[addr+j]=static_cast<U8>((addr*17+j*29)^(addr>>3));
  }
  h.rec.aram_write(0,h.samples.data(),0x10000);
  for(int i=0;i<72;++i) {
    if(i%12==0) {
      unsigned mode=(i/12)%3;
      bool adpcm=((i/36)&1)!=0;
      pb(0xb84,mode); pb(0xb85,0);
      pb(0xb87,1); pb(0xb88,(i/72)&1); pb(0xbb7,(i/24)&1);
      pb(0xbb8,adpcm?0x0000:0x000a);
      pb(0xbb9,0); pb(0xbba,adpcm?0x0202:0x0100);
      pb(0xbbb,0); pb(0xbbc,adpcm?0x02df:0x01bf);
      pb(0xbbd,0); pb(0xbbe,adpcm?0x0202:0x0100);
      pb(0xbd3,(i/12)%4>1?1:0);
      pb(0xbd4,(i/12)%4==0?0x8000:((i/12)%4==1?0xc000:((i/12)%4==2?0:0x8000)));
      pb(0xbd5,0);
      for(int j=0;j<4;++j)pb(0xbd6+j,0);
      pb(0xbd0,adpcm?4:0); pb(0xbd1,0); pb(0xbd2,0);
      pb(0xbda,adpcm?4:0); pb(0xbdb,0); pb(0xbdc,0);
    }
    h.rec.mail_in(0xbabe0000 | (U32(list.size())*2)); ax->mail(0xbabe0000 | (U32(list.size())*2));
    h.rec.mail_in(0x100); ax->mail(0x100);
    if(!reference)finish_gamecube_ax(ax.get());
    assert(h.mails.back()==0xdcd10002);
    out.insert(out.end(),h.mem.begin()+0x1000,h.mem.begin()+0x1780); out.insert(out.end(),h.mem.begin()+0x300,h.mem.begin()+0x3c4);
    h.rec.mail_in(0); ax->mail(0);
    assert(h.mails.back()==0xdcd10001);
  }
  return out;
}
int main(){const auto a=run(false,false,false); assert(!a.empty()); std::puts("Synthetic recording generated.");}
