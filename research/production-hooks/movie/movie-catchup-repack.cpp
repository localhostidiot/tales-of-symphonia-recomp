
#include "gcrt/runtime.hpp"
#include <cstdlib>
#include <cstdint>
#include <algorithm>
namespace gcrt { unsigned tos_qa_movie_media(unsigned); }
namespace {
bool cached_ram(unsigned a,unsigned n){return a>=0x80000000u&&a<0x81800000u&&n<=0x81800000u-a;}
std::uint64_t read64(unsigned a){return (std::uint64_t(gcrt::read32(a))<<32)|gcrt::read32(a+4);}
unsigned u32(unsigned a){return gcrt::read32(a);}
struct MovieProbe {unsigned player=0, calls=0, repacks=0, retrace=0, mode=0;std::uint64_t start=0,clock=0,due=0;};
MovieProbe probe;
unsigned spin_waits=0,spin_available=0,spin_guard_reject=0,spin_max_nodes=0;
struct ClockAnchor {unsigned player=0,file=0,video=0,audio=0,last_vi=0,credit=0,media=0;std::uint64_t expected=0;};
ClockAnchor anchor;
unsigned catch_calls=0,catch_ticks=0,catch_resets=0,catch_dupes=0;
void reset_clock(){anchor=ClockAnchor{};}
bool original_timer_site(gc_ctx*c,unsigned pc){
 if(pc!=0x801570c8u||gcrt::read32(pc)!=0x9421ffe0u||gcrt::read32(0x80104fa8u)!=0x806d8a1cu)return false;
 return (c->lr==0x8007d88cu&&gcrt::read32(0x8007d888u)==0x480d9841u)||(c->lr==0x8007db54u&&gcrt::read32(0x8007db50u)==0x480d9579u);
}

}

// Correct only missing actual guest retrace increments; caller still invokes every original timer callback.
extern "C" unsigned tos_qa_movie_catch_clock(gc_ctx*c,unsigned pc){
 const unsigned p=c->r[3],r13=c->r[13];
 const unsigned media=gcrt::tos_qa_movie_media(p);
 if(!media||!original_timer_site(c,pc)||!cached_ram(p,1120)||r13<30180u||!cached_ram(r13-30180u,4)||
    !u32(p+924)||u32(p+932)||!u32(p+928)||u32(p+964)!=0||u32(0x802ad440)!=16683u||u32(p+996)!=33366u){
  if(anchor.player)++catch_resets;reset_clock();return 0;
 }
 const unsigned file=u32(p),video=u32(p+100),audio=u32(p+104),vi=u32(r13-30180u);
 const std::uint64_t clk=read64(p+976);
 if(!file||!cached_ram(video,20)||!cached_ram(audio,20)||!clk){if(anchor.player)++catch_resets;reset_clock();return 0;}
 const unsigned delta=vi-anchor.last_vi;
 if(anchor.player!=p||anchor.file!=file||anchor.video!=video||anchor.audio!=audio||anchor.media!=media||clk!=anchor.expected||delta>3u){
  if(anchor.player)++catch_resets;
  anchor={p,file,video,audio,vi,0,media,clk+16683u};return 0;
 }
 anchor.last_vi=vi;
 unsigned extra=0;
 if(delta==0){++catch_dupes;if(anchor.credit!=~0u)++anchor.credit;}
 else if(delta>1){unsigned missed=delta-1;const unsigned consumed=std::min(anchor.credit,missed);anchor.credit-=consumed;extra=missed-consumed;}
 const auto corrected=clk+std::uint64_t(extra)*16683u;anchor.expected=corrected+16683u;
 if(extra){
  // Same low-then-high store ordering as the original PPC callback.
  gcrt::write32(p+980,std::uint32_t(corrected));gcrt::write32(p+976,std::uint32_t(corrected>>32));
  ++catch_calls;catch_ticks+=extra;
 }
 return extra;
}


extern "C" void hle_TosQaMovieTimer(gc_ctx*c,unsigned pc){
 static const bool enabled=std::getenv("TOS_QA_MOVIE_TIMER_PROBE")!=nullptr;
 static const bool catchup=std::getenv("TOS_QA_MOVIE_CATCHUP")!=nullptr;
 if(!enabled&&!catchup)return;
 if(enabled && original_timer_site(c,pc)){
  const unsigned p=c->r[3],r13=c->r[13];
  if(cached_ram(p,1120)&&r13>=30180u&&cached_ram(r13-30180u,4)&&u32(p+924)&&!u32(p+932)){
   auto now=gcrt::now_ns(),clk=read64(p+976),due=read64(p+984);const unsigned vi=u32(r13-30180u),mode=u32(p+964);
   if(probe.player!=p||!probe.start||clk<probe.clock||due<probe.due){probe={p,0,0,vi,mode,now,clk,due};gcrt::log("HVQM timer start player=%08x mode=%u field_us=%u duration_us=%u\n",p,mode,u32(0x802ad440),u32(p+996));}
   ++probe.calls;
   if(now-probe.start>=3000000000ull){
    const double sec=(now-probe.start)/1e9,clock_ms=(clk-probe.clock)/1000.0;
    gcrt::log("HVQM timer calls=%.2f/s repack=%.2f/s guest_VI=%.2f/s mode=%u clock=%.2f%% due=%.2f%% raw_clock=%llu raw_due=%llu misses=%u spin_waits=%u available=%u reject=%u nodes=%u catch_calls=%u catch_ticks=%u catch_reset=%u duplicates=%u\n",
     probe.calls/sec,probe.repacks/sec,(vi-probe.retrace)/sec,mode,clock_ms/(sec*10),(due-probe.due)/(sec*10000),(unsigned long long)clk,(unsigned long long)due,u32(p+1092),spin_waits,spin_available,spin_guard_reject,spin_max_nodes,catch_calls,catch_ticks,catch_resets,catch_dupes);
    probe={p,0,0,vi,mode,now,clk,due};spin_waits=spin_available=spin_guard_reject=spin_max_nodes=0;catch_calls=catch_ticks=catch_resets=catch_dupes=0;
   }
  }
 }
 if(catchup)tos_qa_movie_catch_clock(c,pc);
}
extern "C" unsigned tos_qa_native_repack(gc_ctx*,unsigned);
extern "C" unsigned hle_TosQaMovieRepackProbe(gc_ctx*c,unsigned pc){
 static const bool enabled=std::getenv("TOS_QA_MOVIE_TIMER_PROBE")!=nullptr;
 if(enabled&&pc==0x800f063cu&&gcrt::read32(pc)==0x9421ffd0u&&(c->lr==0x8007d8d4u||c->lr==0x8007db9cu)&&probe.start)++probe.repacks;
 return tos_qa_native_repack(c,pc);
}
// 0 uncertain, 1 a free buffer found, 2 no free buffer; pure read-only checks.
extern "C" unsigned tos_qa_movie_poll_status(gc_ctx*c,unsigned pc,unsigned* node_count){
 *node_count=0;
 if(pc!=0x80158e80u||c->lr!=0x80157924u||gcrt::read32(pc)!=0x9421fff0u||gcrt::read32(0x80157920u)!=0x48001561u||gcrt::read32(0x80157928u)!=0x4182ff88u)return 0;
 const auto p=c->r[25],q=c->r[3];if(!gcrt::tos_qa_movie_media(p)||!(gc_msr&0x8000u)||!cached_ram(p,1120)||!cached_ram(q,12)||u32(p+100)!=q||!u32(p+924)||u32(p+932)||!u32(p+928)||!read64(p+976))return 0;
 const auto head=u32(q);if(!head)return 2;
 auto cur=head;
 for(unsigned i=0;i<16;++i){
  if(!cached_ram(cur,24))return 0;++*node_count;
  if(!u32(cur+20))return 1;
  cur=u32(cur);
  if(cur==head)return 2;
 }
 return 0;
}
extern "C" void hle_TosQaMovieFreeWait(gc_ctx*c,unsigned pc){
 static const bool enabled=std::getenv("TOS_QA_MOVIE_SPIN")!=nullptr;if(!enabled)return;
 unsigned n=0;const auto result=tos_qa_movie_poll_status(c,pc,&n);spin_max_nodes=std::max(spin_max_nodes,n);
 if(result==1){++spin_available;return;}if(result==0){++spin_guard_reject;return;}
 ++spin_waits;
#ifdef MOVIE_SPIN_TEST
 extern void tos_qa_test_spin(gc_ctx*);
 tos_qa_test_spin(c);
#else
 gc_spin(c);
#endif
 // Entry hook ALWAYS runs original free-buffer lookup afterwards. No queue operation is bypassed.
}
