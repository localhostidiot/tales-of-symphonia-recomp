
#include "gcrt/runtime.hpp"
#include <algorithm>
#include <cstdlib>
#include <cstdint>
namespace gcrt { unsigned tos_qa_movie_media(unsigned); }
namespace {
bool valid(unsigned a,unsigned n){return a>=0x80000000u&&a<0x81800000u&&n<=0x81800000u-a;}
unsigned r32(unsigned a){return gcrt::read32(a);}
bool enabled(){static const bool e=std::getenv("TOS_QA_MOVIE_PRODUCER_PROBE")!=nullptr;return e;}
struct MovieProducer {
 unsigned player=0, callbacks=0, empty_pops=0, pops=0, video_i=0,video_p=0,video_b=0,decode_packets=0,read_calls=0,read_short=0,read_pending=0,min_audio=~0u,max_audio=0;
 std::uint64_t start=0,requested_audio=0,decoded_audio=0,pad_bytes=0,requested_read=0,read_deficit=0;
};
MovieProducer stat;
unsigned player_for(gc_ctx*c){
 const auto sda=c->r[13];if(sda<31012||!valid(sda-31012,72))return 0;
 const auto p=r32(sda-31012);return gcrt::tos_qa_movie_media(p)&&valid(p,1120)&&r32(p+924)&&!r32(p+932)?p:0;
}
void observe(unsigned p){
 if(!stat.start||stat.player!=p){stat=MovieProducer{};stat.player=p;stat.start=gcrt::now_ns();}
}
void report(unsigned p){
 const auto now=gcrt::now_ns();if(now-stat.start<3000000000ull)return;
 const double sec=(now-stat.start)/1e9;
 gcrt::log("HVQM producer callbacks=%.2f/s requested_audio=%.1f frames/s decoded_audio=%.1f frames/s packets=%.2f/s pop=%u empty_pop=%u predicted_silence_frames=%llu ready_audio_min=%u max=%u video_I/P/B=%u/%u/%u DVD_calls=%u bytes=%llu short=%u deficit=%llu inflight=%u\n",
  stat.callbacks/sec,stat.requested_audio/sec,stat.decoded_audio/sec,stat.decode_packets/sec,stat.pops,stat.empty_pops,(unsigned long long)(stat.pad_bytes/4),stat.min_audio==~0u?0:stat.min_audio,stat.max_audio,stat.video_i,stat.video_p,stat.video_b,stat.read_calls,(unsigned long long)stat.requested_read,stat.read_short,(unsigned long long)stat.read_deficit,stat.read_pending);
 stat=MovieProducer{};stat.player=p;stat.start=now;
}
}
extern "C" void hle_TosQaMovieAICallbackProbe(gc_ctx*c,unsigned pc){
 if(!enabled()||pc!=0x8007deccu||r32(pc)!=0x9421fff0u)return;
 const auto p=player_for(c);if(!p)return;const auto sda=c->r[13],dma=r32(sda-30996u),aq=r32(p+104);
 if((dma!=640&&dma!=960)||!valid(aq,20))return;
 observe(p);++stat.callbacks;stat.requested_audio+=dma/4;
 const auto ready=r32(aq+16);stat.min_audio=std::min(stat.min_audio,ready);stat.max_audio=std::max(stat.max_audio,ready);
 report(p);
}
extern "C" void hle_TosQaMovieAudioPopProbe(gc_ctx*c,unsigned pc){
 if(!enabled()||pc!=0x80158820u||r32(pc)!=0x9421ffe0u||c->lr!=0x8007df2cu||r32(0x8007df28)!=0x480da8f9u)return;
 const auto p=player_for(c);if(!p||c->r[3]!=p)return;const auto sda=c->r[13],aq=r32(p+104);
 if(!valid(aq,20)||r32(sda-30984u)!=0)return;
 observe(p);++stat.pops;
 const auto ready=r32(aq+16);stat.min_audio=std::min(stat.min_audio,ready);stat.max_audio=std::max(stat.max_audio,ready);
 if(!ready){++stat.empty_pops;const auto end=c->r[30],cur=c->r[31],dma=r32(sda-30996u);
  if((dma==640||dma==960)&&end>=cur&&end-cur<=dma&&valid(cur,end-cur))stat.pad_bytes+=end-cur;
 }
}
extern "C" void hle_TosQaMovieAudioDecodeProbe(gc_ctx*c,unsigned pc){
 if(!enabled()||pc!=0x80179ef0u||r32(pc)!=0x9421fff0u||c->lr!=0x80157a8cu||r32(0x80157a88u)!=0x48022469u)return;
 const auto p=player_for(c);if(!p||!valid(c->r[3],36)||r32(p+108)!=c->r[3]||gcrt::read8(c->r[3])!=2||gcrt::read8(c->r[3]+2)!=0)return;
 const auto samples=c->r[5];if(!samples||samples>4096)return;
 observe(p);++stat.decode_packets;stat.decoded_audio+=samples;
}
extern "C" void hle_TosQaMovieReadProbe(gc_ctx*c,unsigned pc){
 if(!enabled()||pc!=0x801597ccu||r32(pc)!=0x9421ffd0u)return;
 if(!((c->lr==0x801577f4u&&r32(0x801577f0u)==0x48001fddu)||(c->lr==0x8015788cu&&r32(0x80157888u)==0x48001f45u)||(c->lr==0x80157bf0u&&r32(0x80157becu)==0x48001be1u)))return;
 const auto p=player_for(c),file=c->r[5],n=c->r[4];if(!p||r32(p)!=file||!valid(file,120)||!n||n>0x80000)return;
 const auto loaded=r32(file+96),consumed=r32(file+84);if(loaded<consumed)return;
 observe(p);++stat.read_calls;stat.requested_read+=n;
 const auto avail=loaded-consumed;
 if(avail<n){++stat.read_short;stat.read_deficit+=n-avail;if(r32(file+100)==0)++stat.read_pending;}
}
extern "C" void hle_TosQaMovieVideoPacketProbe(gc_ctx*c,unsigned pc){
 if(!enabled()||pc!=0x80157554u||r32(pc)!=0x9421ffe0u||c->lr!=0x80157960u||r32(0x8015795cu)!=0x4bfffbf9u)return;
 const auto p=player_for(c);if(!p||c->r[3]!=p)return;
 observe(p);const auto type=c->r[4]&0xffff;
 if(type==0x10)++stat.video_i;else if(type==0x20)++stat.video_p;else if(type==0x30)++stat.video_b;
}
