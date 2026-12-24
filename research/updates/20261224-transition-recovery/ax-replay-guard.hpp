#pragma once
#include <algorithm>
#include <array>
#include <cstdint>
#include <vector>
namespace gcrt::tos_port {
struct AxReplayGuard {
    std::array<std::int16_t,320> pcm{};
    std::uint64_t commit=0;
    std::uint32_t address=0;
    bool valid=false, muted=false;
    void reset() noexcept { valid=false; muted=false; }
    // A stale replay is the same 5 ms payload, DMA address, and submission
    // generation. Fresh submissions and changed data remain untouched.
    bool process(std::vector<std::int16_t>& samples,std::uint32_t addr,std::uint64_t generation,
                 unsigned rate,bool movie_refill,bool enabled,bool diag,bool prior_pending) noexcept {
        if ((!enabled&&!diag)||movie_refill||rate!=32000||samples.size()!=pcm.size()) {reset();return false;}
        const bool duplicate=valid&&commit==generation&&address==addr&&std::equal(samples.begin(),samples.end(),pcm.begin());
        if (duplicate&&(prior_pending||muted)&&std::any_of(samples.begin(),samples.end(),[](auto v){return v!=0;})) {
            if(enabled){std::fill(samples.begin(),samples.end(),0);muted=true;}
            return true;
        }
        std::copy(samples.begin(),samples.end(),pcm.begin());commit=generation;address=addr;valid=true;
        if(enabled&&muted){
            // Only fade the first millisecond of newly produced audio after a real gap.
            constexpr std::size_t n=32;
            for(std::size_t i=0;i<n;++i)for(unsigned ch=0;ch<2;++ch)
                samples[2*i+ch]=std::int16_t(std::int32_t(samples[2*i+ch])*std::int32_t(i+1)/std::int32_t(n));
            muted=false;
        }
        return false;
    }
};
}
