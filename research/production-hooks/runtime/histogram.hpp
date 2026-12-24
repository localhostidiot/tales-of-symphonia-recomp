#pragma once
#include <array>
#include <cstdint>
namespace tos_copy_lr {
struct Row { std::uint32_t lr=0; std::uint32_t n=0,clears=0; };
struct Histogram {
    std::array<Row,24> rows{};
    std::uint64_t start=0,last=0,draw0=0,swap0=0;
    std::uint32_t total=0,other=0,invalid=0;
    bool initialized=false;
    template<typename Report>
    void observe(std::uint64_t now,std::uint32_t lr,bool clear,bool valid,std::uint64_t draws,std::uint64_t swaps,Report report) {
        if(!initialized||now<last||now-last>2000000000ull) {
            *this=Histogram{}; initialized=true; start=now; draw0=draws; swap0=swaps;
        }
        last=now;
        // Boundary observation belongs to next window. No first-sample skew.
        if(now-start>=3000000000ull) {
            report(*this,now-start,draws>=draw0?draws-draw0:0,swaps>=swap0?swaps-swap0:0);
            rows={};total=other=invalid=0; start=now;draw0=draws;swap0=swaps;
        }
        ++total;
        if(!valid){++invalid;return;}
        for(auto& row:rows) {
            if(row.n==0 || row.lr==lr) {row.lr=lr;++row.n;row.clears+=clear;return;}
        }
        ++other;
    }
};
}
