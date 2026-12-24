#include "gcrt/recomp.h"
extern "C" {
unsigned hle_TosQaHVQM(gc_ctx*,unsigned);
unsigned hle_TosQaMovieRepackProbe(gc_ctx*,unsigned);
void hle_TosRequestDisc(gc_ctx*,unsigned);
void hle_TosQaMovieTimer(gc_ctx*,unsigned);
void hle_TosQaMovieFreeWait(gc_ctx*,unsigned);
void hle_TosQaMovieAICallbackProbe(gc_ctx*,unsigned);
void hle_TosQaMovieAudioPopProbe(gc_ctx*,unsigned);
void hle_TosQaMovieAudioDecodeProbe(gc_ctx*,unsigned);
void hle_TosQaMovieReadProbe(gc_ctx*,unsigned);
void hle_TosQaMovieVideoPacketProbe(gc_ctx*,unsigned);
void wrap_TosMovieI(gc_ctx* c,gc_func original) {
    hle_TosQaHVQM(c,0x801567c8); original(c); // keep I-frame decoder scratch intact
}
void wrap_TosMovieP(gc_ctx* c,gc_func original) {
    if(hle_TosQaHVQM(c,0x80156c1c)!=0) original(c);
}
void wrap_TosMovieRepack(gc_ctx* c,gc_func original) {
    if(hle_TosQaMovieRepackProbe(c,0x800f063c)!=0) original(c);
}
#define OBSERVE(name,handler,pc) void wrap_##name(gc_ctx* c,gc_func original){handler(c,pc);original(c);}
OBSERVE(TosDiscRequest,hle_TosRequestDisc,0x80102238)
OBSERVE(TosMovieTimer,hle_TosQaMovieTimer,0x801570c8)
OBSERVE(TosMovieFreeWait,hle_TosQaMovieFreeWait,0x80158e80)
OBSERVE(TosMovieAICallback,hle_TosQaMovieAICallbackProbe,0x8007decc)
OBSERVE(TosMovieAudioPop,hle_TosQaMovieAudioPopProbe,0x80158820)
OBSERVE(TosMovieAudioDecode,hle_TosQaMovieAudioDecodeProbe,0x80179ef0)
OBSERVE(TosMovieRead,hle_TosQaMovieReadProbe,0x801597cc)
OBSERVE(TosMovieVideoPacket,hle_TosQaMovieVideoPacketProbe,0x80157554)
#undef OBSERVE
}
