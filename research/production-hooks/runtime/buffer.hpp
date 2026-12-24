#pragma once
#include "formation.hpp"
#include <atomic>
#include <array>
#include <cstdio>
#include <cstdint>
namespace formation_observer {
enum Kind : unsigned { Start=1, Milestone=2, Unknown=3, Window=4 };
struct Record {
    Kind kind;
    std::uint64_t encounter,mono,begin;
    unsigned formation,arena,observed,game,combat;
    std::uint64_t ticks,draws,swaps;
    bool minimum;
};
// Single guest producer, any clean shutdown consumer. Published prefix is immutable;
// no allocation, logging, locks, memory reads or guest calls in push.
template<unsigned Capacity=2048> class Buffer {
    std::array<Record,Capacity> data{};
    unsigned next=0;
    std::atomic<unsigned> published{0},overflow{0};
    std::atomic<bool> frozen{false};
public:
    void push(Record r) {
        if(frozen.load(std::memory_order_relaxed))return;
        if(next==Capacity){overflow.fetch_add(1,std::memory_order_relaxed);return;}
        data[next]=r;
        published.store(++next,std::memory_order_release);
    }
    unsigned size()const{return published.load(std::memory_order_acquire);}
    unsigned dropped()const{return overflow.load(std::memory_order_relaxed);}
    const Record& at(unsigned i)const{return data[i];}
    void dump(FILE* f) {
        if(frozen.exchange(true,std::memory_order_acq_rel))return;
        const unsigned n=size();
        std::fprintf(f,"TOS formation buffered: records=%u dropped=%u capacity=%u\n",n,dropped(),Capacity);
        for(unsigned i=0;i<n;++i){
            const auto&r=data[i];
            if(r.kind==Start){
                const auto& roster=formation_roster[r.formation];
                std::fprintf(f,"TOS formation: encounter=%llu formation=%u arena=%u selected_monsters=[",(unsigned long long)r.encounter,r.formation,r.arena);
                for(unsigned j=0;j<roster[0];++j)std::fprintf(f,"%s%u",j?",":"",roster[j+1]);
                std::fprintf(f,"] observer_tick=%u game_tick=%u combat_tick=%u mono_ns=%llu\n",r.observed,r.game,r.combat,(unsigned long long)r.mono);
            }else if(r.kind==Milestone){
                std::fprintf(f,"TOS formation ticks: encounter=%llu formation=%u arena=%u observed=%u game_delta=%u combat_delta=%u mono_ns=%llu\n",
                 (unsigned long long)r.encounter,r.formation,r.arena,r.observed,r.game,r.combat,(unsigned long long)r.mono);
            }else if(r.kind==Unknown){
                std::fprintf(f,"TOS formation: encounter=%llu identity unavailable (guard), no roster inferred mono_ns=%llu\n",(unsigned long long)r.encounter,(unsigned long long)r.mono);
            }else if(r.kind==Window){
                std::fprintf(f,"TOS formation window: encounter=%llu start_ns=%llu end_ns=%llu ticks=%llu draws=%llu swaps=%llu minimum=%u\n",
                 (unsigned long long)r.encounter,(unsigned long long)r.begin,(unsigned long long)r.mono,
                 (unsigned long long)r.ticks,(unsigned long long)r.draws,(unsigned long long)r.swaps,unsigned(r.minimum));
            }
        }
        std::fprintf(f,"TOS formation buffered: dump complete\n");
        std::fflush(f);
    }
};
static_assert(std::atomic<unsigned>::is_always_lock_free);
static_assert(std::atomic<bool>::is_always_lock_free);
}
