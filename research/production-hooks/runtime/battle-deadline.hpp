#pragma once
#include <cstdint>
namespace gcrt::tos_port {
struct BattleDeadline {
    static constexpr std::uint64_t field=16683333, reset_after=200000000;
    std::uint64_t due=0,last_frame=0;
    unsigned late=0, normal=0;
    bool pending=false;
    void frame(std::uint64_t now){
        if (!due || now<last_frame || now-last_frame>reset_after ||
            (now>due && now-due>reset_after)) due=now+field;
        else due+=field;
        last_frame=now;
        pending=true;
    }
    bool wait(std::uint64_t now,bool exact){
        if(!pending || !exact) return false;
        pending=false;
        if(now>=due){++late;return true;}
        ++normal;return false;
    }
};
}
