// Disc interface: command buffer, DMA into main memory and the transfer interrupt.
#include "gcrt/devices.hpp"
#include "gcrt/gx.hpp"
#include "gcrt/runtime.hpp"
#include "gcrt/sampler.hpp"
#include "starlet/disc/image.hpp"

#include <algorithm>
#include <atomic>
#include <array>
#include <unistd.h>
#include <cstdlib>
#include <cstring>
#include <vector>

namespace gcrt {
namespace {

std::unique_ptr<starlet::disc::DiscImage> disc;
std::unique_ptr<starlet::disc::GameVolume> volume;   // Wii only
std::unique_ptr<starlet::disc::DiscImage> qa_alt_disc;
std::string qa_lid_trigger;
bool tos_auto_disc = false;
bool tos_movie_disc = false;
unsigned movie_mask=0,qa_alt_movie_mask=0,movie_epoch=1;
std::atomic<std::uint64_t> tos_movie_until{0};
struct MovieRange { std::uint64_t begin, size; const char* name; };
constexpr MovieRange movies[2][6] = {
    {{3047424,64464081,"as1"},{67534848,110305605,"op"},{177864704,23593525,"s01"},{201490432,8601361,"s03"},{210108416,8479315,"s07"},{218595328,16052914,"s08"}},
    {{3047424,28191454,"as2"},{31260672,141353314,"as3"},{172621824,69230062,"op"},{241860608,16157105,"s09"},{258048000,15223242,"s10"},{0,0,nullptr}}
};

#include "packet-map.hpp"
unsigned verified_movies(starlet::disc::DiscImage& img,unsigned idx){
 if(idx>1)return 0; unsigned mask=0;
 try{starlet::disc::GameVolume v(img);auto dol=v.main_dol();std::uint64_t h=0xcbf29ce484222325ull;for(auto x:dol){h^=x;h*=0x100000001b3ull;}if(h!=0x74d7fe2084a67ddeull)return 0;}catch(const starlet::disc::DiscError&){return 0;}
 for(unsigned i=0;i<6;i++){const auto&m=movies[idx][i];if(!m.size)continue;
  std::uint8_t h[68]; try{img.read(m.begin,h,sizeof(h));if(!std::memcmp(h,movie_headers[idx][i],sizeof(h)))mask|=1u<<i;}catch(const starlet::disc::DiscError&){}
 }return mask;
}
struct MovieReadCoverage {
 std::vector<std::pair<std::uint32_t,std::uint32_t>> intervals;
 std::uint64_t unique=0;
 std::uint32_t prefix() const { return !intervals.empty() && intervals.front().first==0 ? intervals.front().second:0; }
 void add(std::uint32_t lo,std::uint32_t hi) {
  if(lo>=hi)return;
  auto it=std::lower_bound(intervals.begin(),intervals.end(),lo,[](const auto&i,std::uint32_t k){return i.second<k;});
  auto start=it;
  while(it!=intervals.end()&&it->first<=hi){lo=std::min(lo,it->first);hi=std::max(hi,it->second);unique-=it->second-it->first;++it;}
  auto where=intervals.erase(start,it);intervals.insert(where,{lo,hi});unique+=hi-lo;
 }
};
struct MovieReadProgress {
 const MovieRange* movie=nullptr; unsigned disc=0,ordinal=0,session=0,reads=0,wraps=0;
 std::uint64_t start=0,last_log=0,total=0;std::uint32_t last_lo=0,last_hi=0;MovieReadCoverage coverage;
};
MovieReadProgress movie_progress;
void report_movie_progress(const char* reason,std::uint64_t now){
 auto&p=movie_progress;if(!p.movie)return;auto prefix=p.coverage.prefix();unsigned frames=0,audio=0,count=0,us=0;
 {const auto&m=exact_packets[p.disc][p.ordinal];frames=unsigned(std::upper_bound(m.video,m.video+m.count,prefix)-m.video);audio=unsigned(std::upper_bound(m.audio,m.audio+m.count,prefix)-m.audio);count=m.count;us=m.us;}
 log("HVQM DMA %s: disc=%u movie=%s session=%u wall_ms=%llu read_count=%u last=%x..%x prefix=%u/%llu unique=%llu repeat_bytes=%llu wraps=%u source_video_packets=%u/%u source_audio_packets=%u source_ms=%llu\n",reason,p.disc+1,p.movie->name,p.session,(unsigned long long)((now-p.start)/1000000),p.reads,p.last_lo,p.last_hi,prefix,(unsigned long long)p.movie->size,(unsigned long long)p.coverage.unique,(unsigned long long)(p.total-p.coverage.unique),p.wraps,frames,count,audio,(unsigned long long)(std::uint64_t(frames)*us/1000));p.last_log=now;
}
void movie_dma_progress(std::uint64_t offset,unsigned size,unsigned disc_idx){
 static const bool enabled=std::getenv("TOS_QA_MOVIE_PROGRESS")!=nullptr;
 if(!enabled||!tos_movie_disc||disc_idx>1||!size)return;const auto now=now_ns();
 for(unsigned i=0;i<6;++i){const auto&m=movies[disc_idx][i];if(!(movie_mask&(1u<<i))||!m.size||offset>=m.begin+m.size||offset+size<=m.begin)continue;
  const auto lo=std::uint32_t(std::max(offset,m.begin)-m.begin),hi=std::uint32_t(std::min(offset+size,m.begin+m.size)-m.begin);auto&p=movie_progress;
  const bool restart=p.movie==&m&&lo==0&&p.coverage.prefix()>m.size/10&&p.last_lo>m.size/20;
  if(p.movie!=&m||restart){report_movie_progress(restart?"possible_wrap_previous":"leave",now);const unsigned next=p.session+1;p=MovieReadProgress{};p.movie=&m;p.disc=disc_idx;p.ordinal=i;p.session=next;p.start=now;}
  const auto before=p.coverage.prefix();if(p.reads&&lo+0x20000u<p.last_lo)++p.wraps;p.coverage.add(lo,hi);p.total+=hi-lo;++p.reads;p.last_lo=lo;p.last_hi=hi;
  bool final_packet=false;{const auto&a=exact_packets[disc_idx][i];final_packet=before<a.video[a.count-1]&&p.coverage.prefix()>=a.video[a.count-1];}
  if(p.reads==1||final_packet||now-p.last_log>=5000000000ull)report_movie_progress(final_packet?"last_video_loaded":p.reads==1?"start":"progress",now);return;
 }
}

void tos_movie_read(std::uint64_t offset, unsigned size, unsigned idx) {
    static const bool enabled = std::getenv("TOS_VIDEO_EXACT") != nullptr;
    if (!enabled || !tos_movie_disc || idx>1 || !size) return;
    for (const auto& movie:movies[idx]) {
        if (!movie.size || offset < movie.begin || offset >= movie.begin+movie.size) continue;
        const auto now=now_ns();
        const auto prior=tos_movie_until.exchange(now+2000000000ull,std::memory_order_relaxed);
        if (prior<now) log("TOS movie cadence: %s disc %u at offset %llx\n", movie.name,idx+1,(unsigned long long)offset);
        return;
    }
}

std::uint8_t qa_inserted_index = 0;
std::uint8_t qa_alt_index = 0;

struct DiscInterface final : Device {
    std::uint32_t sr = 0, cvr = 0, cmd[3] = {}, mar = 0, length = 0, cr = 0, imm = 0, cfg = 0;
    std::uint32_t stream_offset = 0, stream_length = 0;
    bool streaming = false;
    std::uint32_t qa_drive_error = 0;
    bool qa_lid_test = false;
    bool qa_first_id = false;
    bool tos_swap_queued = false;
    bool tos_wait_motor_stop = false;

    void qa_poll_lid() {
        // Only enabled in isolated QA. Wait for an explicit operator signal and
        // let an in-flight command complete against the old disc first.
        if ((cr & 1) || (!qa_lid_trigger.empty() && access(qa_lid_trigger.c_str(), F_OK) != 0)) {
            schedule_in(100000000, [this] { qa_poll_lid(); });
            return;
        }
        cvr |= 5;
        const unsigned saved_movie_mask=movie_mask;movie_mask=0;++movie_epoch;tos_movie_until.store(0,std::memory_order_relaxed);movie_progress=MovieReadProgress{};
        streaming = false;
        qa_lid_test = true;
        interrupts_changed();
        log("DI QA: cover opened for disc %u\n", unsigned(qa_inserted_index + 1));
        schedule_in(1000000000, [this,saved_movie_mask] {
            movie_mask=saved_movie_mask;
            if (qa_alt_disc) {
                disc = std::move(qa_alt_disc);
                qa_inserted_index = qa_alt_index;movie_mask=qa_alt_movie_mask;
            }
            head = 0;
            cvr = (cvr & ~1u) | 4u;
            qa_drive_error = 0;
            qa_first_id = true;
            interrupts_changed();
            log("DI QA: cover closed with disc %u\n", unsigned(qa_inserted_index + 1));
        });
    }
    bool requested_alt_disc(std::uint32_t addr) const {
        if (!tos_auto_disc || tos_swap_queued || !qa_alt_disc ||
            (addr >> 30) < 2 || !phys_ok(addr, 8))
            return false;
        const auto* id = phys(addr);
        return std::memcmp(id, "GQSEAF", 6) == 0 && id[6] == qa_alt_index && id[7] == 0;
    }
    void queue_auto_swap() {
        tos_swap_queued = true;
        log("DI: Tales requested disc %u; scheduling virtual cover cycle\n", unsigned(qa_alt_index + 1));
        schedule_in(700000000, [this] { qa_poll_lid(); });
    }
    bool fast = std::getenv("GCRT_FAST_DISC") != nullptr;
    // Optional portable-title tuning: retain asynchronous drive timing and a
    // normal transfer floor, rather than completing every read almost instantly.
    const unsigned disc_rate = [] {
        const char* v = std::getenv("GCRT_TOS_DISC_RATE");
        return v && v[0] >= '2' && v[0] <= '4' && v[1] == '\0'
            ? static_cast<unsigned>(v[0] - '0') : 1U;
    }();

    const char* name() const override { return "DI"; }
    std::uint32_t read32(std::uint32_t o) override {
        switch (o) {
        case 0x00: return sr;
        case 0x04: return cvr;
        case 0x08: return cmd[0];
        case 0x0C: return cmd[1];
        case 0x10: return cmd[2];
        case 0x14: return mar;
        case 0x18: return length;
        case 0x1C: return cr;
        case 0x20: return imm;
        case 0x24: return cfg;
        default: return 0;
        }
    }
    std::uint32_t read16(std::uint32_t o) override {
        std::uint32_t w = read32(o & ~3u);
        return (o & 2) ? (w & 0xFFFF) : (w >> 16);
    }
    void write32(std::uint32_t o, std::uint32_t v) override {
        switch (o) {
        case 0x00:
            sr = (sr & ~0x2Au) | (v & 0x2Au);         // masks
            sr &= ~(v & 0x54u);                       // write one to clear interrupts
            if (v & 1) {                              // break
                sr |= 0x40;
            }
            interrupts_changed();
            break;
        case 0x04:
            cvr = (cvr & ~0x2u) | (v & 0x2u);
            cvr &= ~(v & 0x4u);
            interrupts_changed();
            break;
        case 0x08: cmd[0] = v; break;
        case 0x0C: cmd[1] = v; break;
        case 0x10: cmd[2] = v; break;
        case 0x14: mar = v & 0x03FFFFE0u; break;
        case 0x18: length = v & ~0x1Fu; break;
        case 0x1C:
            cr = v & 7;
            if (v & 1) execute();
            break;
        case 0x20: imm = v; break;
        default: break;
        }
    }
    std::uint32_t irq() override {
        bool tc = (sr & 0x10) && (sr & 0x08), de = (sr & 0x04) && (sr & 0x02), brk = (sr & 0x40) && (sr & 0x20);
        bool cover = (cvr & 0x4) && (cvr & 0x2);
        return (tc || de || brk || cover) ? PI_DI : 0;
    }

    void dma_disc(std::uint64_t offset) {
        gx_flush();   // the GP has consumed earlier commands before memory changes under them
        if (!phys_ok(mar, length)) fatal("DI DMA outside RAM: %08x+%x", mar, length);
        if (mar < 0x3100) log("DI DMA into low memory: %08x+%x from disc %llx\n", mar, length, (unsigned long long)offset);
        if (mar < 0x3100) {
            log_guest_stack("DI DMA into low memory");
            if (const char* d = std::getenv("GCRT_HEAP_DUMP")) {   // SDA offset of the current-heap pointer
                std::uint32_t heap = read32(current_context()->r[13] + static_cast<std::uint32_t>(std::atoi(d)));
                log("current heap %08x:\n", heap);
                for (int i = 0; i < 0x80; i += 16)
                    log("  +%02x: %08x %08x %08x %08x\n", i, read32(heap + i), read32(heap + i + 4), read32(heap + i + 8),
                        read32(heap + i + 12));
            }
        }
        watch_dma("DI read", mar, length);
        gx_before_dma(mar, length, true);
        ram_will_write(mar, length);
        // The kernel cannot write a page another thread write-protected after ram_will_write
        // (pread fails with EFAULT), so the read lands in host memory and is copied.
        bounce.resize(length);
        if (!disc_read(offset, bounce.data(), length)) fatal("disc read %llx+%x failed", (unsigned long long)offset, length);
        std::memcpy(phys(mar), bounce.data(), length);
        movie_dma_progress(offset,length,qa_inserted_index);
    }
    std::vector<std::uint8_t> bounce;

    // Drive timing: games pace loading by it and some reuse buffers on that assumption.
    // A seek when the read does not continue the previous one, then about 3 MB/s.
    std::uint64_t head = 0;
    std::uint64_t read_time(std::uint64_t offset, std::uint32_t size) {
        std::uint64_t ns = 0;
        if (offset != head) {
            std::uint64_t distance = offset > head ? offset - head : head - offset;
            ns += distance > 0x4000000 ? 120000000 : 60000000;
        }
        ns += std::uint64_t(size) * 1000000000ull / 3000000ull;
        head = offset + size;
        return std::max<std::uint64_t>(ns, 50000);
    }

    void execute() {
        std::uint32_t command = cmd[0] >> 24;
        bool error = false;
        std::uint64_t delay = 50000;
        switch (command) {
        case 0xA8: {
            if (qa_lid_test && (cvr & 1u)) {
                qa_drive_error = 0x01023a00u;
                error = true;
                break;
            }
            const bool read_id = (cmd[0] & 0xffu) == 0x40u;
            if (qa_first_id && read_id) {
                qa_first_id = false;
                log("DI QA: guest read the ID of disc %u\n", unsigned(qa_inserted_index + 1));
            }
            const std::uint64_t offset = read_id ? 0 : std::uint64_t(cmd[1]) << 2;
            if (!read_id) tos_movie_read(offset,length,qa_inserted_index);
            if (verbosity > 2) log("DI read %08llx+%x -> %08x\n", (unsigned long long)offset, cmd[2], mar);
            delay = fast ? 50000 : std::max<std::uint64_t>(50000, read_time(offset, length) / disc_rate);
            // The data lands when the transfer completes.
            schedule_in(delay, [this, offset] { dma_disc(offset); });
            break;
        }
        case 0xAB:   // seek
            break;
        case 0x12: { // inquiry: revision, device code, release date
            std::uint8_t info[32] = {0x00, 0x02, 0x00, 0x00, 0x20, 0x02, 0x04, 0x02, 0x61};
            if (phys_ok(mar, 32)) std::memcpy(phys(mar), info, std::min<std::uint32_t>(length, 32));
            break;
        }
        case 0xE0:
            imm = qa_lid_test && (cvr & 1u) ? 0x01023a00u : qa_drive_error;
            qa_drive_error = 0;
            break;
        case 0xE1:                       // audio stream play/stop
            streaming = !(cmd[0] & 0x00010000);
            stream_offset = cmd[1] << 2;
            stream_length = cmd[2];
            break;
        case 0xE2: imm = 0; break;        // audio status: idle
        case 0xE3:                       // stop motor
            if (tos_wait_motor_stop) {
                tos_wait_motor_stop = false;
                queue_auto_swap();
            }
            break;
        case 0xE4: break;                 // audio buffer configuration
        default:
            log("DI: unknown command %08x %08x %08x\n", cmd[0], cmd[1], cmd[2]);
            error = true;
            break;
        }
        schedule_in(delay, [this, error] {
            length = 0;
            cr &= ~1u;
            sr |= error ? 0x04 : 0x10;
            interrupts_changed();
        });
    }
};

DiscInterface di;

} // namespace

unsigned tos_qa_movie_media(unsigned player){
 if(!tos_movie_disc||qa_inserted_index>1||!movie_mask||player<0x80000000u||player>0x81800000u-1120)return 0;
 const unsigned f=read32(player);if(f<0x80000000u||f>0x81800000u-120)return 0;
 const unsigned offset=read32(f+48),size=read32(f+52);
 for(unsigned i=0;i<6;i++){const auto&m=movies[qa_inserted_index][i];if((movie_mask&(1u<<i))&&offset==m.begin&&size==m.size)
  return (movie_epoch<<8)|(1u+qa_inserted_index*6u+i);}
 return 0;
}
bool tos_qa_movie_disc1(){return tos_movie_disc && qa_inserted_index==0;}
bool tos_movie_active() { return now_ns() < tos_movie_until.load(std::memory_order_relaxed); }

bool disc_read(std::uint64_t offset, void* destination, std::size_t size) {
    if (!disc) return false;
    try {
        disc->read(offset, destination, size);
        return true;
    } catch (const starlet::disc::DiscError& e) {
        log("disc read %llx+%zx: %s\n", (unsigned long long)offset, size, e.what());
        return false;
    }
}

bool disc_is_wii() { return volume != nullptr; }
std::uint64_t disc_size() { return disc ? disc->size() : 0; }

bool partition_read(std::uint64_t offset, void* destination, std::size_t size) {
    if (!volume) return false;
    try {
        volume->read(offset, destination, size);
        return true;
    } catch (const starlet::disc::DiscError& e) {
        log("partition read %llx+%zx: %s\n", (unsigned long long)offset, size, e.what());
        return false;
    }
}

starlet::disc::DiscImage* disc_image() { return disc.get(); }
starlet::disc::GameVolume* disc_volume() { return volume.get(); }

bool di_open(const std::string& path, std::string& error) {
    volume.reset();
    try {
        disc = starlet::disc::open_disc_image(path);
        std::uint8_t movie_id[8] = {};
        disc->read(0, movie_id, sizeof(movie_id));
        tos_movie_disc=std::memcmp(movie_id,"GQSEAF",6)==0 && movie_id[6]<=1 && movie_id[7]==0;
        if (tos_movie_disc) qa_inserted_index=movie_id[6];
        movie_mask=tos_movie_disc?verified_movies(*disc,qa_inserted_index):0;
        ++movie_epoch;movie_progress=MovieReadProgress{};
        tos_movie_until.store(0,std::memory_order_relaxed);
        std::uint8_t magic[4];
        disc->read(0x18, magic, 4);
        if (magic[0] == 0x5D && magic[1] == 0x1C && magic[2] == 0x9E && magic[3] == 0xA3) {
            volume = std::make_unique<starlet::disc::GameVolume>(*disc);
            if (!volume->wii()) {
                error = "a Wii disc needs an RVZ or WIA image: an ISO keeps the game encrypted";
                return false;
            }
        }
        const char* trigger = std::getenv("GCRT_TOS_QA_LID_FILE");
        const char* automatic = std::getenv("GCRT_TOS_NEXT_DISC");
        if (trigger || automatic) {
            if (volume) {
                error = "Tales disc handoff QA requires a GameCube image";
                return false;
            }
            auto valid = [](const std::array<std::uint8_t, 0x440>& b) {
                constexpr std::uint8_t sdk_magic[] = {0xc2, 0x33, 0x9f, 0x3d};
                return std::memcmp(b.data(), "GQSEAF", 6) == 0 &&
                       b[6] <= 1 && b[7] == 0 &&
                       std::memcmp(b.data() + 0x1c, sdk_magic, 4) == 0;
            };
            starlet::disc::GameVolume current(*disc);
            const auto a = current.boot();
            if (!valid(a)) {
                error = "Tales disc handoff QA needs a USA rev. 0 Tales of Symphonia image";
                return false;
            }
            qa_inserted_index = a[6];
            const char* alternate = automatic ? automatic : std::getenv("GCRT_TOS_QA_NEXT_DISC");
            if (alternate) {
                auto other = starlet::disc::open_disc_image(alternate);
                starlet::disc::GameVolume candidate(*other);
                const auto b = candidate.boot();
                if (!valid(b) || a[6] == b[6] || current.main_dol() != candidate.main_dol()) {
                    error = "Tales disc handoff QA rejected the alternate disc";
                    return false;
                }
                qa_alt_index = b[6];
                qa_alt_movie_mask=verified_movies(*other,qa_alt_index);
                qa_alt_disc = std::move(other);
            }
            // Without an alternate, exercise opening and reinserting the same
            // disc as a negative test. Do not pretend a disc change succeeded.
            if (trigger) qa_lid_trigger = trigger;
            tos_auto_disc = automatic && !trigger;
        }
    } catch (const starlet::disc::DiscError& e) {
        error = e.what();
        return false;
    }
    return true;
}

void di_init() {
    register_device(0x6000, 0x40, &di);
    if (!qa_lid_trigger.empty()) schedule_in(100000000, [] { di.qa_poll_lid(); });
}

// An entry hook leaves the original SDK call intact. Do not open the lid
// unless it actually progresses to the drive's stop-motor command.
extern "C" void hle_TosRequestDisc(gc_ctx* c, std::uint32_t) {
    if (di.requested_alt_disc(c->r[4])) {
        di.tos_wait_motor_stop = true;
        schedule_in(5000000000ull, [] { di.tos_wait_motor_stop = false; });
    }
}

} // namespace gcrt
