#pragma once
#include <cstdint>
namespace gcrt::tos_port {
struct BattleWindow {
    struct Result {
        bool ready=false,minimum=false,full=false;
        double updates=0,draw_fps=0,swap_fps=0,speed=0,seconds=0;
        std::uint64_t ticks=0,draws=0,swaps=0;
    };
    bool active=false;
    std::uint64_t first=0,last=0,ticks=0,drawn_first=0,swap_first=0;
    unsigned windows=0,minimum_count=0,full_count=0;
    static constexpr double nominal=60000.0/1001.0;
    template<class Counter,class Swap> Result observe(std::uint64_t now, Counter drawn, Swap swapped) {
        if (!active || now<last || now-last>1500000000ull) {
            active=true;first=last=now;ticks=0;drawn_first=drawn();swap_first=swapped();
            return {};
        }
        ++ticks;last=now;
        if(now-first<3000000000ull)return {};
        const auto end=drawn(),swap_end=swapped();
        if(end<drawn_first||swap_end<swap_first) { first=now;ticks=0;drawn_first=end;swap_first=swap_end;return {}; }
        Result r;
        r.ready=true;r.ticks=ticks;r.draws=end-drawn_first;r.swaps=swap_end-swap_first;r.seconds=(now-first)/1e9;
        r.updates=r.ticks/r.seconds;r.draw_fps=r.draws/r.seconds;r.swap_fps=r.swaps/r.seconds;r.speed=r.updates/nominal*100.0;
        r.minimum=r.updates>=nominal*0.97 && r.draw_fps>=27.0 && r.swap_fps>=27.0;
        r.full=r.updates>=nominal && r.draw_fps>=30.0 && r.swap_fps>=30.0;
        ++windows;minimum_count+=r.minimum;full_count+=r.full;
        first=now;ticks=0;drawn_first=end;swap_first=swap_end;
        return r;
    }
};
}
