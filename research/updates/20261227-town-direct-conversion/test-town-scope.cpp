// Draw rate (runtime/src/gx_starlet.cpp): a frame with a draw pass draws or not as
// begin_draw_pass answered the game, any other frame by the GX thread's own rule.
#include "gcrt/gx.hpp"
#include "gcrt/gx_starlet.hpp"
#include "gcrt/io.hpp"
#include "gcrt/runtime.hpp"

#include <cstdint>
#include <cstdio>
#include <memory>
#include <vector>
namespace starlet::gx { extern thread_local bool tos_direct_town_memo_scope; }

namespace gcrt { int qa_world_draw_pass_at(std::uint64_t); int qa_town_draw_pass_at(std::uint64_t); void qa_town_draw_end(); void qa_town_reset(); }
namespace {
unsigned failures = 0;
struct ScopeRenderer : gcrt::GxRenderer {
    std::vector<bool> observed;
    void draw(const starlet::gx::State&,const starlet::gx::Draw&,starlet::gx::MemoryReader&) override {observed.push_back(starlet::gx::tos_direct_town_memo_scope);}
    void display_copy(const starlet::gx::DisplayCopy&,std::uint32_t) override {}
    void texture_copy(const starlet::gx::TextureCopy&,std::uint32_t) override {}
};
void check(bool ok, const char* what) {
    if (!ok) {
        std::printf("FAIL %s\n", what);
        ++failures;
    }
}

void byte(std::uint32_t value) { gcrt::write8(0xCC008000u, value); }
void bp(std::uint32_t value) {
    byte(0x61);
    for (int shift = 24; shift >= 0; shift -= 8) byte(value >> shift & 0xFF);
}
void display_copy() { bp(0x52004000u); }
void cp(std::uint8_t reg,std::uint32_t word){byte(0x08);byte(reg);for(int shift=24;shift>=0;shift-=8)byte(word>>shift&255);}
void triangle(){
    cp(0x50,1u<<9);cp(0x60,0);cp(0x70,1u|(4u<<1));
    byte(0x90);byte(0);byte(3);
    for(int v=0;v<3;++v)for(int k=0;k<3;++k)for(int shift=24;shift>=0;shift-=8)byte(0);
}
// Frames drawn since the last call. Pads the last 32-byte burst with NOPs.
unsigned drawn() {
    static std::uint64_t before = 0;
    for (int i = 0; i < 32; ++i) byte(0);
    gcrt::gx_drain();
    const std::uint64_t now = gcrt::gx_stats().drawn_frames, count = now - before;
    before = now;
    return static_cast<unsigned>(count);
}
} // namespace

int main() {
    if (!gcrt::memory_init()) return 1;
    gcrt::io_init();

    const std::unique_ptr<gcrt::GxBackend> every_frame(gcrt::starlet_backend(nullptr, {}));
    check(gcrt::begin_draw_pass() && gcrt::begin_draw_pass(), "without a rate every pass runs");

    // No gap to wait for: only "never two in a row" holds frames back.
    gcrt::StarletOptions options;
    options.draw_rate = 1000000000;
    ScopeRenderer scope_renderer;
    const std::unique_ptr<gcrt::GxBackend> backend(gcrt::starlet_backend(&scope_renderer, options));
    gcrt::gx_init(backend.get(), true);
    gcrt::write32(0xCC00300Cu, 0x00100000u);
    gcrt::write32(0xCC003010u, 0x00110000u - 32);
    gcrt::write32(0xCC003014u, 0x00100000u);
    const auto cp_pair = [](std::uint32_t lo, std::uint32_t value) {
        gcrt::write16(0xCC000000u + lo, value & 0xFFFF);
        gcrt::write16(0xCC000002u + lo, value >> 16);
    };
    cp_pair(0x20, 0x00100000u);
    cp_pair(0x24, 0x00110000u - 32);
    cp_pair(0x34, 0x00100000u);
    cp_pair(0x38, 0x00100000u);
    gcrt::write16(0xCC000002u, 0x11);   // GP read and link enabled

    // 640x480, unscaled and unfiltered.
    for (std::uint32_t value : {0x43000000u, 0x49000000u, 0x4A077E7Fu, 0x4D000028u, 0x4E000100u, 0x53595000u, 0x54000015u})
        bp(value);

    for (int i = 0; i < 7; ++i) display_copy();
    check(drawn() == 4, "frames without a pass draw every second one");

    // Whatever the GX thread would have done, also after a frame without a pass.
    unsigned passes = 0;
    for (int i = 0; i < 20; ++i) {
        const bool run = gcrt::begin_draw_pass();
        passes += run;
        display_copy();
        check(drawn() == run, "a frame with a pass draws as the game was told");
        if (i % 5 == 4) {
            display_copy();
            drawn();
        }
    }
    check(passes == 10, "every second pass runs");

    // The answers stay with their frames when the GX thread runs behind.
    passes = 0;
    for (int i = 0; i < 9; ++i) {
        passes += gcrt::begin_draw_pass();
        display_copy();
    }
    check(drawn() == passes, "queued frames keep their answers");

    // A requested pass waits for one to come, runs right after a drawn one, and runs once.
    while (!gcrt::begin_draw_pass()) display_copy();
    display_copy();
    drawn();
    gcrt::request_draw_pass();
    for (const bool run : {true, false, true, false}) {
        check(gcrt::begin_draw_pass() == run, "a requested pass runs, then every second one");
        display_copy();
        check(drawn() == run, "a requested frame draws");
    }
    gcrt::request_draw_pass();
    display_copy();
    display_copy();
    drawn();
    check(gcrt::begin_draw_pass(), "a request outlives frames without a pass");
    display_copy();
    check(drawn() == 1, "a frame requested earlier draws");

    // A gap that is not over holds back any other pass.
    options.draw_rate = 1;
    const std::unique_ptr<gcrt::GxBackend> slow(gcrt::starlet_backend(nullptr, options));
    check(!gcrt::begin_draw_pass() && !gcrt::begin_draw_pass(), "passes wait for the gap");
    gcrt::request_draw_pass();
    check(gcrt::begin_draw_pass() && !gcrt::begin_draw_pass(), "a requested pass does not wait for the gap");

    // World wrapper admits native 29.97-Hz frames one by one, FIFO-ordered even if GX lags.
    options.draw_rate=30;
    const std::unique_ptr<gcrt::GxBackend> world(gcrt::starlet_backend(nullptr,options));
    unsigned accepted=0;std::uint64_t t=1000000000ull;
    for(unsigned i=0;i<120;++i){int admit=gcrt::qa_world_draw_pass_at(t);check(admit==1,"29.97Hz world pass accepted");accepted+=admit==1;display_copy();t+=33366667ull;}
    check(accepted==120&&drawn()==120,"world actual GX display copies 120/120");
    // A rapid/non-native world sequence is still capped, not allowed every update.
    t+=300000000ull;accepted=0;
    for(unsigned i=0;i<120;++i){int admit=gcrt::qa_world_draw_pass_at(t);accepted+=admit==1;display_copy();t+=16683333ull;}
    check(accepted>=59&&accepted<=61,"60Hz input capped near30");
    check(drawn()==accepted,"capped world marker preserved actual draw count");
    // A valid next world frame draws; a subsequent unmarked frame retains original alternate behavior.
    t+=300000000ull;check(gcrt::qa_world_draw_pass_at(t)==1,"world resume accepted");display_copy();check(drawn()==1,"world resume drew");
    display_copy();check(drawn()==0,"ordinary next frame remains skipped");
    gcrt::write16(0xCC000002u,0);
    const auto ptr=gcrt::cpu_fifo().write;
    check(gcrt::qa_world_draw_pass_at(t+33366667ull)==-1,"unlinked GP refuses marker");
    check(gcrt::cpu_fifo().write==ptr,"unlinked GP pointer unchanged");
    gcrt::write16(0xCC000002u,0x11);

    // Town scope distinct marker: native 29.97 and slower 26.5 Hz both admit all.
    gcrt::qa_town_reset();t+=300000000ull;accepted=0;
    for(unsigned i=0;i<120;++i){int a=gcrt::qa_town_draw_pass_at(t);accepted+=a==1;display_copy();gcrt::qa_town_draw_end();t+=33366667ull;}
    check(accepted==120&&drawn()==120,"town native 29.97 120/120");
    t+=300000000ull;accepted=0;
    for(unsigned i=0;i<120;++i){int a=gcrt::qa_town_draw_pass_at(t);accepted+=a==1;display_copy();gcrt::qa_town_draw_end();t+=37735849ull;}
    check(accepted==120&&drawn()==120,"town heavy 26.5 native 120/120");
    t+=300000000ull;accepted=0;
    for(unsigned i=0;i<120;++i){int a=gcrt::qa_town_draw_pass_at(t);accepted+=a==1;display_copy();gcrt::qa_town_draw_end();t+=16683333ull;}
    check(accepted>=59&&accepted<=61&&drawn()==accepted,"town fast 60Hz capped at30");
    // End after one copy is a no-op; ordinary next copy remains original skip.
    t+=300000000ull;check(gcrt::qa_town_draw_pass_at(t)==1,"town resume draw");
    display_copy();gcrt::qa_town_draw_end();check(drawn()==1,"town last frame drawn");
    display_copy();check(drawn()==0,"unmarked next frame retains original alternate");
    // Start marker for a frame with no copy, then end: restore exactly the prior policy.
    bp(0x7f445001u);check(gcrt::qa_town_draw_pass_at(t+1)==0,"town rapid marker skips");
    gcrt::qa_town_draw_end();display_copy();check(drawn()==1,"unmatched town marker restores prior draw");
    // Generic pass supersedes pending town pass; end cannot undo it.
    t+=300000000ull;check(gcrt::qa_town_draw_pass_at(t)==1,"town marker accepted before generic");
    bp(0x7f445000u);gcrt::qa_town_draw_end();display_copy();
    check(drawn()==0,"generic world/normal skip supersedes pending town scope");
    // Town cannot consume queued normal draw requests; explicit request stays pending.
    gcrt::request_draw_pass();t+=300000000ull;
    check(gcrt::qa_town_draw_pass_at(t)==1,"town draw separate from requested generic pass");
    display_copy();gcrt::qa_town_draw_end();drawn();
    check(gcrt::begin_draw_pass(),"generic draw request preserved through town frame");
    display_copy();check(drawn()==1,"preserved request actual draw");
    gcrt::write16(0xCC000002u,0);const auto townptr=gcrt::cpu_fifo().write;
    check(gcrt::qa_town_draw_pass_at(t+33366667ull)==-1,"town unlinked guard");
    gcrt::qa_town_draw_end();check(gcrt::cpu_fifo().write==townptr,"town end unlinked leaves FIFO unchanged");
    gcrt::write16(0xCC000002u,0x11);
    // Actual decoder draw callbacks, not just rate counts. Test positive marker,
    // copy boundary, unmatched end, generic supersede and invalid marker.
    std::size_t seen_scope=scope_renderer.observed.size(); const auto got=[&](bool expect,const char* name){drawn();check(scope_renderer.observed.size()==seen_scope+1&&scope_renderer.observed.back()==expect,name);seen_scope=scope_renderer.observed.size();};
    bp(0x7f445001u);triangle();display_copy();got(false,"generic pass never scopes memo");
    t+=300000000ull;check(gcrt::qa_town_draw_pass_at(t)==1,"valid town draw marker");
    triangle();got(true,"valid ordered town draw scopes memo");
    display_copy();gcrt::qa_town_draw_end();drawn();bp(0x7f445001u);triangle();got(false,"copy/end clears scope");
    display_copy();drawn();
    bp(0x7f445001u);t+=300000000ull;check(gcrt::qa_town_draw_pass_at(t)==1,"unmatched town marker accepted");
    gcrt::qa_town_draw_end();triangle();got(false,"unmatched town end clears scope");display_copy();drawn();
    t+=300000000ull;check(gcrt::qa_town_draw_pass_at(t)==1,"town marker before generic supersede");
    bp(0x7f445001u);triangle();got(false,"generic supersede clears scope");
    display_copy();gcrt::qa_town_draw_end();drawn();
    t+=300000000ull;check(gcrt::qa_town_draw_pass_at(t)==1,"town marker before invalid");
    bp(0x7f123456u);triangle();got(false,"invalid private marker clears memo scope");display_copy();gcrt::qa_town_draw_end();drawn();
    t+=300000000ull;check(gcrt::qa_town_draw_pass_at(t)==1,"town marker before real next copy");
    triangle();got(true,"subsequent valid marker requalifies");
    display_copy();gcrt::qa_town_draw_end();drawn();
    bp(0x7f445001u);triangle();got(false,"battle/generic after town false");display_copy();drawn();
    t+=300000000ull;check(gcrt::qa_town_draw_pass_at(t)==1,"town accepted before rapid skip");
    triangle();got(true,"accepted town scope");display_copy();gcrt::qa_town_draw_end();drawn();
    check(gcrt::qa_town_draw_pass_at(t+1)==0,"rapid town marker skip");triangle();drawn();
    check(scope_renderer.observed.size()==seen_scope,"skipped town draw does not enter renderer");gcrt::qa_town_draw_end();drawn();
    bp(0x7f445001u);triangle();got(false,"generic after skipped town false");display_copy();drawn();
    check(!starlet::gx::tos_direct_town_memo_scope,"host thread scope restored outside callback");
    std::printf("town memo callback proof: %zu actual ordered draws, positive town only, copy/end/generic/invalid reset, TLS restored\n",scope_renderer.observed.size());
    std::printf("town marker proof: native30+26.5 all; 60 cap; one-copy/reset/unlinked/generic override exact\n");
    if (failures) return 1;
    std::printf("draw rate: ok\n");
    return 0;
}
