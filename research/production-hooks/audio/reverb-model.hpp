#include "gcrt/runtime.hpp"
#include <cmath>
#include <cstring>
#include <unordered_map>
namespace {
struct ReverbShadow {
    std::unordered_map<std::uint32_t,std::uint32_t> writes;
    bool valid=true;
    std::uint32_t read(std::uint32_t a) {
        if(a<0x80000000u||a>0x817ffffcu||(a&3u)){valid=false;return 0;}
        auto it=writes.find(a);
        return it==writes.end()?gcrt::read32(a):it->second;
    }
    void write(std::uint32_t a,std::uint32_t v) {
        if(a<0x80000000u||a>0x817ffffcu||(a&3u)){valid=false;return;}
        writes[a]=v;
    }
    float f(std::uint32_t a){return gc_u2f(read(a));}
    void wf(std::uint32_t a,float v){write(a,gc_f2u(v));}
};
float rev_mul(float a,float b){return float(double(a)*b);}
float rev_add(float a,float b){return float(double(a)+b);}
float rev_sub(float a,float b){return float(double(a)-b);}
float rev_fma(float a,float b,float c){return float(std::fma(double(a),double(b),double(c)));}
float rev_fnms(float a,float b,float c){return float(-std::fma(double(a),double(b),-double(c)));}
std::uint32_t rev_int(float v){if(std::isnan(v)||v<-2147483648.0f)return 0x80000000u;if(v>=2147483648.0f)return 0x7fffffffu;return std::uint32_t(std::int32_t(v));}
struct RevExit {
    unsigned r9,r10,r11,r12, cr1r,cr1n, cr5r,cr6r,cr56n;
    float f3,f4,f7,f8,f9,f12,f13,ps7,ps14,ps15,ps16,ps17,ps18,ps19,ps20;
    std::uint64_t f10;
};
template<bool FastInput=false,class Memory> void rev_model(Memory& s,std::uint32_t in,std::uint32_t rv, RevExit* out=nullptr){
    const float f6=s.f(0x8035e38c), k=s.f(0x8035e390), f2=s.f(rv+240),f11=s.f(rv+284);
    const auto magic=gc_u2d(std::uint64_t(s.read(0x8035e398))<<32 | s.read(0x8035e39c));
    const float f3=rev_mul(s.f(rv+280),k),f4=rev_sub(k,f3);
    for(unsigned ch=0;ch<3&&s.valid;++ch){
        auto comb=rv+120+40*ch, all=rv+40*ch;
        float g0=s.f(rv+244+8*ch),g1=s.f(rv+248+8*ch),lp=s.f(rv+268+4*ch);
        std::uint32_t pre=s.read(rv+292+4*ch), pp=s.read(rv+304+4*ch), n=s.read(rv+288), pend=pre+4*(n-1u);
        struct Line { std::uint32_t w,r,N,base;float delayed; };
        auto get=[&](std::uint32_t x){return Line{s.read(x),s.read(x+4),s.read(x+8),s.read(x+12),s.f(x+16)};};
        auto comb0=get(comb),comb1=get(comb+20),all0=get(all),all1=get(all+20);
        const float ps7=lp,ps15=comb0.delayed;
        auto step=[&](std::uint32_t& x,std::uint32_t len){x+=4;if(x==len)x=0;};
        auto line=[&](Line& l,float v){s.wf(l.base+l.w,v);step(l.w,l.N);float x=s.f(l.base+l.r);step(l.r,l.N);return x;};
        for(unsigned i=0;i<160&&s.valid;++i){
            const auto input_bits=s.read(in);
            float input;
            if constexpr(FastInput) input=float(static_cast<std::int32_t>(input_bits));
            else input=float(gc_u2d(0x4330000000000000ULL | (input_bits^0x80000000U))-magic);
            float pd=input;
            if(n){pd=s.f(pp);s.wf(pp,input);pp+=4;if(pp==pend)pp=pre;}
            float c0=rev_fma(g0,comb0.delayed,pd),c1=rev_fma(g1,comb1.delayed,pd);
            // Store both comb lines before either read (original instruction order).
            s.wf(comb0.base+comb0.w,c0);step(comb0.w,comb0.N);
            s.wf(comb1.base+comb1.w,c1);
            comb0.delayed=s.f(comb0.base+comb0.r);const auto cr1r=comb0.r+4;step(comb0.r,comb0.N);
            comb1.delayed=s.f(comb1.base+comb1.r);step(comb1.w,comb1.N);step(comb1.r,comb1.N);
            float y=rev_fma(f2,all0.delayed,rev_add(comb0.delayed,comb1.delayed));
            float v=rev_fnms(f2,y,all0.delayed);
            all0.delayed=line(all0,y);
            lp=rev_fma(f11,lp,rev_mul(v,f6));
            y=rev_fma(f2,all1.delayed,lp);
            v=rev_fnms(f2,y,all1.delayed);
            const auto cr5r=all1.w+4,cr6r=all1.r+4;
            all1.delayed=line(all1,y);
            const float f8=rev_mul(f4,input);
            float sample_out=rev_fma(f3,v,f8);
            s.write(in,rev_int(sample_out));in+=4;
            if(out&&ch==2&&i==159){
                *out={all1.r,all1.w,all0.r,all0.w, cr1r,comb0.N,cr5r,cr6r,all1.N,
                      f3,f4,lp,f8,y,input,pd,ps7,sample_out,ps15,comb1.delayed,all0.delayed,all1.delayed,g0,g1,0x4330000000000000ULL | (input_bits^0x80000000U)};
            }
        }
        auto put=[&](const Line& l,std::uint32_t x){s.write(x,l.w);s.write(x+4,l.r);s.wf(x+16,l.delayed);};
        put(comb0,comb);put(comb1,comb+20);put(all0,all);put(all1,all+20);
        s.wf(rv+268+4*ch,lp);s.write(rv+304+4*ch,pp);
    }
}
}
namespace {
struct ReverbDirect {
    bool valid=true;
    std::uint32_t read(std::uint32_t a){return gcrt::read32(a);}
    void write(std::uint32_t a,std::uint32_t v){gcrt::write32(a,v);}
    float f(std::uint32_t a){return gc_u2f(read(a));}
    void wf(std::uint32_t a,float v){write(a,gc_f2u(v));}
};
// Exact native RAM operations only after all addresses have been validated by rev_safe.
struct ReverbRam {
    bool valid=true;
    std::uint32_t read(std::uint32_t a){std::uint32_t v; std::memcpy(&v,gcrt::host(a),4);return __builtin_bswap32(v);}
    void write(std::uint32_t a,std::uint32_t v){GC_WATCH_STORE(a,4,v);v=__builtin_bswap32(v);std::memcpy(gcrt::host(a),&v,4);}
    float f(std::uint32_t a){return gc_u2f(read(a));}
    void wf(std::uint32_t a,float v){write(a,gc_f2u(v));}
};
bool rev_range(std::uint32_t a,std::uint32_t n) {
    return !(a&3u)&&a>=0x80000000u&&a<0x81800000u&&n<=0x81800000u-a;
}
bool rev_safe(std::uint32_t in,std::uint32_t rv){
    if(!rev_range(in,1920)||!rev_range(rv,316))return false;
    auto n=gcrt::read32(rv+288);
    if(n>65536u||n==1u)return false;
    for(unsigned ch=0;ch<3;++ch){
        if(n){
            auto pre=gcrt::read32(rv+292+4*ch),pp=gcrt::read32(rv+304+4*ch);
            if(!rev_range(pre,4*n)||pp<pre||pp>=pre+4*(n-1u)||(pp&3u))return false;
        }
        for(unsigned bank=0;bank<2;++bank)for(unsigned line=0;line<2;++line){
            auto a=rv+bank*120+ch*40+line*20;
            auto w=gcrt::read32(a),r=gcrt::read32(a+4),N=gcrt::read32(a+8),base=gcrt::read32(a+12);
            if(!N||(N&3u)||N>262144u||!rev_range(base,N)||w>=N||r>=N||((w|r)&3u))return false;
        }
    }
    return true;
}
}
