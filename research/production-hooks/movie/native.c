
#define NATIVE 1
#define HVQM4_FFMPEG 1
#include "h4m_audio_decode.c"
void *native_init(unsigned w,unsigned h,unsigned hs,unsigned vs) {
 HVQM4InitDecoder(); SeqObj *s=calloc(1,sizeof(*s)); if(!s)return NULL; VideoInfo vi={0};vi.hres=w;vi.vres=h;vi.h_samp=hs;vi.v_samp=vs;HVQM4InitSeqObj(s,&vi);
 VideoState *st=calloc(1,HVQM4BuffSize(s));if(!st){free(s);return NULL;}st->padding[0]=1;HVQM4SetBuffer(s,st);return s;
}
void native_free(void *s){SeqObj *v=s;if(v){free(v->state);free(v);}}
void native_decode(void *seq,unsigned typ,const void *frame,void *present,void *past,void *future){
 switch(typ){case 0x10:HVQM4DecodeIpic(seq,frame,present);break;case 0x20:HVQM4DecodePpic(seq,frame,present,past);break;case 0x30:HVQM4DecodeBpic(seq,frame,present,past,future);break;}
}
