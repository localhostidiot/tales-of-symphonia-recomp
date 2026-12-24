#include "buffer.hpp"
#include "formation.hpp"
#include "histogram.hpp"
#include "battle-deadline.hpp"
#include "battle-window.hpp"
#include <cstdlib>
#include "gcbe/modules.hpp"

#include "a64_translate.hpp"
#include "gcbe/blob.h"
#include "gcbe/loader.h"
#include "gcrt/runtime.hpp"
#include "gcrt/sampler.hpp"

#include <algorithm>
#include <cerrno>
#include <chrono>
#include <cstdio>
#include <cstring>
#include <map>
#include <set>
#include <sys/stat.h>

namespace {
gcrt::tos_port::BattleDeadline tos_battle_deadline;
bool tos_battle_catchup_enabled(){
    static const bool enabled=std::getenv("TOS_QA_BATTLE_CATCHUP")!=nullptr;
    return enabled;
}
}
extern "C" void wrap_TosBattleFrameTiming(gc_ctx* c,gc_func original){
    if(tos_battle_catchup_enabled()) tos_battle_deadline.frame(gcrt::now_ns());
    original(c); // No actor, collision, render path, or state is changed here.
}
extern "C" void wrap_TosBattleWaitTiming(gc_ctx* c,gc_func original){
    if(tos_battle_catchup_enabled() && tos_battle_deadline.pending &&
       c->lr==0x8006fffcu && gcrt::read32(0x8006fff8u)==0x48093d15u &&
       gcrt::read32(0x80103d0cu)==0x7c0802a6u &&
       tos_battle_deadline.wait(gcrt::now_ns(),true)) return;
    original(c);
}

namespace gcrt {
std::uint64_t qa_battle_drawn_frames(); std::uint64_t qa_battle_swap_frames();
std::uint64_t sampler_battle_cpu_now();
void sampler_battle_tick(std::uint64_t);
void sampler_battle_window(std::uint64_t,std::uint64_t,std::uint64_t,std::uint64_t,std::uint64_t,
                           bool,bool,std::uint64_t,std::uint64_t);
}
namespace {
formation_observer::Buffer<> formation_buffer;
bool formation_buffer_enabled(){static const bool enabled=std::getenv("TOS_QA_BATTLE_FORMATION")!=nullptr;return enabled;}
}
extern "C" void tos_formation_dump(){if(formation_buffer_enabled())formation_buffer.dump(stdout);}
// Diagnostic only: observes the known, actual battle update function. No guest or renderer writes.
static void observe_tos_battle_tick() {
    static std::uint64_t first=0,last=0,ticks=0,total=0;
    static gcrt::tos_port::BattleWindow synchronized;
    static const bool sync_enabled = std::getenv("TOS_QA_SYNC_BATTLE") != nullptr;
    const auto now=gcrt::now_ns();
    static const bool profile_enabled=std::getenv("TOS_QA_PROFILE_BATTLE")!=nullptr;
    static std::uint64_t cpu_first_wall=0,cpu_first=0;
    if(profile_enabled)gcrt::sampler_battle_tick(now);
    static const bool formation_enabled=formation_buffer_enabled();
    static std::uint64_t encounter=0;
    if(formation_enabled){
        using namespace formation_observer;
        static unsigned calls=0, milestone=0;
        static bool announced=false;
        static std::uint64_t previous=0;
        static unsigned start_play=0,start_combat=0;
        if(!previous||now<previous||now-previous>1500000000ull){
            ++encounter;announced=false;calls=milestone=0;
        }
        previous=now;
        ++calls;
        if((!announced&&calls<=120)||(announced&&(calls==milestone+60||calls==milestone+180||calls==milestone+360))){
            Fact f{};
            if(read([](std::uint32_t addr){return gcrt::read32(addr);},f)){
                if(!announced){
                    formation_buffer.push({Start,encounter,now,0,f.formation,f.arena,calls,f.gameplay,f.combat,0,0,0,false});
                    milestone=calls; start_play=f.gameplay;start_combat=f.combat;announced=true;
                } else if(f.gameplay>=start_play&&f.combat>=start_combat){
                    formation_buffer.push({Milestone,encounter,now,0,f.formation,f.arena,calls-milestone,f.gameplay-start_play,f.combat-start_combat,0,0,0,false});
                }
            } else if(!announced&&calls==120){
                formation_buffer.push({Unknown,encounter,now,0,0,0,0,0,0,0,0,0,false});
            }
        }
    }

    if (sync_enabled) {
        const auto profile_begin=synchronized.first;
        auto result=synchronized.observe(now, [] { return gcrt::qa_battle_drawn_frames(); }, [] { return gcrt::qa_battle_swap_frames(); });
        if(profile_enabled && result.ready){
            const auto end_cpu=gcrt::sampler_battle_cpu_now();
            gcrt::sampler_battle_window(profile_begin,now,result.ticks,result.draws,result.swaps,result.minimum,result.full,
                cpu_first_wall==profile_begin?cpu_first:0,end_cpu);
            cpu_first_wall=synchronized.first;cpu_first=end_cpu;
        }else if(profile_enabled && cpu_first_wall!=synchronized.first){
            cpu_first_wall=synchronized.first;cpu_first=gcrt::sampler_battle_cpu_now();
        }
        if(formation_enabled && result.ready)
            formation_buffer.push({formation_observer::Window,encounter,now,profile_begin,0,0,0,0,0,result.ticks,result.draws,result.swaps,result.minimum});
        if(result.ready)
            gcrt::log("TOS synchronized battle: %.2f updates/s %.2f drawn-copy FPS %.2f unique-swap FPS %.2f%% speed (%llu ticks/%llu draws/%llu swaps %.3fs), minimum %s [%u/%u], nominal-full(+1 window tolerance) %s [%u/%u]\n",
              result.updates,result.draw_fps,result.swap_fps,result.speed,
              (unsigned long long)result.ticks,(unsigned long long)result.draws,(unsigned long long)result.swaps,result.seconds,
              result.minimum?"PASS":"FAIL",synchronized.minimum_count,synchronized.windows,
              result.full?"PASS":"FAIL",synchronized.full_count,synchronized.windows);
    }
    if (!first || now<last || now-last>1500000000ull) {
        first=last=now; ticks=0;
        gcrt::log("TOS passive battle: active update stream started\n");
        return;
    }
    ++ticks; ++total; last=now;
    if (now-first>=3000000000ull) {
        const double seconds=(now-first)/1.e9;
        gcrt::log("TOS passive battle: %.2f updates/s (%llu in %.3fs, counted total %llu, catch-up %u, normal waits %u)\n",
                  ticks/seconds, (unsigned long long)ticks, seconds, (unsigned long long)total, tos_battle_deadline.late,tos_battle_deadline.normal);
        tos_battle_deadline.late=tos_battle_deadline.normal=0;
        first=now; ticks=0;
    }
}
extern "C" void wrap_TosObserveBattleTick(gc_ctx* c,gc_func original) {
    observe_tos_battle_tick();
    original(c); // public configuration wrapper always retains the original guest update.
}

namespace gcrt { int qa_world_draw_pass(); }
extern "C" void wrap_TosWorldNativeDraw(gc_ctx* c,gc_func original) {
    static const bool enabled=std::getenv("TOS_QA_WORLD_NATIVE_30")!=nullptr;
    if(enabled && gcrt::read32(0x80c000f4u)==0x9421fc00u && gcrt::read32(0x80c000f8u)==0x7c0802a6u) {
        static std::uint64_t first=0,last=0,drawn_start=0,swap_start=0;
        static unsigned loops=0,draws=0,skips=0,fallback=0;
        const auto now=gcrt::now_ns();
        if(!first||now<last||now-last>2000000000ull){
            first=now;loops=draws=skips=fallback=0;
            drawn_start=gcrt::qa_battle_drawn_frames();swap_start=gcrt::qa_battle_swap_frames();
        }
        last=now;
        const int result=gcrt::qa_world_draw_pass();
        ++loops;if(result>0)++draws;else if(result==0)++skips;else ++fallback;
        if(now-first>=3000000000ull){
            const double seconds=(now-first)/1e9;
            const auto drawn_end=gcrt::qa_battle_drawn_frames(),swap_end=gcrt::qa_battle_swap_frames();
            gcrt::log("TOS world native draw: %.2f loops/s %.2f admitted/s %.2f drawn-copy FPS %.2f unique-swap FPS, %u skipped, %u unlinked/unsupported fallback\n",
                loops/seconds,draws/seconds,drawn_end>=drawn_start?(drawn_end-drawn_start)/seconds:0.0,
                swap_end>=swap_start?(swap_end-swap_start)/seconds:0.0,skips,fallback);
            drawn_start=drawn_end;swap_start=swap_end;
            first=now;loops=draws=skips=fallback=0;
        }
    }
    original(c);
}

// Independent always-original probe of the verified GXCopyDisp SDK routine.
// Observe only entry LR/r4, no guest memory stores or timing decisions.
extern "C" void wrap_TosCopyDispLR(gc_ctx* c,gc_func original){
    static const bool enabled=std::getenv("TOS_QA_COPYDISP_LR")!=nullptr;
    if(enabled) {
        constexpr std::uint32_t first=0x80113fa4u;
        constexpr std::array<std::uint32_t,12> words{0x5480063f,0x41820044,0x80e2ad48,0x38000001,0x38c00061,0x810701d8,0x3ca0cc01,0x500807fe,0x38000007,0x98c58000,0x50080f3c,0x91058000};
        bool signature=true;
        for(unsigned i=0;i<words.size();++i) if(gcrt::read32(first+4*i)!=words[i]){signature=false;break;}
        if(signature) {
            static tos_copy_lr::Histogram hist;
            const auto lr=c->lr;
            const bool caller=(lr>=0x80000004u && lr<0x81800000u && !(lr&3u));
            hist.observe(gcrt::now_ns(),lr,(c->r[4]&0xffu)!=0,caller,gcrt::qa_battle_drawn_frames(),gcrt::qa_battle_swap_frames(),
                [](const auto& b,std::uint64_t ns,std::uint64_t draws,std::uint64_t swaps){
                    const double seconds=ns/1.e9;
                    char line[1024]; std::size_t used=0;
                    for(const auto& row:b.rows)if(row.n){
                        const int n=std::snprintf(line+used,sizeof(line)-used," %08x:%u(clear=%u)",row.lr,row.n,row.clears);
                        if(n>0&&std::size_t(n)<sizeof(line)-used)used+=std::size_t(n);
                    }
                    gcrt::log("TOS CopyDisp LR: %.2f calls/s %.2f drawn-copy FPS %.2f unique-swap FPS (%u calls %.3fs, other=%u invalid=%u):%s\n",
                              b.total/seconds,draws/seconds,swaps/seconds,b.total,seconds,b.other,b.invalid,used?line:"");
                });
        } else {
            static bool warned=false;
            if(!warned){warned=true;gcrt::log("TOS CopyDisp LR: SDK fingerprint mismatch; observer inactive\n");}
        }
    }
    original(c);
}

// Observe the caller above the common frame helper, not the helper's shared GXCopyDisp LR.
// Always retain the translated original. This does not change cap, guest pacing, or rendering.
extern "C" void wrap_TosFrameAncestorLR(gc_ctx* c,gc_func original){
    static const bool enabled=std::getenv("TOS_QA_FRAME_ANCESTOR_LR")!=nullptr;
    if(enabled) {
        constexpr std::uint32_t first=0x8006ff90u;
        constexpr std::array<std::uint32_t,16> words{0x9421fff0,0x7c0802a6,0x38600001,0x38800003,0x90010014,0x38a00001,0x93e1000c,0x480a669d,0x38600001,0x480a663d,0x38600001,0x480a6661,0x806d8680,0x38800001,0x480a3fdd,0x480a3155};
        bool signature=true;
        for(unsigned i=0;i<words.size();++i)if(gcrt::read32(first+4*i)!=words[i]){signature=false;break;}
        signature=signature&&gcrt::read32(0x8006ffc8u)==0x480a3fddu&&gcrt::read32(0x8006ffccu)==0x480a3155u&&gcrt::read32(0x8006fff8u)==0x48093d15u;
        if(signature) {
            static tos_copy_lr::Histogram hist;
            const auto lr=c->lr;
            const bool caller=(lr>=0x80000004u&&lr<0x81800000u&&!(lr&3u));
            hist.observe(gcrt::now_ns(),lr,false,caller,gcrt::qa_battle_drawn_frames(),gcrt::qa_battle_swap_frames(),
                [](const auto& b,std::uint64_t ns,std::uint64_t draws,std::uint64_t swaps){
                    const double seconds=ns/1.e9;
                    char line[768];std::size_t used=0;
                    for(const auto& row:b.rows)if(row.n){
                        const int n=std::snprintf(line+used,sizeof(line)-used," %08x:%u",row.lr,row.n);
                        if(n>0&&std::size_t(n)<sizeof(line)-used)used+=std::size_t(n);
                    }
                    gcrt::log("TOS Frame ancestor LR: %.2f calls/s %.2f drawn-copy FPS %.2f unique-swap FPS (%u calls %.3fs, other=%u invalid=%u):%s\n",
                        b.total/seconds,draws/seconds,swaps/seconds,b.total,seconds,b.other,b.invalid,used?line:"");
                });
        } else {
            static bool warned=false;
            if(!warned){warned=true;gcrt::log("TOS Frame ancestor LR: fingerprint mismatch; observer inactive\n");}
        }
    }
    original(c);
}

namespace gcrt { int qa_town_draw_pass(); void qa_town_draw_end(); void qa_town_reset(); }
// Verified native field/town frame routine; every normal return crosses its one common GX copy.
// Caller guard prevents the shared frame helper, skit, boot or other 60Hz paths opting in.
extern "C" void wrap_TosTownNativeDraw(gc_ctx* c,gc_func original) {
    static const bool enabled=std::getenv("TOS_QA_TOWN_NATIVE_30")!=nullptr;
    if(!enabled){original(c);return;}
    constexpr std::uint32_t first=0x800269f4u;
    constexpr std::array<std::uint32_t,18> words{0x9421fdd0,0x7c0802a6,0x3c80802b,0x90010234,0xbf010210,0x3bc46520,0x3ffe0001,0x806d8048,0x480cf289,0x808d8584,0x38000001,0x806d84e0,0x908d8578,0x906d84e4,0x980d800b,0x980d800a,0x48049645,0x4801892d};
    bool match=c->lr==0x80028de4u && gcrt::read32(0x80028de0u)==0x4bffdc15u && gcrt::read32(0x80028de4u)==0x808d8768u && gcrt::read32(0x80026a34u)==0x48049645u && gcrt::read32(0x80027958u)==0x48048639u && gcrt::read32(0x8002795cu)==0x38000005u && gcrt::read32(0x80027de0u)==0x4e800020u;
    for(unsigned i=0;match&&i<words.size();++i)match=gcrt::read32(first+4*i)==words[i];
    if(!match){gcrt::qa_town_reset();original(c);return;}
    static std::uint64_t first_ns=0,last_ns=0,draw0=0,swap0=0;
    static unsigned loops=0,draws=0,skips=0,fallback=0;
    const auto now=gcrt::now_ns();
    if(!first_ns||now<last_ns||now-last_ns>200000000ull){
        first_ns=now;loops=draws=skips=fallback=0;
        draw0=gcrt::qa_battle_drawn_frames();swap0=gcrt::qa_battle_swap_frames();
    }
    last_ns=now;
    const int result=gcrt::qa_town_draw_pass();
    if(now-first_ns>=3000000000ull){
        const double sec=(now-first_ns)/1.e9;
        const auto drawn=gcrt::qa_battle_drawn_frames(),swapped=gcrt::qa_battle_swap_frames();
        gcrt::log("TOS town native draw: %.2f loops/s %.2f admitted/s %.2f drawn-copy FPS %.2f unique-swap FPS, %u skipped, %u unlinked/unsupported fallback\n",
            loops/sec,draws/sec,drawn>=draw0?(drawn-draw0)/sec:0.0,swapped>=swap0?(swapped-swap0)/sec:0.0,skips,fallback);
        first_ns=now;loops=draws=skips=fallback=0;draw0=drawn;swap0=swapped;
    }
    ++loops;if(result>0)++draws;else if(result==0)++skips;else ++fallback;
    original(c);
    // At most one copy consumes the marker; unmatched marker is restored on exit.
    if(result>=0)gcrt::qa_town_draw_end();
}

namespace gcbe {

namespace {

std::uint32_t be32(const std::uint8_t* p) { return std::uint32_t(p[0]) << 24 | p[1] << 16 | p[2] << 8 | p[3]; }

void put32(std::uint8_t* p, std::uint32_t v) {
    p[0] = std::uint8_t(v >> 24);
    p[1] = std::uint8_t(v >> 16);
    p[2] = std::uint8_t(v >> 8);
    p[3] = std::uint8_t(v);
}

bool read32(const GuestBytes& guest, std::uint32_t address, std::uint32_t& value) {
    const std::uint8_t* p = guest(address, 4);
    if (p) value = be32(p);
    return p != nullptr;
}

void fnv(std::uint64_t& h, std::uint32_t v) {
    for (int shift = 24; shift >= 0; shift -= 8) {
        h ^= (v >> shift) & 0xFF;
        h *= 1099511628211ull;
    }
}

// Relocation types (OSRel.h).
constexpr std::uint8_t kAddr24 = 2, kAddr16 = 3, kAddr16Ha = 6, kRel24 = 10;
constexpr std::uint8_t kNop = 201, kSection = 202, kEnd = 203;

// Sites of the relocations against other modules that the import table still lists.
void read_sites(const GuestBytes& guest, const std::uint8_t* h, const std::uint8_t* sections, std::uint32_t count,
                Module& module) {
    const std::uint32_t table = be32(h + 0x28), size = be32(h + 0x2C);
    const std::uint8_t* imports = size % 8 == 0 && size <= 8 * 4096 ? guest(table, size) : nullptr;
    if (!imports) return;
    for (std::uint32_t i = 0; i < size; i += 8) {
        const std::uint32_t other = be32(imports + i);
        if (other == 0 || other == module.id) continue;
        std::uint32_t base = 0, end = 0, pos = 0;
        bool exec = false;
        std::uint32_t at = be32(imports + i + 4);
        for (const std::uint8_t* r; (r = guest(at, 8)) && r[2] != kEnd; at += 8) {
            if (r[2] == kSection) {
                exec = false;
                pos = 0;
                if (r[3] < count) {
                    const std::uint32_t offset = be32(sections + 8 * r[3]);
                    exec = offset & 1;
                    base = offset & ~1u;
                    end = base + be32(sections + 8 * r[3] + 4);
                }
                continue;
            }
            pos += std::uint32_t(r[0]) << 8 | r[1];
            const std::uint32_t site = (base + pos) & ~3u;
            if (r[2] == kNop || !exec || site + 4 > end) continue;
            if (r[2] == kRel24 || r[2] == kAddr24) module.sites.push_back({site, true});
            else if (r[2] >= kAddr16 && r[2] <= kAddr16Ha) module.sites.push_back({site, false});
        }
    }
    merge_sites(module, {});
}

// An executable section's bytes with each site as site_word.
void code_bytes(const GuestBytes& guest, const Module& module, const ModuleSection& s, std::vector<std::uint8_t>& out) {
    const std::uint8_t* bytes = guest(s.address, s.size);
    out.assign(bytes, bytes + s.size);
    auto site = std::lower_bound(module.sites.begin(), module.sites.end(), s.address,
                                 [](const RelocSite& x, std::uint32_t a) { return x.address < a; });
    for (; site != module.sites.end() && site->address + 4 <= s.address + s.size; ++site)
        put32(&out[site->address - s.address], site_word(*site, be32(&out[site->address - s.address])));
}

} // namespace

std::uint32_t site_word(const RelocSite& site, std::uint32_t word) {
    return site.branch ? (word & 0xFC000001u) | 2u : word & 0xFFFF0000u;
}

void merge_sites(Module& module, const std::vector<RelocSite>& extra) {
    auto& s = module.sites;
    s.insert(s.end(), extra.begin(), extra.end());
    std::stable_sort(s.begin(), s.end(), [](const RelocSite& a, const RelocSite& b) { return a.address < b.address; });
    s.erase(std::unique(s.begin(), s.end(), [](const RelocSite& a, const RelocSite& b) { return a.address == b.address; }),
            s.end());
}

std::vector<std::uint32_t> module_list(const GuestBytes& guest) {
    std::vector<std::uint32_t> list;
    std::uint32_t m = 0;
    if (!read32(guest, kModuleList, m)) return list;
    while (m && list.size() < 4096 && guest(m, 0x20)) {
        list.push_back(m);
        read32(guest, m + 4, m);
    }
    return list;
}

bool read_linked_module(const GuestBytes& guest, std::uint32_t info, Module& module, std::string& error) {
    const std::uint8_t* h = guest(info, 0x40);
    if (!h) {
        error = "module header outside memory";
        return false;
    }
    module = Module{};
    module.info = info;
    module.id = be32(h);
    module.version = be32(h + 0x1C);
    const std::uint32_t count = be32(h + 0x0C), table = be32(h + 0x10);
    if (module.version < 1 || module.version > 3 || count > 256) {
        error = "not a linked module (version " + std::to_string(module.version) + ")";
        return false;
    }
    const std::uint8_t* sections = guest(table, count * 8);
    if (!sections) {
        error = "section table outside memory";
        return false;
    }
    const unsigned bss_section = h[0x33];
    for (std::uint32_t i = 0; i < count; ++i) {
        const std::uint32_t offset = be32(sections + 8 * i), size = be32(sections + 8 * i + 4);
        ModuleSection s;
        s.address = offset & ~1u;
        s.size = size;
        s.exec = offset & 1;
        s.bss = i == bss_section && !s.exec;
        if (!s.address || !s.size) continue;
        if (!guest(s.address, s.size) || (s.exec && (s.address & 3))) {
            error = "section " + std::to_string(i) + " outside memory";
            return false;
        }
        module.sections.push_back(s);
    }
    module.prolog = h[0x30] ? be32(h + 0x34) : 0;
    module.epilog = h[0x31] ? be32(h + 0x38) : 0;
    module.unresolved = h[0x32] ? be32(h + 0x3C) : 0;
    read_sites(guest, h, sections, count, module);
    return true;
}

bool module_dol(const GuestBytes& guest, const Module& module, std::vector<std::uint8_t>& dol, std::string& error) {
    dol.assign(0x100, 0);
    unsigned text = 0, data = 0;
    std::vector<std::uint8_t> code;
    for (const auto& s : module.sections) {
        if (s.bss) {
            put32(&dol[0xD8], s.address);
            put32(&dol[0xDC], s.size);
            continue;
        }
        if (s.exec ? text == 7 : data == 11) {
            error = "module " + std::to_string(module.id) + " has more sections than a DOL holds";
            return false;
        }
        const unsigned slot = s.exec ? text++ : 7 + data++;
        const std::uint8_t* bytes = guest(s.address, s.size);
        if (s.exec) {
            code_bytes(guest, module, s, code);
            bytes = code.data();
        }
        put32(&dol[slot * 4], static_cast<std::uint32_t>(dol.size()));
        put32(&dol[0x48 + slot * 4], s.address);
        put32(&dol[0x90 + slot * 4], s.size);
        dol.insert(dol.end(), bytes, bytes + s.size);
    }
    put32(&dol[0xE0], module.prolog);
    return true;
}

std::uint64_t module_code_key(const GuestBytes& guest, const Module& module) {
    std::uint64_t h = 1469598103934665603ull;
    fnv(h, module.id);
    fnv(h, module.prolog);
    fnv(h, module.epilog);
    fnv(h, module.unresolved);
    for (const auto& site : module.sites) fnv(h, site.address | site.branch);
    std::vector<std::uint8_t> code;
    for (const auto& s : module.sections) {
        fnv(h, s.address);
        fnv(h, s.size);
        fnv(h, s.exec | s.bss << 1);
        if (!s.exec) continue;
        code_bytes(guest, module, s, code);
        for (std::uint8_t b : code) {
            h ^= b;
            h *= 1099511628211ull;
        }
    }
    return h;
}

namespace {

struct Linked {
    std::uint64_t key = 0;
    std::vector<ModuleSection> code;
    // Every site seen: a link may drop the import table entries it has resolved.
    std::vector<RelocSite> sites;
};

std::string cache_dir;
std::map<std::uint32_t, Linked> linked;           // by OSModuleInfo address
std::map<std::uint64_t, gcbe_program*> mapped;    // by code key; never unmapped

const std::uint8_t* guest_ram(std::uint32_t address, std::uint32_t size) {
    const std::uint32_t offset = address - 0x80000000u;
    if (address < 0x80000000u || offset > gcrt::kRamSize || size > gcrt::kRamSize - offset) return nullptr;
    return gcrt::host(address);
}

gcbe_program* translate_module(const Module& module, std::uint64_t key) {
    const auto covers=[&module](std::uint32_t addr) {
        for(const auto& z:module.sections)
            if (z.exec && addr>=z.address && z.size>=8 && addr-z.address<=z.size-8) return true;
        return false;
    };
    auto signature=[&](std::uint32_t addr,std::uint32_t a,std::uint32_t b) {
        const auto* p=covers(addr)?guest_ram(addr,8):nullptr;
        return p && be32(p)==a && be32(p+4)==b;
    };
    const bool battle=module.id==1 &&
       signature(0x81203908,0x9421ffc0,0x7c0802a6) &&
       signature(0x81206270,0x9421ffe0,0x7c0802a6);
    const bool observe=battle && std::getenv("TOS_OBSERVE_BATTLE");
    const bool catchup=battle && tos_battle_catchup_enabled();
    const bool world=module.id==2 && std::getenv("TOS_QA_WORLD_NATIVE_30") &&
        signature(0x80c000f4,0x9421fc00,0x7c0802a6) &&
        signature(0x80c22970,0x9421ff70,0x7c0802a6) &&
        signature(0x80c04b80,0x9421fbd0,0x7c0802a6) &&
        signature(0x80c0da88,0x9421fdb0,0x7c0802a6) &&
        covers(0x80c0102c) && gcrt::read32(0x80c0102c)==0x4800ca5d;
    if(world) key^=0x544f53574f524c33ull;
    if(observe) key^=0x544f535041535332ull; // identical observer only cache key
    if(catchup) key^=0x544f534341544331ull;
    if (auto it = mapped.find(key); it != mapped.end()) return it->second;
    std::string error;
    std::vector<std::uint8_t> dol;
    if (!module_dol(guest_ram, module, dol, error)) gcrt::fatal("%s", error.c_str());
    std::uint8_t sha[20];
    sha1(dol.data(), dol.size(), sha);
    char name[64];
    std::snprintf(name, sizeof name, "/module-%u-%016llx.gcbe", module.id, static_cast<unsigned long long>(key));
    const std::string path = cache_dir + name;
    const std::uint32_t flags = GCBE_FLAG_DISCOVERED | (gcrt::virtual_time ? GCBE_FLAG_VIRTUAL_TIME : 0);
    if (!gcbe_cache_valid(path.c_str(), sha, flags)) {
        Request request;
        request.dol_bytes = std::move(dol);
        request.out = path;
        if (observe || catchup || world) {
            request.config=path+".passive.cfg";
            auto* cfg=std::fopen(request.config.c_str(),"w");
            if (!cfg) gcrt::fatal("cannot write isolated battle observer config");
            if (observe) std::fputs("wrap 81203908 TosObserveBattleTick\n",cfg);
            if (catchup) std::fputs("wrap 81206270 TosBattleFrameTiming\n",cfg);
            if (world) std::fputs("wrap 80c000f4 TosWorldNativeDraw\n",cfg);
            if(std::fclose(cfg)!=0) gcrt::fatal("cannot close isolated battle observer config");
        }
        request.options.virtual_time = gcrt::virtual_time;
        request.options.zero_mem = gcrt::memory_zero_based();
        for (const auto& site : module.sites) request.options.sites.push_back(site.address);
        // Reached only through sites once they are translated as such.
        for (std::uint32_t entry : {module.epilog, module.unresolved})
            if (entry) request.module_entries.push_back({entry, true});
        Stats stats;
        const auto start = std::chrono::steady_clock::now();
        if (!translate_files(request, stats, [](std::size_t, std::size_t) {}, error))
            gcrt::fatal("module %u at %08x: %s", module.id, module.info, error.c_str());
        const std::chrono::duration<double> took = std::chrono::steady_clock::now() - start;
        gcrt::log("gcbe: module %u at %08x: translated %zu functions in %.2f s\n", module.id, module.info, stats.functions,
                  took.count());
    }
    char message[256];
    gcbe_program* program = gcbe_load(path.c_str(), message, sizeof message);
    if (!program) gcrt::fatal("module %u at %08x: %s", module.id, module.info, message);
    if (observe) {
        const auto* f=gcbe_functions(program);
        const auto* end=f+gcbe_function_count(program);
        if (std::none_of(f,end,[](const auto& x){return x.start==0x81203908u;}))
            gcrt::fatal("verified Tales battle observer entry was not translated");
        gcrt::log("TOS passive battle: module 1 verified update entry %08x\n",0x81203908u);
    }
    if (catchup) {
        const auto* f=gcbe_functions(program);
        const auto* end=f+gcbe_function_count(program);
        if (std::none_of(f,end,[](const auto& x){return x.start==0x81206270u;}))
            gcrt::fatal("verified Tales battle deadline entry was not translated");
        gcrt::log("TOS battle catch-up: module 1 verified loop, original actor and collision path\n");
    }
    if(world){
        const auto* f=gcbe_functions(program);const auto* end=f+gcbe_function_count(program);
        if (std::none_of(f,end,[](const auto& x){return x.start==0x80c000f4u;}))
            gcrt::fatal("verified Tales world entry was not translated");
        gcrt::log("TOS world native draw: verified module 2 entry 80c000f4\n");
    }
    gcrt::sampler_add_functions(gcbe_functions(program), gcbe_function_count(program));
    mapped[key] = program;
    return program;
}

void unregister(const Linked& l) {
    for (const auto& s : l.code) gcrt::unregister_functions(s.address, s.address + s.size);
}

void sync() {
    const std::vector<std::uint32_t> list = module_list(guest_ram);
    const std::set<std::uint32_t> present(list.begin(), list.end());
    // Unlinked modules first: a module linked now may sit where one of them was.
    for (auto it = linked.begin(); it != linked.end();) {
        if (present.count(it->first)) {
            ++it;
            continue;
        }
        unregister(it->second);
        it = linked.erase(it);
    }
    for (std::uint32_t info : list) {
        Module module;
        std::string error;
        if (!read_linked_module(guest_ram, info, module, error)) gcrt::fatal("module at %08x: %s", info, error.c_str());
        auto it = linked.find(info);
        if (it != linked.end()) merge_sites(module, it->second.sites);
        const std::uint64_t key = module_code_key(guest_ram, module);
        if (it != linked.end() && it->second.key == key) continue;
        if (it != linked.end()) unregister(it->second);
        gcbe_program* program = translate_module(module, key);
        gcrt::register_functions(gcbe_functions(program), gcbe_function_count(program));
        Linked& l = linked[info];
        l.key = key;
        l.sites = module.sites;
        l.code.clear();
        for (const auto& s : module.sections)
            if (s.exec) l.code.push_back(s);
    }
}

} // namespace

void enable_module_translation(const std::string& dir) {
    if (mkdir(dir.c_str(), 0755) != 0 && errno != EEXIST) gcrt::fatal("cannot create %s: %s", dir.c_str(), std::strerror(errno));
    cache_dir = dir;
    gcrt::set_module_sync(sync);
}

} // namespace gcbe
