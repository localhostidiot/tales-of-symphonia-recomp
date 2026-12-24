#pragma once
#include <cstdint>
namespace gcrt::tos_port {
struct WorldCadence {
    bool initialized=false;
    std::uint64_t due=0,last=0;
    bool admit(std::uint64_t now,std::uint64_t gap,bool requested=false) {
        // Reset after pause/scene switch or backwards clock, never accumulate catch-up credit.
        if(!initialized||now<last||now-last>200000000ull||now>due+gap){initialized=true;due=now;}
        last=now;
        if(requested){due=now+gap;return true;}
        // Small phase slack absorbs native 29.97 frame jitter without exceeding 30 average.
        if(now+gap/8<due)return false;
        due+=gap;
        return true;
    }
};
}
