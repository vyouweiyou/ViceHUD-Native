// ViceHUD Native v0.10.0 — Standalone Offline PS5 C++20 Full 4-Library Subtitle Payload for GTA VI (PPSA38500)
// Zero PC, Zero Network, Zero ps5debug required at runtime.
// v0.10.0:
//   - In-Game Native 4K GFx Gamepad Settings Menu (DualSense Touchpad 4-way swipe, default Left + L1+R1+Down; 500ms watchdog)
//   - Menu UX: compact Tab pills, uniform row spacing, scrollbar + dimmed peek row, PS color keycaps, live left/right preview
//   - Passenger-Seat Radio Fix: RadioMgr+0x980 active lane resolver + 1.5s mixer hysteresis (zero flicker across audio dips)

#include <sys/types.h>
#include <sys/sysctl.h>
#include <sys/user.h>
#include <unistd.h>
#include <time.h>
#include <signal.h>
#include <fcntl.h>
#include <sys/stat.h>

#include <ps5/kernel.h>

#include <algorithm>
#include <array>
#include <atomic>
#include <cinttypes>
#include <cmath>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <deque>
#include <fstream>
#include <list>
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

#include "index.hpp"
#include "game_profile.h"
#include "track_metadata.h"
#include "vice_config.h"
#include "web_settings.h"
#include "native_menu.h"

extern "C" int sceKernelGetAppInfo(int pid, void* info);

namespace {

// ---- Active Dual-Version GTA VI PPSA38500 Runtime Profile (auto-detected: 01.002.001 or 01.003.001) ----
const GameProfile* g_gp = &kProfiles[0];

#define kAddrPlayerPedId   (g_gp->player_ped_id)
#define kAddrHookSite      (g_gp->hook_site)
#define kAddrCaveA12       (g_gp->cave_sub)
#define kAddrMailbox       (g_gp->cave_sub + kSubStubMailboxOffset)
#define kCardCaveAddr      (g_gp->cave_card)
#define kCardMboxAddr      (g_gp->card_mbox_addr)
#define kCardStateAddr     (g_gp->card_state_addr)

#define kAddrAcqSlot       (g_gp->acq_slot)
#define kAddrAcqOrig       (g_gp->acq_orig)
#define kAddrHudList       (g_gp->hud_list)
#define kAddrHudReady      (g_gp->hud_ready)

#define kAddrSubMgrPtr     (g_gp->sub_mgr_ptr)
#define kAddrGameTimeMs    (g_gp->game_time_ms)
#define kAddrCodePaused    (g_gp->code_paused)
#define kAddrUserPaused    (g_gp->user_paused)
#define kAddrSysPaused     (g_gp->sys_paused)

#define kAddrWavePool      (g_gp->wave_pool)
#define kAddrActiveMask    (g_gp->active_mask)
#define kAddrNodeKinds     (g_gp->node_kinds)
#define kAddrWaveVtable    (g_gp->wave_vtable)
#define kAddrRecvVtable    (g_gp->recv_vtable)
#define kAddrBankPoolPtr   (g_gp->bank_pool_ptr)
constexpr uint32_t kBankStride = 0x870u;
#define kAddrAudioEngine   (g_gp->audio_engine)
#define kAddrEdgeTable     (g_gp->edge_table)
#define kAddrRadioMgrPtr   (g_gp->radio_mgr_ptr)
#define kAddrTextObjVtable (g_gp->text_obj_vtable)
#define kAddrTextStorePool (g_gp->text_store_pool)
#define kAddrTextStoreStrd (g_gp->text_store_stride)
#define kAddrTextStoreCnt  (g_gp->text_store_count)
#define kAddrTextStoreBmp  (g_gp->text_store_bitmap)
#define kAddrPadCallSite   (g_gp->pad_call_site)
#define kAddrPadPlt        (g_gp->pad_plt)
#define kPadCaveAddr       (g_gp->cave_sub + VH_PAD_STUB_OFFSET)
#define kPadMboxAddr       (g_gp->card_mbox_addr + VH_PAD_MBOX_OFFSET)

constexpr uint8_t kOrigPlayerPedPrologue[8] = {0x55, 0x48, 0x89, 0xe5, 0x41, 0x57, 0x41, 0x56};
#define kOrigHookCall  (g_gp->orig_hook_call)
#define kOrigCaveA12   (g_gp->orig_cave_sub)
#define kOrigCaveB04   (g_gp->orig_cave_card)
#define kOrigPadCall   (g_gp->orig_pad_call)
#define kSubStubBytes  (g_gp->sub_stub_bytes)
#define kCardStubBytes (g_gp->card_stub_bytes)
#define kPadStubBytes  (g_gp->pad_stub_bytes)

constexpr const char* kVhiPath   = "/data/vicehud/vicehud.vhi";
constexpr const char* kVhbPath   = "/data/vicehud/vicehud_banks.vhb";
constexpr const char* kLogPath   = "/data/vicehud/vicehud.log";
constexpr const char* kStopPath  = "/data/vicehud/stop";
constexpr const char* kPidPath   = "/data/vicehud/vicehud.pid";
constexpr const char* kConfigPath = "/data/vicehud/config.ini";

// Verified 8-digit GTA VI HUD_COLOR hashes (bottom native subtitle bar)
constexpr const char* kColorDispatch = "96085f9c";
constexpr const char* kColorPolice   = "142600a0";
constexpr const char* kColorNpc      = "30a77f66";
constexpr const char* kColorRadio    = "20D8288E";

// Verified audio bus hashes (matching Leonida Cue lc_mix_probe / lc_level083)
constexpr uint32_t kBusScannerPos      = 0xa610d2d8u;
constexpr uint32_t kBusScannerPosExact = 0x4fffc836u;
constexpr uint32_t kBusScannerFE       = 0x843c78a4u;
constexpr uint32_t kBusScannerFEExact  = 0x95aa46c3u;
constexpr uint32_t kBusSpeech          = 0x09bbf7c4u;
constexpr uint32_t kBusSpeechExact     = 0xb66d5e88u;
constexpr uint32_t kBusRadio           = 0x6e24e5b7u;
constexpr uint32_t kBusRadioExact      = 0x73adb686u;
constexpr uint32_t kBusSfxMix          = 0x80474388u;
constexpr uint32_t kBusSfxMixExact     = 0xe37b5d57u;
constexpr uint32_t kBusBedChannels     = 0xc990c3a7u;
constexpr uint32_t kBusBandpass        = 0xe1a71512u;
constexpr uint32_t kBusBandpassExact   = 0xb63f565au;

constexpr uint32_t kBusSpchDsp[8] = {
    0x8b645b27u, 0x3d313ec2u, 0x95906f73u, 0x7fce43efu,
    0x789db58eu, 0x61ee8830u, 0xda69f925u, 0xccb35db8u
};
constexpr uint32_t kBusRadioDjSc[8] = {
    0xb20acf4eu, 0x9ba8a28au, 0x8d9e0675u, 0x0723f983u,
    0xf90e5d58u, 0x074af9d5u, 0xf9155d6au, 0x31f94f31u
};
constexpr uint32_t kBusRadioMono[8] = {
    0xbb7d3103u, 0x3b69b0eau, 0x30751b01u, 0x62ceffb4u,
    0xf4162244u, 0x511ddc42u, 0xe37700f6u, 0x15bde583u
};
constexpr uint32_t kBusRadioStereo[8] = {
    0x600cb520u, 0xb130d76bu, 0xc3f6fcf7u, 0x44ea7edcu,
    0x0711032au, 0x184ca5a1u, 0x6a8f4a25u, 0xebe4ccceu
};

constexpr bool is_scanner_fe(uint32_t h)  { return h == kBusScannerFE || h == kBusScannerFEExact; }
constexpr bool is_scanner_pos(uint32_t h) { return h == kBusScannerPos || h == kBusScannerPosExact; }
constexpr bool is_speech_bus(uint32_t h)  { return h == kBusSpeech || h == kBusSpeechExact; }
constexpr bool is_radio_bus(uint32_t h)   { return h == kBusRadio || h == kBusRadioExact; }
constexpr bool is_sfx_mix(uint32_t h)     { return h == kBusSfxMix || h == kBusSfxMixExact; }
constexpr bool is_bed_bus(uint32_t h)     { return h == kBusBedChannels; }
constexpr bool is_bandpass(uint32_t h)    { return h == kBusBandpass || h == kBusBandpassExact; }

constexpr int spch_dsp_lane(uint32_t h) {
    for (int i = 0; i < 8; ++i) if (kBusSpchDsp[i] == h) return i;
    return -1;
}
constexpr int radio_dj_lane(uint32_t h) {
    for (int i = 0; i < 8; ++i) if (kBusRadioDjSc[i] == h) return i;
    return -1;
}
constexpr int radio_ms_lane(uint32_t h) {
    for (int i = 0; i < 8; ++i) if (kBusRadioMono[i] == h || kBusRadioStereo[i] == h) return i;
    return -1;
}

// Audibility thresholds with hysteresis (onset vs release)
constexpr float kMinGainScannerFE   = 0.005f;
constexpr float kMinGainSpeechPol   = 0.016f;
constexpr float kKeepGainSpeechPol  = 0.007f;
constexpr float kMinGainScannerPos  = 0.030f;
constexpr float kMinGainSpeechNpc   = 0.016f;
constexpr float kKeepGainSpeechNpc  = 0.007f;
constexpr float kMinGainWorldRadio  = 0.350f;
constexpr uint64_t kHysteresisMs    = 650ULL;

volatile sig_atomic_t g_stop = 0;
void on_signal(int) { g_stop = 1; }

ViceConfig g_shared_cfg;
pthread_mutex_t g_cfg_mtx = PTHREAD_MUTEX_INITIALIZER;
std::atomic<uint32_t> g_cfg_gen{1};

uint64_t mono_ms() {
    timespec ts{};
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return static_cast<uint64_t>(ts.tv_sec) * 1000ULL + static_cast<uint64_t>(ts.tv_nsec) / 1000000ULL;
}

FILE* g_log = nullptr;
size_t g_log_bytes = 0;

void logf(const char* fmt, ...) {
    if (!g_log) return;
    if (g_log_bytes > 512 * 1024) {
        fclose(g_log);
        g_log = fopen(kLogPath, "wb");
        g_log_bytes = 0;
        if (!g_log) return;
    }
    char buf[768];
    va_list ap;
    va_start(ap, fmt);
    int n = vsnprintf(buf, sizeof(buf), fmt, ap);
    va_end(ap);
    if (n <= 0) return;
    uint64_t t = mono_ms();
    int w = fprintf(g_log, "[%llu.%03llu] %s\n",
                    static_cast<unsigned long long>(t / 1000ULL),
                    static_cast<unsigned long long>(t % 1000ULL),
                    buf);
    fflush(g_log);
    if (w > 0) g_log_bytes += static_cast<size_t>(w);
}

// ---- Page-Safe Kernel Process Memory R/W (4 KiB split for ps5-payload-sdk v0.50) ----
class GameMem {
public:
    pid_t pid = -1;

    bool read(uint64_t va, void* dst, size_t n) const {
        if (pid <= 0 || va < 0x4000) return false;
        auto* out = static_cast<uint8_t*>(dst);
        for (size_t off = 0; off < n;) {
            uint64_t a = va + off;
            size_t k = std::min<size_t>(n - off, 4096u - static_cast<size_t>(a & 4095u));
            if (kernel_proc_copyout(pid, static_cast<intptr_t>(a), out + off, k) != 0)
                return false;
            off += k;
        }
        return true;
    }

    bool write(uint64_t va, const void* src, size_t n) const {
        if (pid <= 0 || va < 0x4000) return false;
        const auto* in = static_cast<const uint8_t*>(src);
        for (size_t off = 0; off < n;) {
            uint64_t a = va + off;
            size_t k = std::min<size_t>(n - off, 4096u - static_cast<size_t>(a & 4095u));
            if (kernel_proc_copyin(pid, in + off, static_cast<intptr_t>(a), k) != 0)
                return false;
            off += k;
        }
        return true;
    }

    template <typename T>
    bool get(uint64_t va, T& v) const {
        return read(va, &v, sizeof(T));
    }

    template <typename T>
    bool put(uint64_t va, const T& v) const {
        return write(va, &v, sizeof(T));
    }
};

bool title_of_pid(pid_t pid, char out[16]) {
    uint8_t info[0x100]{};
    if (sceKernelGetAppInfo(pid, info) != 0) return false;
    for (size_t i = 0; i + 9 <= sizeof(info); ++i) {
        size_t k = 0;
        for (; k < 9; ++k) {
            uint8_t c = info[i + k];
            if (k < 4 ? (c < 'A' || c > 'Z') : (c < '0' || c > '9')) break;
        }
        if (k == 9) {
            std::memcpy(out, info + i, 9);
            out[9] = '\0';
            return true;
        }
    }
    return false;
}

const GameProfile* detect_game_profile(const GameMem& mem) {
    uint8_t sig[8]{};
    for (const auto& p : kProfiles) {
        if (mem.read(p.player_ped_id, sig, 8) && std::memcmp(sig, kOrigPlayerPedPrologue, 8) == 0) {
            return &p;
        }
    }
    return nullptr;
}

bool is_known_gta6_title(const char* tid) {
    return std::strcmp(tid, "PPSA38500") == 0 || std::strcmp(tid, "PPSA01547") == 0;
}

pid_t find_gta6_pid(char out_tid[16] = nullptr) {
    int mib[4] = {CTL_KERN, KERN_PROC, KERN_PROC_PROC, 0};
    size_t sz = 0;
    if (sysctl(mib, 4, nullptr, &sz, nullptr, 0) != 0 || sz == 0) return -1;
    std::vector<uint8_t> buf(sz + sz / 4);
    sz = buf.size();
    if (sysctl(mib, 4, buf.data(), &sz, nullptr, 0) != 0) return -1;
    pid_t fallback_known_pid = -1;
    char fallback_tid[16]{};
    for (size_t off = 0; off + sizeof(kinfo_proc) <= sz;) {
        auto* ki = reinterpret_cast<const kinfo_proc*>(buf.data() + off);
        if (ki->ki_structsize <= 0) break;
        off += static_cast<size_t>(ki->ki_structsize);
        if (ki->ki_pid <= 0 || std::strncmp(ki->ki_comm, "eboot.bin", 9) != 0) continue;
        char tid[16]{};
        if (!title_of_pid(ki->ki_pid, tid) || std::strncmp(tid, "PPSA", 4) != 0) continue;
        // Match any regional GTA VI SKU (PPSA38500, PPSA01547, etc.) via read-only code signature.
        GameMem probe;
        probe.pid = ki->ki_pid;
        if (detect_game_profile(probe) != nullptr) {
            if (out_tid) {
                std::strncpy(out_tid, tid, 15);
                out_tid[15] = '\0';
            }
            return ki->ki_pid;
        }
        if (fallback_known_pid < 0 && is_known_gta6_title(tid)) {
            fallback_known_pid = ki->ki_pid;
            std::strncpy(fallback_tid, tid, 15);
            fallback_tid[15] = '\0';
        }
    }
    if (fallback_known_pid > 0) {
        if (out_tid) {
            std::strncpy(out_tid, fallback_tid, 15);
            out_tid[15] = '\0';
        }
        return fallback_known_pid;
    }
    return -1;
}

// ---- VHB1 Compact Bank-Fingerprint Table ----
#pragma pack(push, 1)
struct VhbHeader {
    char magic[4];
    uint32_t bank_count;
    uint32_t stream_count;
    uint32_t reserved;
};
struct BankRec {
    uint64_t bank_val;
    uint8_t prio;
    uint8_t flags;       // bit0: radio _00000000_ parent, bit1: has _s<ord> aliases
    uint16_t stream_cnt;
    uint32_t pad;
};
struct StreamMapRec {
    uint32_t stream_id;
    uint16_t bank_idx;
    uint16_t ord_hint;   // 0xffff if none
};
#pragma pack(pop)

static_assert(sizeof(VhbHeader) == 16);
static_assert(sizeof(BankRec) == 16);
static_assert(sizeof(StreamMapRec) == 8);

struct BankMatchInfo {
    int bank_idx = -1;
    uint32_t hit = 0;
    uint32_t uniq = 0;
};

class BankTable {
public:
    std::vector<BankRec> banks;
    std::vector<StreamMapRec> streams;

    bool load(const char* path) {
        std::ifstream f(path, std::ios::binary);
        if (!f) return false;
        VhbHeader h{};
        if (!f.read(reinterpret_cast<char*>(&h), sizeof(h))) return false;
        if (std::memcmp(h.magic, "VHB1", 4) != 0 || !h.bank_count || !h.stream_count) return false;
        banks.resize(h.bank_count);
        streams.resize(h.stream_count);
        if (!f.read(reinterpret_cast<char*>(banks.data()), banks.size() * sizeof(BankRec))) return false;
        if (!f.read(reinterpret_cast<char*>(streams.data()), streams.size() * sizeof(StreamMapRec))) return false;
        return true;
    }

    std::pair<const StreamMapRec*, const StreamMapRec*> range_for_stream(uint32_t sid) const {
        auto lo = std::lower_bound(streams.begin(), streams.end(), sid,
            [](const StreamMapRec& r, uint32_t v) { return r.stream_id < v; });
        auto hi = lo;
        while (hi != streams.end() && hi->stream_id == sid) ++hi;
        return {&*lo, &*hi};
    }

    BankMatchInfo match_adat(uint8_t layout, const std::vector<uint32_t>& words) const {
        BankMatchInfo out{};
        if (words.empty()) return out;

        if (layout == 0x25) {
            if (words.size() != 2) return out;
            uint32_t sid = words[1] & 0x1fffffffu;
            auto [b, e] = range_for_stream(sid);
            for (auto p = b; p != e; ++p) {
                const auto& br = banks[p->bank_idx];
                if (br.prio == 2 && (br.flags & 1u) != 0 && br.stream_cnt == 1) {
                    out.bank_idx = static_cast<int>(p->bank_idx);
                    out.hit = 1;
                    out.uniq = 2;
                    return out;
                }
            }
            return out;
        }

        if (layout != 0x02) return out;

        std::vector<uint32_t> uniq;
        uniq.reserve(words.size());
        for (uint32_t w : words) uniq.push_back(w & 0x1fffffffu);
        std::sort(uniq.begin(), uniq.end());
        uniq.erase(std::unique(uniq.begin(), uniq.end()), uniq.end());
        const uint32_t uniq_cnt = static_cast<uint32_t>(uniq.size());
        out.uniq = uniq_cnt;

        std::unordered_map<uint16_t, uint32_t> votes;
        votes.reserve(32);
        for (uint32_t sid : uniq) {
            auto [b, e] = range_for_stream(sid);
            uint16_t last_bi = 0xffff;
            for (auto p = b; p != e; ++p) {
                if (p->bank_idx != last_bi) {
                    votes[p->bank_idx]++;
                    last_bi = p->bank_idx;
                }
            }
        }
        if (votes.empty()) return out;

        int best_bi = -1;
        uint32_t best_hit = 0;
        int best_tier = -1;
        uint32_t best_diff = 0xffffffffu;

        for (auto [bi, hit] : votes) {
            const auto& br = banks[bi];
            if (br.prio == 2 && (br.flags & 1u) != 0) continue;
            const uint32_t db_cnt = br.stream_cnt;
            if (db_cnt == 0) continue;

            if (db_cnt <= 2) {
                if (hit != db_cnt || uniq_cnt > 4) continue;
            } else {
                uint32_t denom = std::min(uniq_cnt, db_cnt);
                if (hit < 3) continue;
                if (hit != db_cnt && hit * 100u < denom * 75u) continue;
            }

            int tier = 0;
            if (hit == db_cnt && hit == uniq_cnt) tier = 2;
            else if (hit == db_cnt) tier = 1;
            uint32_t diff = (uniq_cnt > db_cnt) ? (uniq_cnt - db_cnt) : (db_cnt - uniq_cnt);

            bool better = false;
            if (best_bi < 0) better = true;
            else if (tier != best_tier) better = (tier > best_tier);
            else if (hit != best_hit) better = (hit > best_hit);
            else if (diff != best_diff) better = (diff < best_diff);

            if (better) {
                best_bi = static_cast<int>(bi);
                best_hit = hit;
                best_tier = tier;
                best_diff = diff;
            }
        }

        out.bank_idx = best_bi;
        out.hit = best_hit;
        return out;
    }

    bool lookup_asset(int bank_idx, uint32_t sid, uint16_t ord, int& out_prio, std::string& out_asset) const {
        if (bank_idx < 0 || static_cast<size_t>(bank_idx) >= banks.size()) return false;
        const auto& br = banks[bank_idx];
        auto [b, e] = range_for_stream(sid);
        uint16_t matched_ord = 0xffff;
        bool found = false;
        for (auto p = b; p != e; ++p) {
            if (p->bank_idx != static_cast<uint16_t>(bank_idx)) continue;
            if (p->ord_hint == ord) {
                matched_ord = ord;
                found = true;
                break;
            }
            if (p->ord_hint == 0xffff) {
                matched_ord = 0xffff;
                found = true;
            }
        }
        if (!found) return false;
        char buf[96];
        if (br.prio == 2 && (br.flags & 1u)) {
            std::snprintf(buf, sizeof(buf), "audio_%llx_00000000_%08x",
                          static_cast<unsigned long long>(br.bank_val), sid);
        } else if (br.prio == 0 && matched_ord != 0xffff) {
            std::snprintf(buf, sizeof(buf), "audio_%llx_%08x_s%05u",
                          static_cast<unsigned long long>(br.bank_val), sid, static_cast<unsigned>(matched_ord));
        } else {
            std::snprintf(buf, sizeof(buf), "audio_%llx_%08x",
                          static_cast<unsigned long long>(br.bank_val), sid);
        }
        out_prio = br.prio;
        out_asset = buf;
        return true;
    }
};

// ---- 256-entry LRU Track Cache over Index ----
class TrackCache {
    Index& idx_;
    struct Entry {
        std::string key;
        std::shared_ptr<const Track> track;
    };
    std::list<Entry> lru_;
    std::unordered_map<std::string, std::list<Entry>::iterator> map_;
    static constexpr size_t kMaxEntries = 256;
public:
    explicit TrackCache(Index& idx) : idx_(idx) {}

    std::shared_ptr<const Track> find(int prio, const std::string& asset) {
        std::string k = std::to_string(prio) + asset;
        auto it = map_.find(k);
        if (it != map_.end()) {
            lru_.splice(lru_.begin(), lru_, it->second);
            return it->second->track;
        }
        auto resolved = idx_.resolve(prio, asset);
        std::shared_ptr<const Track> tr;
        if (!resolved.empty()) tr = idx_.find(prio, resolved);
        lru_.push_front({k, tr});
        map_[k] = lru_.begin();
        if (lru_.size() > kMaxEntries) {
            map_.erase(lru_.back().key);
            lru_.pop_back();
        }
        return tr;
    }
};

// ---- Live Radio Manager Reader (0x0e0ec6c0) + Native Track/Clock Reader (0x1f482b0 / 0x6ed1430 / 0x6ed9b20) ----
struct RadioCheck {
    bool active = false;
    bool is_tuned = false;
    float recv_level = 0.0f;
};

struct ActiveSong {
    bool active = false;
    bool is_tuned = false;
    uint16_t ctrl = 0xffff;
    uint32_t station_hash = 0;
    uint32_t track_id = 0;
    uint32_t pos_ms = 0;
    uint32_t dur_ms = 0;
    float gain = 0.0f;
};

struct StationProbeDiag {
    uint64_t tuned_sp = 0;
    uint8_t radio_on = 0;
    uint16_t ctrl = 0xffff;
    uint32_t st_hash = 0;
    uint32_t tcnt = 0;
    uint32_t tid = 0;
    uint32_t pos_ms = 0;
    uint32_t dur_ms = 0;
    bool in_vhi = false;
};

class RadioMonitor {
    uint64_t mgr_ = 0;
    uint32_t count_ = 0;
    uint64_t tuned_ = 0;
    uint64_t vehicle_ = 0;
    uint64_t veh_station_ = 0;
    uint16_t tuned_ctrl_ = 0xffff;
    uint16_t veh_ctrl_ = 0xffff;
    uint8_t radio_on_ = 0;
    uint64_t last_logged_passenger_sp_ = 0;
    uint64_t last_passenger_seen_ms_ = 0;
    std::array<uint64_t, 256> ctrl_to_station_{};
    std::vector<uint64_t> stations_;

    bool probe_station_song(const GameMem& mem, uint64_t sp, bool is_tuned, float gain,
                            uint64_t audio_engine, uint32_t ae_tick,
                            const uint64_t* ae_routes, bool have_routes,
                            TrackCache& track_cache, ActiveSong& out,
                            std::shared_ptr<const Track>& out_track,
                            StationProbeDiag* diag = nullptr) const {
        if (sp < 0x10000000ULL) return false;

        uint8_t shdr[0x18]{};
        if (!mem.read(sp + 0x08, shdr, sizeof(shdr))) return false;
        uint16_t ctrl = 0xffff;
        uint32_t tcnt = 0;
        uint64_t tarr = 0;
        std::memcpy(&ctrl, shdr + 0x00, 2);
        std::memcpy(&tcnt, shdr + 0x0c, 4);
        std::memcpy(&tarr, shdr + 0x10, 8);
        uint64_t asset = 0;
        uint32_t st_hash = 0;
        if (mem.get(sp + 0x368, asset) && asset >= 0x10000000ULL) {
            mem.get(asset + 8, st_hash);
        }
        if (diag) {
            diag->ctrl = ctrl;
            diag->st_hash = st_hash;
            diag->tcnt = tcnt;
        }
        if (tcnt == 0 || tcnt > 64 || tarr < 0x10000000ULL) return false;

        uint64_t tptrs[64]{};
        if (!mem.read(tarr, tptrs, static_cast<size_t>(tcnt) * 8)) return false;

        uint8_t tb[0x360]{};
        for (int k = static_cast<int>(tcnt) - 1; k >= 0; --k) {
            uint64_t tr = tptrs[k];
            if (tr < 0x10000000ULL) continue;
            if (!mem.read(tr, tb, sizeof(tb))) continue;
            uint32_t flags = 0, state = 0;
            std::memcpy(&flags, tb + 0x90, 4);
            if ((flags & 0x1fu) != 1u) continue;
            std::memcpy(&state, tb + 0x54, 4);
            uint8_t b62 = tb[0x62];
            bool ok = (state == 5u) || (state >= 2u && state <= 5u && b62 != 0);
            if (!ok && state == 4u && have_routes) {
                uint16_t rslot = 0xffff;
                std::memcpy(&rslot, tb + 0x50, 2);
                if (rslot <= 0x2ffu) {
                    uint32_t r0 = static_cast<uint32_t>(ae_routes[rslot] & 0xffffffffu);
                    uint32_t r1 = static_cast<uint32_t>((ae_routes[rslot] >> 32) & 0xffffffffu);
                    if (((~r1) & 0x7fffu) != 0u && ae_tick >= r0) ok = true;
                }
            }
            if (!ok) continue;

            uint64_t meta = 0;
            std::memcpy(&meta, tb + 0x2f8, 8);
            if (meta < 0x10000000ULL) return false;
            uint32_t tid = 0;
            if (!mem.get(meta + 8, tid) || tid == 0) return false;
            if (diag) diag->tid = tid;

            double start_clk = 0.0, off_sec = 0.0, dur_sec = 0.0;
            std::memcpy(&start_clk, tb + 0x80, 8);
            std::memcpy(&off_sec,   tb + 0x88, 8);
            std::memcpy(&dur_sec,   tb + 0x350, 8);
            double t_sec = -1.0;
            if (std::isfinite(start_clk) && start_clk >= 0.0 && ctrl <= 0xccu) {
                uint8_t clk_ok = 0;
                uint64_t cbase = audio_engine + static_cast<uint64_t>(ctrl) * 0x468ULL;
                if (mem.get(cbase + 0x4a08ULL, clk_ok) && clk_ok == 1) {
                    double cur_clk = 0.0;
                    if (mem.get(cbase + 0x45a8ULL, cur_clk) && std::isfinite(cur_clk)) {
                        t_sec = std::max(0.0, (cur_clk - start_clk) + off_sec);
                    }
                }
            }
            if (t_sec < 0.0 && std::isfinite(off_sec) && off_sec >= 0.0) {
                t_sec = off_sec;
            }
            uint32_t pos_ms = (t_sec >= 0.0 && std::isfinite(t_sec) && t_sec < 86400.0)
                                  ? static_cast<uint32_t>(t_sec * 1000.0) : 0u;
            uint32_t dur_ms = (std::isfinite(dur_sec) && dur_sec > 0.0 && dur_sec < 86400.0)
                                  ? static_cast<uint32_t>(dur_sec * 1000.0) : 0u;
            if (diag) {
                diag->pos_ms = pos_ms;
                diag->dur_ms = dur_ms;
            }

            char tid_hex[16];
            std::snprintf(tid_hex, sizeof(tid_hex), "%08x", tid);
            auto tr_ptr = track_cache.find(3, tid_hex);
            if (!tr_ptr || tr_ptr->cues.empty()) return false;
            if (diag) diag->in_vhi = true;
            if (t_sec < 0.0 || !std::isfinite(t_sec) || t_sec >= 86400.0) return false;

            out.active = true;
            out.is_tuned = is_tuned;
            out.ctrl = ctrl;
            out.station_hash = st_hash;
            out.track_id = tid;
            out.pos_ms = pos_ms;
            out.dur_ms = dur_ms;
            out.gain = gain;
            out_track = std::move(tr_ptr);
            return true;
        }
        return false;
    }

public:
    void begin_tick(const GameMem& mem) {
        uint64_t m = 0;
        uint32_t cnt = 0;
        if (!mem.get(kAddrRadioMgrPtr, m) || m < 0x10000000ULL ||
            !mem.get(m + 0x840, cnt) || cnt == 0 || cnt > 256) {
            mgr_ = 0;
            count_ = 0;
            tuned_ = 0;
            vehicle_ = 0;
            veh_station_ = 0;
            tuned_ctrl_ = 0xffff;
            veh_ctrl_ = 0xffff;
            radio_on_ = 0;
            stations_.clear();
            return;
        }
        mem.get(m + 0xf68, tuned_);
        mem.get(m + 0xf98, vehicle_);
        mem.get(m + 0x1008, radio_on_);
        tuned_ctrl_ = 0xffff;
        if (tuned_ >= 0x10000000ULL) {
            mem.get(tuned_ + 8, tuned_ctrl_);
        }
        // Clear passenger-seat station whenever player is driving/tuned, on foot, or car radio is off
        if (tuned_ >= 0x10000000ULL || vehicle_ < 0x10000000ULL || radio_on_ == 0) {
            veh_station_ = 0;
            veh_ctrl_ = 0xffff;
            last_logged_passenger_sp_ = 0;
            last_passenger_seen_ms_ = 0;
        }
        if (m != mgr_ || cnt != count_) {
            mgr_ = m;
            count_ = cnt;
            ctrl_to_station_.fill(0);
            stations_.clear();
            uint64_t ptrs[256]{};
            if (mem.read(m + 0x40, ptrs, cnt * 8)) {
                stations_.reserve(cnt);
                for (uint32_t i = 0; i < cnt; ++i) {
                    if (ptrs[i] < 0x10000000ULL) continue;
                    stations_.push_back(ptrs[i]);
                    uint16_t cid = 0xffff;
                    if (mem.get(ptrs[i] + 8, cid) && cid < ctrl_to_station_.size()) {
                        ctrl_to_station_[cid] = ptrs[i];
                    }
                }
            }
        }
    }

    uint64_t tuned_station() const { return tuned_; }
    uint8_t radio_on() const { return radio_on_; }
    bool needs_passenger_resolve() const {
        return mgr_ != 0 && tuned_ < 0x10000000ULL && vehicle_ >= 0x10000000ULL && radio_on_ != 0;
    }
    void resolve_passenger_station(const GameMem& mem, const float lane_out[8], uint64_t now) {
        if (!needs_passenger_resolve()) return;
        // Live-verified on PS5 (01.002.001 + 01.003.001):
        // RadioMgr + 0x980 holds 8 active streaming slots: { RadioStation* sp; int32_t lane; uint32_t pad; }[8].
        // When sitting in the passenger seat (tuned_==0, vehicle_!=0, radio_on_==1), silent pre-cached lanes have
        // mixer gain 0.0 while the car's live audible radio lane has gain ~0.25-0.45+.
        uint8_t raw[8 * 16]{};
        if (!mem.read(mgr_ + 0x980, raw, sizeof(raw))) return;
        uint64_t best_sp = 0;
        float best_gain = 0.015f; // low threshold so phone-call / dialogue ducking never drops passenger lyrics
        int best_lane = -1;
        bool prev_still_in_slots = false;
        for (int i = 0; i < 8; ++i) {
            uint64_t sp = 0;
            int32_t lane = -1;
            std::memcpy(&sp, raw + i * 16, 8);
            std::memcpy(&lane, raw + i * 16 + 8, 4);
            if (sp < 0x10000000ULL || lane < 0 || lane >= 8) continue;
            if (sp == veh_station_) prev_still_in_slots = true;
            float g = lane_out[lane];
            if (g >= best_gain) {
                best_gain = g;
                best_sp = sp;
                best_lane = lane;
            }
        }
        if (best_sp >= 0x10000000ULL) {
            uint16_t ctrl = 0xffff;
            if (mem.get(best_sp + 8, ctrl) && ctrl < 256u) {
                veh_station_ = best_sp;
                veh_ctrl_ = ctrl;
                last_passenger_seen_ms_ = now;
                if (best_sp != last_logged_passenger_sp_) {
                    last_logged_passenger_sp_ = best_sp;
                    uint64_t asset = 0;
                    uint32_t st_hash = 0;
                    if (mem.get(best_sp + 0x368, asset) && asset >= 0x10000000ULL) {
                        mem.get(asset + 8, st_hash);
                    }
                    logf("RADIO PASSENGER lane=%d gain=%.3f st=0x%08x ctrl=%u",
                         best_lane, best_gain, st_hash, static_cast<unsigned>(ctrl));
                }
            }
        } else if (veh_station_ >= 0x10000000ULL) {
            // Keep locked onto current passenger radio station while its slot stays active in RadioMgr+0x980
            // (even when phone calls / story dialogue temporarily duck mixer gain near 0).
            // Leaving the car or turning radio off clears veh_station_ immediately in begin_tick().
            if (!prev_still_in_slots) {
                veh_station_ = 0;
                veh_ctrl_ = 0xffff;
                last_logged_passenger_sp_ = 0;
            }
        }
    }
    uint64_t station_for_ctrl(uint16_t ctrl) const {
        return (ctrl < ctrl_to_station_.size()) ? ctrl_to_station_[ctrl] : 0ULL;
    }

    RadioCheck check(const GameMem& /*mem*/, uint16_t ctrl, float mixer_radio_gain,
                     float min_world_gain = kMinGainWorldRadio) const {
        RadioCheck r{};
        if (!mgr_ || ctrl == 0xffff) return r;
        if ((tuned_ >= 0x10000000ULL && radio_on_ != 0 && ctrl == tuned_ctrl_) ||
            (vehicle_ >= 0x10000000ULL && veh_station_ >= 0x10000000ULL && ctrl == veh_ctrl_) ||
            (vehicle_ >= 0x10000000ULL && tuned_ >= 0x10000000ULL && ctrl == tuned_ctrl_)) {
            r.active = true;
            r.is_tuned = true;
            r.recv_level = 1.0f;
            return r;
        }
        if (mixer_radio_gain >= min_world_gain) {
            r.active = true;
            r.is_tuned = false;
            r.recv_level = mixer_radio_gain;
        }
        return r;
    }

    ActiveSong detect_active_song(const GameMem& mem, uint64_t audio_engine,
                                  const uint64_t* ae_routes, bool have_routes,
                                  TrackCache& track_cache,
                                  std::shared_ptr<const Track>& out_track,
                                  StationProbeDiag* out_diag = nullptr) const {
        ActiveSong best{};
        out_track.reset();
        if (out_diag) {
            *out_diag = StationProbeDiag{};
            out_diag->tuned_sp = tuned_;
            out_diag->radio_on = radio_on_;
        }
        if (!mgr_ || stations_.empty() || audio_engine < 0x10000000ULL) return best;

        uint32_t ae_tick = 0;
        mem.get(audio_engine + 0x1548, ae_tick);

        // Player's active radio: car driver OR in-game headphones ([radio_mgr+0xf68] & [radio_mgr+0x1008]==1),
        // OR passenger seat when AI partner drives ([radio_mgr+0xf98] vehicle + [vehicle+0x1c0] station, gated by live WavePool audio).
        uint64_t active_sp = 0;
        if (tuned_ >= 0x10000000ULL && radio_on_ != 0) {
            active_sp = tuned_;
        } else if (vehicle_ >= 0x10000000ULL && veh_station_ >= 0x10000000ULL) {
            active_sp = veh_station_;
        } else if (vehicle_ >= 0x10000000ULL && tuned_ >= 0x10000000ULL) {
            active_sp = tuned_;
        }
        if (active_sp >= 0x10000000ULL) {
            ActiveSong cand{};
            std::shared_ptr<const Track> tr;
            if (probe_station_song(mem, active_sp, true, 1.0f, audio_engine, ae_tick,
                                   ae_routes, have_routes, track_cache, cand, tr, out_diag)) {
                out_track = std::move(tr);
                return cand;
            }
        }
        return best;
    }
};

// ---- Live PS5 Audio Engine Mixer Graph Snapshot (0x0ebbb860 + EDGE_TABLE 0x0e10a530) ----
struct BusInfo {
    bool valid = false;
    uint32_t hash = 0;
    bool blocked = false;
    bool phase_closed = false;
    bool idle = false;
};

struct VoiceMixInfo {
    bool in_mixer = false;
    bool has_fe = false;
    bool has_speech = false;
    bool has_pos = false;
    bool has_spchdsp = false;
    bool pos_blocked_or_closed = false;
    float gain_fe = 0.0f;
    float gain_speech = 0.0f;
    float gain_pos = 0.0f;
    float gain_spchdsp = 0.0f;
    float gain_radio = 0.0f;
    uint32_t top_other_bus = 0;
    float top_other_gain = 0.0f;
    const char* primary_bus = "none";
};

class MixerSnapshot {
    uint64_t ae_ = 0;
    uint32_t bus_cnt_ = 0;
    uint64_t outputs_ = 0;
    uint64_t inputs_ = 0;
    uint8_t n_in_ = 0;
    bool valid_ = false;

    std::array<BusInfo, 256> buses_{};
    struct InputRef {
        uint8_t inp_idx = 0;
        uint8_t lane = 0;
        uint16_t out_buf = 0xffff;
    };
    struct NodeInputs {
        uint8_t count = 0;
        InputRef refs[4]{};
    };
    std::vector<NodeInputs> node_to_in_;

    float spchdsp_to_fe_[8]{};
    float spchdsp_to_pos_[8]{};
    bool spchdsp_pos_closed_[8]{};
    float scannerpos_to_sfx_ = 0.0f;
    bool scannerpos_has_sfx_route_ = false;
    float radio_lane_out_[8]{};

    static float read_max_gain(const uint8_t* send_bytes, uint32_t ch) {
        uint32_t n = std::min(ch, 16u);
        float mg = 0.0f;
        for (uint32_t c = 0; c < n; ++c) {
            float g = 0.0f, p = 0.0f;
            std::memcpy(&g, send_bytes + c * 4, 4);
            std::memcpy(&p, send_bytes + 64 + c * 4, 4);
            if (std::isfinite(g) && std::fabs(g) > mg) mg = std::fabs(g);
            if (std::isfinite(p) && std::fabs(p) > mg) mg = std::fabs(p);
        }
        return mg;
    }

    const BusInfo& get_bus(const GameMem& mem, uint32_t bi) {
        static const BusInfo kEmpty{};
        if (bi >= bus_cnt_ || bi >= buses_.size()) return kEmpty;
        auto& b = buses_[bi];
        if (b.valid) return b;
        uint8_t info[0x50]{};
        if (!mem.read(outputs_ + static_cast<uint64_t>(bi) * 0x820 + 0x7d0, info, sizeof(info)))
            return kEmpty;
        int32_t blk = 0;
        std::memcpy(&blk, info + 20, 4);
        std::memcpy(&b.hash, info + 64, 4);
        b.blocked = (blk < 0);
        b.phase_closed = (info[50] != 0);
        b.idle = (info[58] != 0);
        b.valid = true;
        return b;
    }

    struct RawSend {
        uint32_t dst_bus;
        float gain;
    };

    bool read_input_sends(const GameMem& mem, uint8_t inp_i, std::vector<RawSend>& out) const {
        out.clear();
        uint64_t inp = inputs_ + static_cast<uint64_t>(inp_i) * 0x600;
        uint32_t state = 0;
        if (!mem.get(inp + 0x5b0, state) || state == 0 || state == 3 || state == 4) return false;
        uint32_t routes = 0;
        uint64_t table = 0;
        if (!mem.get(inp + 0x234, routes) || routes == 0 || routes > 32 ||
            !mem.get(inp + 0x240, table) || table < 0x10000000ULL) return true;
        for (uint32_t r = 0; r < routes; ++r) {
            uint8_t sb[132]{};
            if (!mem.read(table + static_cast<uint64_t>(r) * 144, sb, sizeof(sb))) break;
            uint16_t edge_id = 0;
            std::memcpy(&edge_id, sb + 128, 2);
            edge_id &= 0x7fffu;
            if (edge_id >= 4096) continue;
            uint32_t w = 0;
            if (!mem.get(kAddrEdgeTable + static_cast<uint64_t>(edge_id) * 32 + 24, w)) continue;
            if ((w & 0xffffu) != inp_i) continue;
            uint32_t dst_bus = (w >> 16) & 0xffu;
            uint32_t ch = 1u + ((w >> 24) & 0x3fu);
            if (dst_bus >= bus_cnt_) continue;
            out.push_back({dst_bus, read_max_gain(sb, ch)});
        }
        return true;
    }

public:
    bool build(const GameMem& mem, uint64_t pool_base, uint32_t pool_cnt, uint32_t pool_stride,
               const uint8_t* mask, const uint8_t* kinds) {
        valid_ = false;
        if (!mem.get(kAddrAudioEngine, ae_) || ae_ < 0x10000000ULL) return false;
        if (!mem.get(ae_ + 0x14, bus_cnt_) || bus_cnt_ == 0 || bus_cnt_ > 256 ||
            !mem.get(ae_ + 0x18, outputs_) || outputs_ < 0x10000000ULL ||
            !mem.get(ae_ + 0x28, inputs_) || inputs_ < 0x10000000ULL ||
            !mem.get(ae_ + 0x1540, n_in_) || n_in_ == 0) {
            return false;
        }

        for (uint32_t i = 0; i < bus_cnt_; ++i) buses_[i].valid = false;
        node_to_in_.assign(pool_cnt, NodeInputs{});
        std::fill(std::begin(spchdsp_to_fe_), std::end(spchdsp_to_fe_), 0.0f);
        std::fill(std::begin(spchdsp_to_pos_), std::end(spchdsp_to_pos_), 0.0f);
        std::fill(std::begin(spchdsp_pos_closed_), std::end(spchdsp_pos_closed_), false);
        std::fill(std::begin(radio_lane_out_), std::end(radio_lane_out_), 0.0f);
        scannerpos_to_sfx_ = 0.0f;
        scannerpos_has_sfx_route_ = false;

        for (uint32_t i = 0; i < n_in_; ++i) {
            uint8_t tail[16]{};
            if (!mem.read(inputs_ + static_cast<uint64_t>(i) * 0x600 + 0x5f0, tail, 16)) continue;
            uint32_t out_buf = 0;
            uint16_t nidx = 0, lane = 0;
            std::memcpy(&out_buf, tail + 4, 4);
            std::memcpy(&nidx, tail + 8, 2);
            std::memcpy(&lane, tail + 10, 2);
            uint8_t flg = tail[12];
            if (nidx < pool_cnt && out_buf < 65535u && lane < 4 && (flg & 1u) == 0) {
                auto& ni = node_to_in_[nidx];
                if (ni.count < 4) {
                    ni.refs[ni.count++] = {static_cast<uint8_t>(i), static_cast<uint8_t>(lane), static_cast<uint16_t>(out_buf)};
                }
            }
        }

        std::vector<RawSend> sends;
        sends.reserve(8);
        for (uint32_t j = 0; j < pool_cnt; ++j) {
            if (!(mask[j >> 3] & (1u << (j & 7u))) || kinds[j] != 3) continue;
            if (node_to_in_[j].count == 0) continue;
            uint8_t rhead[0x50]{};
            if (!mem.read(pool_base + static_cast<uint64_t>(j) * pool_stride, rhead, sizeof(rhead))) continue;
            uint64_t vt = 0;
            std::memcpy(&vt, rhead, 8);
            if (vt != kAddrRecvVtable) continue;
            uint16_t rout_bufs[4]{};
            std::memcpy(rout_bufs, rhead + 8, 8);
            uint16_t src_bus = 0xffff;
            std::memcpy(&src_bus, rhead + 0x4a, 2);
            if (src_bus >= bus_cnt_) continue;
            const auto& sb = get_bus(mem, src_bus);
            if (!sb.valid) continue;

            int dsp_lane = spch_dsp_lane(sb.hash);
            int rad_lane = radio_ms_lane(sb.hash);
            bool from_pos = is_scanner_pos(sb.hash);
            if (dsp_lane < 0 && rad_lane < 0 && !from_pos) continue;

            for (uint8_t k = 0; k < node_to_in_[j].count; ++k) {
                const auto& ref = node_to_in_[j].refs[k];
                if (rout_bufs[ref.lane] != ref.out_buf) continue;
                if (!read_input_sends(mem, ref.inp_idx, sends)) continue;
                for (const auto& s : sends) {
                    const auto& db = get_bus(mem, s.dst_bus);
                    if (!db.valid || db.blocked) continue;
                    if (dsp_lane >= 0) {
                        if (is_scanner_fe(db.hash) || is_bed_bus(db.hash)) {
                            spchdsp_to_fe_[dsp_lane] = std::max(spchdsp_to_fe_[dsp_lane], s.gain);
                        } else if (is_scanner_pos(db.hash)) {
                            if (db.phase_closed)
                                spchdsp_pos_closed_[dsp_lane] = true;
                            else
                                spchdsp_to_pos_[dsp_lane] = std::max(spchdsp_to_pos_[dsp_lane], s.gain);
                        }
                    } else if (from_pos) {
                        if (is_sfx_mix(db.hash)) {
                            scannerpos_has_sfx_route_ = true;
                            if (!sb.phase_closed && !sb.blocked)
                                scannerpos_to_sfx_ = std::max(scannerpos_to_sfx_, s.gain);
                        }
                    } else if (rad_lane >= 0) {
                        if (!sb.phase_closed && !sb.blocked && !db.phase_closed) {
                            radio_lane_out_[rad_lane] = std::max(radio_lane_out_[rad_lane], s.gain);
                        }
                    }
                }
            }
        }

        valid_ = true;
        return true;
    }

    VoiceMixInfo query_voice(const GameMem& mem, uint32_t node_idx, const uint16_t node_out_bufs[4]) {
        VoiceMixInfo out{};
        if (!valid_ || node_idx >= node_to_in_.size()) return out;
        const auto& ni = node_to_in_[node_idx];
        if (ni.count == 0) return out;

        std::vector<RawSend> sends;
        sends.reserve(8);
        for (uint8_t k = 0; k < ni.count; ++k) {
            const auto& ref = ni.refs[k];
            if (node_out_bufs[ref.lane] != ref.out_buf) continue;
            if (!read_input_sends(mem, ref.inp_idx, sends)) continue;
            out.in_mixer = true;
            for (const auto& s : sends) {
                const auto& db = get_bus(mem, s.dst_bus);
                if (!db.valid) continue;

                if (is_scanner_fe(db.hash) || is_bed_bus(db.hash)) {
                    if (!db.blocked) {
                        out.has_fe = true;
                        out.gain_fe = std::max(out.gain_fe, s.gain);
                    }
                } else if (is_speech_bus(db.hash) || is_bandpass(db.hash)) {
                    if (!db.blocked) {
                        out.has_speech = true;
                        out.gain_speech = std::max(out.gain_speech, s.gain);
                    }
                } else if (is_scanner_pos(db.hash)) {
                    out.has_pos = true;
                    if (db.blocked || db.phase_closed) {
                        out.pos_blocked_or_closed = true;
                    } else {
                        float mult = scannerpos_has_sfx_route_ ? scannerpos_to_sfx_ : 1.0f;
                        out.gain_pos = std::max(out.gain_pos, s.gain * mult);
                    }
                } else {
                    int dl = spch_dsp_lane(db.hash);
                    if (dl >= 0 && !db.blocked) {
                        out.has_spchdsp = true;
                        out.gain_spchdsp = std::max(out.gain_spchdsp, s.gain);
                        if (spchdsp_to_fe_[dl] > 0.0f) {
                            out.has_fe = true;
                            out.gain_fe = std::max(out.gain_fe, s.gain * spchdsp_to_fe_[dl]);
                        }
                        if (spchdsp_pos_closed_[dl]) {
                            out.has_pos = true;
                            out.pos_blocked_or_closed = true;
                        }
                        if (spchdsp_to_pos_[dl] > 0.0f) {
                            out.has_pos = true;
                            float mult = scannerpos_has_sfx_route_ ? scannerpos_to_sfx_ : 1.0f;
                            out.gain_pos = std::max(out.gain_pos, s.gain * spchdsp_to_pos_[dl] * mult);
                        }
                    } else {
                        int rl = radio_dj_lane(db.hash);
                        if (rl >= 0 && !db.blocked) {
                            out.gain_radio = std::max(out.gain_radio, radio_lane_out_[rl]);
                        } else if (is_radio_bus(db.hash) && !db.blocked && !db.phase_closed) {
                            out.gain_radio = std::max(out.gain_radio, s.gain);
                        } else if (!db.blocked && s.gain > out.top_other_gain) {
                            out.top_other_gain = s.gain;
                            out.top_other_bus = db.hash;
                        }
                    }
                }
            }
        }

        if (out.has_fe && out.gain_fe >= kMinGainScannerFE) out.primary_bus = "ScannerFE";
        else if (out.has_speech && out.gain_speech > 0.0f) out.primary_bus = "Speech";
        else if (out.has_pos) out.primary_bus = "ScannerPos";
        else if (out.has_spchdsp) out.primary_bus = "SpchDsp";
        else if (out.gain_radio > 0.0f) out.primary_bus = "Radio";
        return out;
    }

    const float* radio_lane_gains() const { return radio_lane_out_; }
};

// ---- Native 4K HDR GFx Tactical Police Radio Card Bridge (CAVE_B04 + CAVE_A13 + OnAcquire chain) ----
std::string truncate_utf8(const std::string& s, size_t max_bytes) {
    if (s.size() <= max_bytes) return s;
    if (max_bytes <= 3) return s.substr(0, max_bytes);
    size_t n = max_bytes - 3;
    while (n > 0 && (static_cast<uint8_t>(s[n]) & 0xc0u) == 0x80u) --n;
    return s.substr(0, n) + "...";
}

bool is_scaleform_safe_text(const std::string& s) {
    size_t i = 0, n = s.size();
    while (i < n) {
        uint8_t b0 = static_cast<uint8_t>(s[i]);
        uint32_t cp = 0;
        size_t len = 1;
        if (b0 < 0x80u) {
            cp = b0;
        } else if ((b0 & 0xe0u) == 0xc0u && i + 1 < n) {
            cp = ((b0 & 0x1fu) << 6) | (static_cast<uint8_t>(s[i + 1]) & 0x3fu);
            len = 2;
        } else if ((b0 & 0xf0u) == 0xe0u && i + 2 < n) {
            cp = ((b0 & 0x0fu) << 12) | ((static_cast<uint8_t>(s[i + 1]) & 0x3fu) << 6) |
                 (static_cast<uint8_t>(s[i + 2]) & 0x3fu);
            len = 3;
        } else if ((b0 & 0xf8u) == 0xf0u && i + 3 < n) {
            cp = ((b0 & 0x07u) << 18) | ((static_cast<uint8_t>(s[i + 1]) & 0x3fu) << 12) |
                 ((static_cast<uint8_t>(s[i + 2]) & 0x3fu) << 6) | (static_cast<uint8_t>(s[i + 3]) & 0x3fu);
            len = 4;
        } else {
            return false;
        }
        i += len;
        bool ok = (cp <= 0x024Fu) ||
                  (cp >= 0x2000u && cp <= 0x206Fu) ||
                  (cp >= 0x3000u && cp <= 0x9FFFu) ||
                  (cp >= 0xFF00u && cp <= 0xFFEFu);
        if (!ok) return false;
    }
    return true;
}

bool is_stage_direction_cue(const Cue& c) {
    if (c.text.empty() && c.original.empty()) return true;
    if (c.text.find("纯音乐") != std::string::npos) return true;
    if (c.text.size() >= 2 && c.text.front() == '[' && c.text.back() == ']') return true;
    return false;
}

std::string html_escape(const std::string& s) {
    std::string out;
    out.reserve(s.size() + 16);
    for (char c : s) {
        if (c == '&') out += "&amp;";
        else if (c == '<') out += "&lt;";
        else if (c == '>') out += "&gt;";
        else out.push_back(c);
    }
    return out;
}

// ---- Localized In-Game Station Name Lookup (via GTA VI text_store Swiss tables, cached per hash) ----
class StationNameCache {
    std::unordered_map<uint32_t, std::string> cache_;

    static std::string probe_text_store(const GameMem& mem, uint32_t hash) {
        if (hash == 0) return {};
        uint32_t count = 0, stride = 0;
        uint64_t pool = 0, bitmap = 0;
        if (!mem.get(kAddrTextStoreCnt, count) || !mem.get(kAddrTextStoreStrd, stride) ||
            !mem.get(kAddrTextStorePool, pool) || !mem.get(kAddrTextStoreBmp, bitmap))
            return {};
        if (!count || count > 65536u || !stride || stride >= 0x1000u ||
            pool < 0x10000000ULL || bitmap < 0x10000000ULL)
            return {};

        std::vector<uint8_t> bits((count + 7u) / 8u, 0);
        if (!mem.read(bitmap, bits.data(), bits.size())) return {};

        const uint8_t h7 = static_cast<uint8_t>(hash & 0x7Fu);
        uint8_t grp[0x110]{};
        for (uint32_t idx = 0; idx < count; ++idx) {
            if (!((bits[idx >> 3] >> (idx & 7u)) & 1u)) continue;
            uint64_t store = 0, table = 0, groups = 0;
            uint32_t gcnt = 0;
            if (!mem.get(pool + static_cast<uint64_t>(idx) * stride, store) || store < 0x10000000ULL) continue;
            if (!mem.get(store, table) || table < 0x10000000ULL) continue;
            if (!mem.get(table, gcnt) || !gcnt || gcnt > 0x10000u || (gcnt & (gcnt - 1u)) != 0) continue;
            if (!mem.get(table + 8, groups) || groups < 0x10000000ULL) continue;

            uint32_t g = (hash >> 7) & (gcnt - 1u);
            for (uint32_t probes = 0; probes < gcnt; ++probes, g = (g + 1u) & (gcnt - 1u)) {
                if (!mem.read(groups + static_cast<uint64_t>(g) * 0x110ULL, grp, sizeof(grp))) break;
                bool empty = false, hit = false;
                for (int i = 0; i < 16; ++i) {
                    if (grp[i] & 0x80u) empty = true;
                    uint32_t key = 0;
                    std::memcpy(&key, grp + 0x10 + i * 16, 4);
                    if (grp[i] != h7 || key != hash) continue;
                    hit = true;
                    uint64_t obj = 0;
                    std::memcpy(&obj, grp + 0x10 + i * 16 + 8, 8);
                    if (obj < 0x10000000ULL) continue;
                    uint64_t vt = 0, str_ptr = 0;
                    if (!mem.get(obj, vt) || vt != kAddrTextObjVtable) continue;
                    if (!mem.get(obj + 8, str_ptr) || str_ptr < 0x10000000ULL) continue;
                    char buf[128]{};
                    if (!mem.read(str_ptr, buf, sizeof(buf) - 1)) continue;
                    std::string s(buf);
                    size_t nl = s.find("~n~");
                    if (nl != std::string::npos) s.resize(nl);
                    // Strip RAGE GXT2 inline markup tags such as ~fo|FontName=$font7~ ... ~fo~
                    std::string clean;
                    clean.reserve(s.size());
                    for (size_t k = 0; k < s.size();) {
                        if (s[k] == '~') {
                            size_t end = s.find('~', k + 1);
                            if (end != std::string::npos) {
                                k = end + 1;
                                continue;
                            }
                        }
                        clean.push_back(s[k++]);
                    }
                    while (!clean.empty() && (clean.back() == ' ' || clean.back() == '\r' || clean.back() == '\n')) clean.pop_back();
                    size_t lead = 0;
                    while (lead < clean.size() && clean[lead] == ' ') ++lead;
                    if (lead > 0) clean.erase(0, lead);
                    if (!clean.empty() && is_scaleform_safe_text(clean)) return clean;
                }
                if (hit || empty) break;
            }
        }
        return {};
    }

public:
    std::string resolve(const GameMem& mem, uint32_t station_hash) {
        if (station_hash == 0) return {};
        auto it = cache_.find(station_hash);
        if (it != cache_.end()) return it->second;
        std::string name = probe_text_store(mem, station_hash);
        cache_[station_hash] = name;
        if (!name.empty()) {
            logf("STATION 0x%08x -> %s", station_hash, name.c_str());
        }
        return name;
    }
};

struct PoliceCardEntry {
    uint64_t uid = 0;
    std::string tag;
    std::string text;
    std::string tag_hex;
    uint32_t bar_rgb = 0x38BDF8u;
    int urgency = 1; // 1 = normal/cyan, 2 = amber support, 3 = red roadblock/officer down/military
    uint64_t expire_ms = 0;
};

struct LyricCueInput {
    bool active = false;
    size_t cue_idx = static_cast<size_t>(-1);
    std::string zh;
    std::string en;
};

class PoliceCardBridge {
    static constexpr uint32_t kLyricScrollMs  = 280u;
    static constexpr uint32_t kSongFadeOutMs  = 500u;
    static constexpr uint32_t kBannerFadeInMs = 380u;
    static constexpr float kClipX = 2480.0f;
    static constexpr float kClipY = 824.0f;
    static constexpr float kClipW = 1284.0f;
    static constexpr float kClipH = 620.0f;
    static constexpr float kLyrW  = 1280.0f;
    static constexpr float kCurAnchorY = 112.0f;
    static constexpr float kBannerX = 2480.0f;
    static constexpr float kBannerY = 736.0f;

    struct LyricPoolSlot {
        int slot_idx = 0; // VH_LYRIC_SLOT_MIN..VH_LYRIC_SLOT_MAX (3..7)
        uint32_t track_id = 0;
        size_t cue_idx = static_cast<size_t>(-1);
        int role = -1; // -1=free, 0=exiting, 1=prev, 2=cur, 3=nxt
        uint32_t html_seq = 0;
        uint32_t anim_seq = 0;
        float est_h = 68.0f;
        float target_y = 0.0f;
        float target_a = 0.0f;
        uint64_t free_after_ms = 0;
        std::string last_html;
    };

    static constexpr int kTacticalSlot = 9; // Tactical status pill (bg_rect=6, bar_rect=7)
    static constexpr uint32_t kPoliceSlideMs = 260u;
    static constexpr uint32_t kPoliceFadeMs  = 400u;

    GameMem& mem_;
    const ViceConfig& cfg_;
    uint64_t hud_obj_ = 0;
    uint64_t orig_acq_ = 0;
    uint32_t rev_ = 0;
    uint32_t last_ticks_ = 0;
    uint64_t last_tick_ok_ms_ = 0;
    bool cur_master_vis_ = false;
    bool dirty_ = false;

    VhMailbox shadow_mb_{};
    std::deque<PoliceCardEntry> entries_;
    uint64_t next_police_uid_ = 1;
    uint64_t police_slot_uid_[3] = {0, 0, 0};
    uint64_t police_fade_until_[3] = {0, 0, 0};
    std::string police_last_html_[3];
    float police_h_[3] = {44.0f, 44.0f, 44.0f};

    // v0.7.0 Tactical Status Pill state (slot 9)
    PoliceTacticalKind tactical_kind_ = PoliceTacticalKind::None;
    uint32_t tactical_bar_rgb_ = 0xE2E8F0u;
    std::string tactical_html_;
    bool tactical_visible_ = false;
    bool tactical_breathing_ = false;
    bool tactical_breath_high_ = true;
    uint64_t tactical_breath_next_ms_ = 0;
    uint64_t tactical_expire_ms_ = 0;
    uint64_t tactical_fade_until_ms_ = 0;

    std::array<LyricPoolSlot, 5> pool_{};
    uint32_t active_track_id_ = 0;
    size_t last_prev_idx_ = static_cast<size_t>(-1);
    size_t last_cur_idx_  = static_cast<size_t>(-1);
    size_t last_nxt_idx_  = static_cast<size_t>(-1);
    uint64_t last_vocal_ms_ = 0;

    // Song / Artist / Station banner state (slot VH_BANNER_SLOT = 8)
    std::string banner_title_;
    std::string banner_artist_;
    std::string banner_station_;
    bool banner_visible_ = false;
    bool banner_interlude_mode_ = false;
    uint64_t banner_hide_at_ms_ = 0;

    // In-game native GFx settings menu state (reuses existing 12 text + 8 rect slots, 0 B added to card_stub.c)
    bool menu_mode_ = false;
    std::array<std::string, VH_MAX_TEXTS> menu_last_html_{};

    uint64_t find_hud() const {
        uint64_t lst = 0;
        if (!mem_.get(kAddrHudList, lst) || lst < 0x400000ULL) return 0;
        uint32_t cnt = 0;
        uint64_t ent_arr = 0;
        if (!mem_.get(lst + 0x1c, cnt) || cnt == 0 || !mem_.get(lst + 0x20, ent_arr) || ent_arr < 0x400000ULL)
            return 0;
        uint32_t best = 0;
        uint64_t hud = 0;
        for (uint32_t i = 0; i < cnt && i < 64; ++i) {
            uint64_t ent = 0;
            if (!mem_.get(ent_arr + static_cast<uint64_t>(i) * 8, ent) || ent < 0x400000ULL) continue;
            uint64_t obj = 0;
            if (!mem_.get(ent + 0x1348, obj) || obj < 0x400000ULL) continue;
            uint64_t desc = 0, info = 0, nptr = 0;
            if (!mem_.get(obj + 0xc0, desc) || desc < 0x400000ULL) continue;
            if (!mem_.get(desc + 0x48, info) || info < 0x400000ULL) continue;
            if (!mem_.get(info + 0x68, nptr) || nptr < 0x400000ULL) continue;
            char nm[128]{};
            if (!mem_.read(nptr, nm, sizeof(nm) - 1)) continue;
            if (!std::strstr(nm, ",824569,")) continue;
            uint32_t score = 0;
            uint64_t p58 = 0, pd8 = 0, p = 0;
            if (mem_.get(desc + 0x58, p58) && p58 >= 0x400000ULL &&
                mem_.get(p58 + 0xd8, pd8) && pd8 >= 0x400000ULL &&
                mem_.get(pd8, p) && p >= 0x400000ULL) {
                mem_.get(p + 0xe0, score);
            }
            if (score >= best) {
                best = score;
                hud = obj;
            }
        }
        return best >= 10 ? hud : 0;
    }

    static void copy_cstr(char* dst, size_t cap, const std::string& src) {
        size_t n = std::min(src.size(), cap - 1);
        if (n < src.size()) {
            while (n > 0 && (static_cast<uint8_t>(src[n]) & 0xc0u) == 0x80u) --n;
        }
        std::memcpy(dst, src.data(), n);
        dst[n] = '\0';
    }

    static float estimate_lyric_height(const std::string& zh, const std::string& en, int zh_sz, int en_sz) {
        float h = 0.0f;
        if (!zh.empty()) {
            size_t chars = 0;
            for (unsigned char c : zh) if ((c & 0xc0u) != 0x80u) ++chars;
            int lines = std::max(1, static_cast<int>((chars * static_cast<size_t>(zh_sz) + 1150) / 1200));
            h += static_cast<float>(lines) * (static_cast<float>(zh_sz) * 1.28f);
        }
        if (!en.empty() && en != zh && is_scaleform_safe_text(en)) {
            int lines = std::max(1, static_cast<int>((en.size() * static_cast<size_t>(en_sz) * 6 / 10 + 1150) / 1200));
            h += static_cast<float>(lines) * (static_cast<float>(en_sz) * 1.25f) + 4.0f;
        }
        return std::max(h, 34.0f);
    }

    static float estimate_police_height(const std::string& tag, const std::string& text) {
        size_t chars = 0;
        for (unsigned char c : tag) if ((c & 0xc0u) != 0x80u) ++chars;
        for (unsigned char c : text) if ((c & 0xc0u) != 0x80u) ++chars;
        chars += 2;
        int lines = std::max(1, static_cast<int>((chars * 29 + 680) / 700));
        return static_cast<float>(lines) * 38.0f;
    }

    static std::string format_lyric_html(const std::string& zh, const std::string& en,
                                         int zh_sz, int en_sz, bool bold,
                                         const char* zh_col, const char* en_col) {
        if (zh.empty() && en.empty()) return {};
        bool show_en = !en.empty() && en != zh && is_scaleform_safe_text(en);
        std::string safe_zh = truncate_utf8(zh, show_en ? 140 : 240);
        std::string safe_en = show_en ? truncate_utf8(en, 115) : std::string{};
        std::string out = "<p align=\"right\">";
        if (!safe_zh.empty()) {
            out += std::string("<font face=\"") + (bold ? "$font1" : "$font0") + "\" size=\"" +
                   std::to_string(zh_sz) + "\" color=\"" + zh_col + "\">";
            if (bold) out += "<b>";
            out += html_escape(safe_zh);
            if (bold) out += "</b>";
            out += "</font>";
            if (!safe_en.empty()) {
                out += "<br/><font face=\"$font0\" size=\"" + std::to_string(en_sz) +
                       "\" color=\"" + en_col + "\">" + html_escape(safe_en) + "</font>";
            }
        } else if (is_scaleform_safe_text(en)) {
            out += "<font face=\"$font0\" size=\"" + std::to_string(zh_sz - 2) +
                   "\" color=\"" + zh_col + "\">" + html_escape(truncate_utf8(en, 240)) + "</font>";
        } else {
            return {};
        }
        out += "</p>";
        return out;
    }

    static int scale_sz(int base, float s) {
        return std::clamp(static_cast<int>(std::lround(static_cast<float>(base) * s)), 12, 96);
    }

    float lyric_anchor_y() const {
        return kCurAnchorY * std::min(cfg_.lyrics_font_scale, 1.8f);
    }

    float police_strip_w() const {
        return std::min(1500.0f, 728.0f * std::max(1.0f, cfg_.police_font_scale));
    }

    std::string format_banner_html() const {
        if (banner_title_.empty() && banner_artist_.empty() && banner_station_.empty()) return {};
        int t_sz = scale_sz(26, cfg_.lyrics_font_scale);
        int s_sz = scale_sz(20, cfg_.lyrics_font_scale);
        std::string out = "<p align=\"right\">";
        if (!banner_title_.empty()) {
            out += "<font face=\"$font1\" size=\"" + std::to_string(t_sz) + "\" color=\"#FFFFFF\"><b>" +
                   html_escape(truncate_utf8(banner_title_, 72)) + "</b></font>";
        }
        std::string sub;
        if (!banner_artist_.empty()) sub += html_escape(truncate_utf8(banner_artist_, 64));
        if (!banner_station_.empty()) {
            if (!sub.empty()) sub += "  <font color=\"#38BDF8\">·</font>  ";
            sub += "<font color=\"#38BDF8\">" + html_escape(truncate_utf8(banner_station_, 48)) + "</font>";
        }
        if (!sub.empty()) {
            if (!banner_title_.empty()) out += "<br/>";
            out += "<font face=\"$font0\" size=\"" + std::to_string(s_sz) + "\" color=\"#CBD5E1\">" + sub + "</font>";
        }
        out += "</p>";
        return out;
    }

    void poll_measured_heights() {
        if (!installed) return;
        bool need_reflow = false;
        // Check police rows 0..2
        for (int i = 0; i < 3; ++i) {
            auto& s = shadow_mb_.texts[i];
            if ((s.flags & VH_TF_VISIBLE) && s.html_seq > s.measured_seq) {
                uint64_t base = kCardMboxAddr + offsetof(VhMailbox, texts) + static_cast<uint64_t>(i) * sizeof(VhTextSlot);
                uint32_t mseq = 0;
                float mh = 0.0f;
                if (mem_.get(base + offsetof(VhTextSlot, measured_seq), mseq) && mseq == s.html_seq &&
                    mem_.get(base + offsetof(VhTextSlot, measured_h), mh) && mh > 8.0f && mh < 380.0f) {
                    s.measured_seq = mseq;
                    s.measured_h = mh;
                    if (std::fabs(mh - police_h_[i]) > 3.0f) {
                        police_h_[i] = mh;
                        dirty_ = true;
                    }
                }
            }
        }
        // Check lyric pool slots 3..7
        for (int p = 0; p < 5; ++p) {
            auto& ps = pool_[p];
            if (ps.role < 1) continue;
            auto& s = shadow_mb_.texts[ps.slot_idx];
            if (s.html_seq > s.measured_seq) {
                uint64_t base = kCardMboxAddr + offsetof(VhMailbox, texts) + static_cast<uint64_t>(ps.slot_idx) * sizeof(VhTextSlot);
                uint32_t mseq = 0;
                float mh = 0.0f;
                if (mem_.get(base + offsetof(VhTextSlot, measured_seq), mseq) && mseq == s.html_seq &&
                    mem_.get(base + offsetof(VhTextSlot, measured_h), mh) && mh > 8.0f && mh < 380.0f) {
                    s.measured_seq = mseq;
                    s.measured_h = mh;
                    if (std::fabs(mh - ps.est_h) > 4.0f) {
                        ps.est_h = mh;
                        need_reflow = true;
                    }
                }
            }
        }
        if (need_reflow) reflow_lyric_targets(160u);
    }

    void reflow_lyric_targets(uint32_t dur_ms) {
        int prev_p = -1, cur_p = -1, nxt_p = -1;
        for (int p = 0; p < 5; ++p) {
            if (pool_[p].role == 1) prev_p = p;
            else if (pool_[p].role == 2) cur_p = p;
            else if (pool_[p].role == 3) nxt_p = p;
        }
        float cur_h = (cur_p >= 0) ? pool_[cur_p].est_h : (68.0f * cfg_.lyrics_font_scale);
        float y_cur = lyric_anchor_y();
        float gap_prev = 22.0f * cfg_.lyrics_font_scale;
        float gap_nxt  = 24.0f * cfg_.lyrics_font_scale;
        if (prev_p >= 0) {
            float y_prev = y_cur - pool_[prev_p].est_h - gap_prev;
            if (std::fabs(y_prev - pool_[prev_p].target_y) > 2.0f) {
                pool_[prev_p].target_y = y_prev;
                auto& s = shadow_mb_.texts[pool_[prev_p].slot_idx];
                s.flags &= ~VH_TF_FROM_EXPLICIT;
                s.y = y_prev;
                s.anim_dur_ms = dur_ms;
                s.anim_seq = ++pool_[prev_p].anim_seq;
                dirty_ = true;
            }
        }
        if (nxt_p >= 0) {
            float y_nxt = (cur_p >= 0) ? (y_cur + cur_h + gap_nxt) : y_cur;
            if (std::fabs(y_nxt - pool_[nxt_p].target_y) > 2.0f) {
                pool_[nxt_p].target_y = y_nxt;
                auto& s = shadow_mb_.texts[pool_[nxt_p].slot_idx];
                s.flags &= ~VH_TF_FROM_EXPLICIT;
                s.y = y_nxt;
                s.anim_dur_ms = dur_ms;
                s.anim_seq = ++pool_[nxt_p].anim_seq;
                dirty_ = true;
            }
        }
    }

    void reset_pool_slots() {
        for (int p = 0; p < 5; ++p) {
            pool_[p] = LyricPoolSlot{};
            pool_[p].slot_idx = VH_LYRIC_SLOT_MIN + p;
        }
        active_track_id_ = 0;
        last_prev_idx_ = static_cast<size_t>(-1);
        last_cur_idx_  = static_cast<size_t>(-1);
        last_nxt_idx_  = static_cast<size_t>(-1);
    }

public:
    bool installed = false;
    explicit PoliceCardBridge(GameMem& m, const ViceConfig& cfg) : mem_(m), cfg_(cfg) {
        reset_pool_slots();
    }

    bool install() {
        uint32_t gt_chk = 0;
        if (kill(mem_.pid, 0) != 0 || !mem_.get(kAddrGameTimeMs, gt_chk)) return false;
        hud_obj_ = find_hud();
        if (!hud_obj_) {
            logf("PoliceCard: HUD movie not found yet (will use bottom bar fallback)");
            return false;
        }
        uint8_t b04[8]{};
        if (!mem_.read(kCardCaveAddr, b04, 8)) return false;
        uint64_t new_magic = 0, old_magic = 0;
        mem_.get(kCardMboxAddr, new_magic);
        if (g_gp->old_state_addr) mem_.get(g_gp->old_state_addr, old_magic); // v0.5.3 CardState magic location
        bool b04_orig = (std::memcmp(b04, kOrigCaveB04, 8) == 0);
        bool b04_ours = (std::memcmp(b04, kCardStubBytes, 8) == 0) ||
                        new_magic == VH_MBOX_MAGIC ||
                        old_magic == 0x5648434152443031ULL ||
                        old_magic == 0x5648434152443032ULL ||
                        old_magic == 0x5648434152443033ULL;
        if (!b04_orig && !b04_ours) {
            logf("PoliceCard: card cave occupied by another mod!");
            return false;
        }

        uint64_t cur_acq = 0;
        if (!mem_.get(kAddrAcqSlot, cur_acq) || cur_acq < 0x400000ULL) return false;
        bool was_v060 = false;
        if (cur_acq == kCardCaveAddr) {
            if (new_magic == VH_MBOX_MAGIC &&
                mem_.get(kCardMboxAddr + offsetof(VhMailbox, orig_acq), orig_acq_) &&
                orig_acq_ >= 0x400000ULL) {
                was_v060 = true;
            } else if (!g_gp->old_mbox_addr || !mem_.get(g_gp->old_mbox_addr + 8, orig_acq_) || orig_acq_ < 0x400000ULL) {
                return false;
            }
        } else {
            orig_acq_ = cur_acq;
        }

        // Protect card cave (RX/RW for write) & AcqSlot
        if (kernel_set_vmem_protection(mem_.pid, static_cast<intptr_t>(kCardCaveAddr & ~0x3fffULL), 0x8000, 7) != 0 ||
            kernel_set_vmem_protection(mem_.pid, static_cast<intptr_t>(kAddrAcqSlot  & ~0x3fffULL), 0x4000, 7) != 0) {
            logf("PoliceCard: vmem_protection failed");
            return false;
        }

        // Seamless hot-upgrade / re-run: hide existing widgets cleanly before unhooking
        if (cur_acq == kCardCaveAddr) {
            if (was_v060) {
                uint32_t z = 0, r = 0;
                mem_.get(kCardMboxAddr + offsetof(VhMailbox, revision), r);
                ++r;
                mem_.put(kCardMboxAddr + offsetof(VhMailbox, master_visible), z);
                mem_.put(kCardMboxAddr + offsetof(VhMailbox, revision), r);
            } else if (g_gp->old_mbox_addr) {
                uint32_t z = 0, r = 0;
                mem_.get(g_gp->old_mbox_addr + 0x10, r);
                ++r;
                mem_.put(g_gp->old_mbox_addr + 0x20, z);
                mem_.put(g_gp->old_mbox_addr + 0x28, z);
                mem_.put(g_gp->old_mbox_addr + 0x10, r);
            }
            usleep(60000);
            mem_.put(kAddrAcqSlot, orig_acq_);
            usleep(40000);
        }

        // Initialize fresh 16 KiB RW mailbox & 16 KiB RW state in BSS_MODLOADER_ARENA tail
        std::memset(&shadow_mb_, 0, sizeof(shadow_mb_));
        shadow_mb_.magic = VH_MBOX_MAGIC;
        shadow_mb_.hud_obj = hud_obj_;
        shadow_mb_.orig_acq = orig_acq_;
        shadow_mb_.revision = 1;
        shadow_mb_.applied_rev = 0;
        shadow_mb_.master_visible = 0;
        shadow_mb_.embed_fonts = 1;
        shadow_mb_.clip_seq = 1;
        shadow_mb_.clip_x = cfg_.lyrics_x;
        shadow_mb_.clip_y = cfg_.lyrics_y;
        shadow_mb_.clip_w = kClipW;
        shadow_mb_.clip_h = kClipH;
        for (int i = 0; i < VH_MAX_TEXTS; ++i) {
            shadow_mb_.texts[i].bg_rect_idx = -1;
            shadow_mb_.texts[i].bar_rect_idx = -1;
            shadow_mb_.texts[i].shadow_dx = 2.5f;
            shadow_mb_.texts[i].shadow_dy = 2.5f;
            shadow_mb_.texts[i].shadow_alpha_mul = 0.88f;
        }
        // Mark rects 0..5 as owned by police strips (slots 0..2), rects 6..7 by tactical pill (slot 9)
        for (int i = 0; i < 8; ++i) {
            shadow_mb_.rects[i].flags = VH_RF_OWNED_BY_TEXT;
        }
        for (int i = 0; i < 3; ++i) {
            shadow_mb_.texts[i].bg_rect_idx = static_cast<int16_t>(i);
            shadow_mb_.texts[i].bar_rect_idx = static_cast<int16_t>(3 + i);
            police_last_html_[i].clear();
            police_slot_uid_[i] = 0;
            police_fade_until_[i] = 0;
            police_h_[i] = 44.0f;
        }
        shadow_mb_.texts[kTacticalSlot].bg_rect_idx = 6;
        shadow_mb_.texts[kTacticalSlot].bar_rect_idx = 7;
        tactical_kind_ = PoliceTacticalKind::None;
        tactical_visible_ = false;
        tactical_breathing_ = false;
        tactical_fade_until_ms_ = 0;
        tactical_html_.clear();
        reset_pool_slots();
        banner_visible_ = false;
        banner_interlude_mode_ = false;
        banner_hide_at_ms_ = 0;

        // Zero state header (magic = 0 forces fresh GFx widget init on first tick)
        uint8_t state_zeros[256]{};
        if (!mem_.write(kCardStateAddr, state_zeros, sizeof(state_zeros))) {
            logf("PoliceCard: failed to fault/write RW state at 0x%llx",
                 static_cast<unsigned long long>(kCardStateAddr));
            return false;
        }
        if (!mem_.write(kCardMboxAddr, &shadow_mb_, sizeof(shadow_mb_))) {
            logf("PoliceCard: failed to fault/write RW mailbox at 0x%llx",
                 static_cast<unsigned long long>(kCardMboxAddr));
            return false;
        }
        uint64_t verify_magic = 0;
        if (!mem_.get(kCardMboxAddr, verify_magic) || verify_magic != VH_MBOX_MAGIC) {
            logf("PoliceCard: RW mailbox readback failed (got 0x%llx)",
                 static_cast<unsigned long long>(verify_magic));
            return false;
        }
        if (!mem_.write(kCardCaveAddr, kCardStubBytes, g_gp->card_stub_size)) return false;
        if (!mem_.put(kAddrAcqSlot, kCardCaveAddr)) return false;

        rev_ = 1;
        last_ticks_ = 0;
        last_tick_ok_ms_ = mono_ms();
        cur_master_vis_ = false;
        dirty_ = false;
        installed = true;
        logf("PoliceCard v0.10.2 [%s]: Installed GFx Microkernel (%zu B) @ 0x%llx mode=%s RW MBOX=0x%llx HUD=0x%llx",
             g_gp->version_name,
             g_gp->card_stub_size,
             static_cast<unsigned long long>(kCardCaveAddr),
             cfg_.police_tactical ? "tactical" : "basic",
             static_cast<unsigned long long>(kCardMboxAddr),
             static_cast<unsigned long long>(hud_obj_));
        return true;
    }

    void check_hud_health(uint64_t now) {
        if (!installed) return;
        uint32_t t = 0;
        if (!mem_.get(kCardMboxAddr + offsetof(VhMailbox, ticks), t)) return;
        if (t != last_ticks_) {
            last_ticks_ = t;
            last_tick_ok_ms_ = now;
            return;
        }
        if (now - last_tick_ok_ms_ < 3000ULL) return;
        last_tick_ok_ms_ = now;
        uint64_t new_hud = find_hud();
        if (new_hud != 0 && new_hud != hud_obj_) {
            logf("PoliceCard: HUD movie reloaded 0x%llx -> 0x%llx, re-binding",
                 static_cast<unsigned long long>(hud_obj_),
                 static_cast<unsigned long long>(new_hud));
            hud_obj_ = new_hud;
            shadow_mb_.hud_obj = hud_obj_;
            mem_.put(kCardMboxAddr + offsetof(VhMailbox, hud_obj), hud_obj_);
            dirty_ = true;
        }
    }

    void uninstall() {
        if (!installed) return;
        ++rev_;
        uint32_t z = 0;
        mem_.put(kCardMboxAddr + offsetof(VhMailbox, master_visible), z);
        mem_.put(kCardMboxAddr + offsetof(VhMailbox, revision), rev_);
        for (int i = 0; i < 30; ++i) {
            uint32_t app = 0;
            if (mem_.get(kCardMboxAddr + offsetof(VhMailbox, applied_rev), app) && app == rev_) break;
            usleep(5000);
        }
        uint64_t cur_acq = 0;
        if (mem_.get(kAddrAcqSlot, cur_acq) && cur_acq == kCardCaveAddr) {
            mem_.put(kAddrAcqSlot, orig_acq_);
            usleep(40000);
            logf("PoliceCard: Hid all GFx widgets & restored [0x%llx] = 0x%llx",
                 static_cast<unsigned long long>(kAddrAcqSlot),
                 static_cast<unsigned long long>(orig_acq_));
        } else {
            uint64_t zero_hud = 0;
            mem_.put(kCardMboxAddr + offsetof(VhMailbox, hud_obj), zero_hud);
            usleep(20000);
            logf("PoliceCard: Hid all GFx widgets & kept pass-through trampoline (another mod chained at 0x%llx)",
                 static_cast<unsigned long long>(cur_acq));
        }
        installed = false;
    }

    void on_config_reloaded(uint64_t now) {
        if (!installed) return;
        float clip_h = std::clamp(kClipH * std::max(1.0f, cfg_.lyrics_font_scale * 0.85f), kClipH, 1100.0f);
        if (std::fabs(shadow_mb_.clip_x - cfg_.lyrics_x) > 0.5f ||
            std::fabs(shadow_mb_.clip_y - cfg_.lyrics_y) > 0.5f ||
            std::fabs(shadow_mb_.clip_h - clip_h) > 0.5f) {
            shadow_mb_.clip_x = cfg_.lyrics_x;
            shadow_mb_.clip_y = cfg_.lyrics_y;
            shadow_mb_.clip_h = clip_h;
            shadow_mb_.clip_seq = shadow_mb_.clip_seq + 1u;
        }
        // Force police strips & tactical pill to re-render with updated scale / position / alpha / mode
        for (int i = 0; i < 3; ++i) police_last_html_[i].clear();
        if (!cfg_.police_tactical && tactical_visible_) {
            shadow_mb_.texts[kTacticalSlot].flags = 0;
            tactical_visible_ = false;
            tactical_breathing_ = false;
            tactical_fade_until_ms_ = 0;
        }
        tactical_html_.clear();
        // Force lyrics & banner to re-render or hide immediately
        if (!cfg_.lyrics_enabled) {
            fade_out_lyrics(200u, now);
            hide_banner_smooth(200u);
        } else {
            if (banner_visible_) {
                show_banner(banner_interlude_mode_ ? 0.62f : 0.94f, false, banner_hide_at_ms_);
            }
            last_prev_idx_ = static_cast<size_t>(-1);
            last_cur_idx_  = static_cast<size_t>(-1);
            last_nxt_idx_  = static_cast<size_t>(-1);
            for (int p = 0; p < 5; ++p) pool_[p].last_html.clear();
        }
        dirty_ = true;
    }

    void push_entry(const std::string& tag, const std::string& text, uint32_t bar_rgb,
                    const std::string& tag_hex, int urgency, uint32_t hold_ms, uint64_t now) {
        uint64_t exp = now + hold_ms;
        for (auto& e : entries_) {
            if (e.tag == tag && e.text == text) {
                e.expire_ms = std::max(e.expire_ms, exp);
                return;
            }
        }
        entries_.push_front({next_police_uid_++, tag, text, tag_hex, bar_rgb, urgency, exp});
        if (entries_.size() > 3) entries_.pop_back();
        dirty_ = true;
    }

    void apply_tactical_event(const PoliceTacticalUpdate& ev, uint64_t now) {
        if (!cfg_.police_tactical) return;
        if (ev.clear_all) {
            if (tactical_visible_) {
                auto& s = shadow_mb_.texts[kTacticalSlot];
                s.flags = VH_TF_VISIBLE | VH_TF_HUG_STRIP | VH_TF_FADE_HIDE;
                s.alpha = 0.0f;
                s.anim_dur_ms = cfg_.reduced_motion ? 180u : kPoliceFadeMs;
                s.anim_seq++;
                tactical_visible_ = false;
                tactical_breathing_ = false;
                tactical_fade_until_ms_ = now + s.anim_dur_ms + 80u;
                dirty_ = true;
            }
            return;
        }
        if (!ev.status_title || !ev.status_detail) return;

        int pill_sz = scale_sz(25, cfg_.police_font_scale);
        std::string html = "<p align=\"left\"><font face=\"$font1\" size=\"" + std::to_string(pill_sz) + "\" color=\"" +
                           std::string(ev.tag_hex) + "\"><b>" + html_escape(ev.status_title) +
                           "</b></font><font face=\"$font0\" size=\"" + std::to_string(pill_sz) + "\" color=\"#E5E7EB\">  ·  " +
                           html_escape(ev.status_detail) + "</font></p>";
        auto& s = shadow_mb_.texts[kTacticalSlot];
        bool fresh = (!tactical_visible_ || html != tactical_html_);
        if (html != tactical_html_) {
            copy_cstr(s.html, sizeof(s.html), html);
            s.html_seq++;
            tactical_html_ = html;
        }
        s.x = cfg_.police_x;
        s.y = cfg_.police_y - 58.0f * cfg_.police_font_scale;
        s.w = police_strip_w();
        s.alpha = 0.96f;
        s.bg_alpha = std::min(cfg_.police_bg_alpha + 0.08f, 0.75f);
        s.bar_alpha = 0.96f;
        s.bar_rgb = ev.bar_rgb;
        if (fresh) {
            s.flags = VH_TF_VISIBLE | VH_TF_HUG_STRIP | (cfg_.reduced_motion ? 0u : VH_TF_FROM_EXPLICIT);
            s.from_x = cfg_.police_x - 36.0f;
            s.from_y = s.y;
            s.from_alpha = 0.0f;
            s.anim_dur_ms = cfg_.reduced_motion ? 0u : kPoliceSlideMs;
            s.anim_seq++;
        }
        tactical_kind_ = ev.kind;
        tactical_bar_rgb_ = ev.bar_rgb;
        tactical_visible_ = true;
        tactical_breathing_ = ev.breathing && !cfg_.reduced_motion;
        tactical_breath_high_ = true;
        tactical_breath_next_ms_ = now + 750ULL;
        tactical_expire_ms_ = now + ev.hold_ms;
        tactical_fade_until_ms_ = 0;
        dirty_ = true;
    }

    void on_song_start(uint32_t track_id, const std::string& title, const std::string& artist,
                       const std::string& station, uint64_t now) {
        // Fade out any previous track's remaining lyric slots cleanly
        if (active_track_id_ != 0 && active_track_id_ != track_id) {
            fade_out_lyrics(320u, now);
        }
        active_track_id_ = track_id;
        last_prev_idx_ = static_cast<size_t>(-1);
        last_cur_idx_  = static_cast<size_t>(-1);
        last_nxt_idx_  = static_cast<size_t>(-1);
        last_vocal_ms_ = now;

        banner_title_ = title;
        banner_artist_ = artist;
        banner_station_ = station;
        if (cfg_.lyrics_enabled && cfg_.lyrics_banner) {
            show_banner(0.94f, !cfg_.reduced_motion, now + 6500ULL);
        }
    }

    void show_banner(float target_alpha, bool slide_in, uint64_t hide_at_ms) {
        std::string html = format_banner_html();
        auto& b = shadow_mb_.texts[VH_BANNER_SLOT];
        if (html.empty()) {
            b.flags = 0;
            banner_visible_ = false;
            return;
        }
        copy_cstr(b.html, sizeof(b.html), html);
        b.html_seq++;
        b.flags = VH_TF_VISIBLE | VH_TF_SHADOW | (slide_in ? VH_TF_FROM_EXPLICIT : 0u);
        b.x = cfg_.lyrics_x;
        b.y = cfg_.lyrics_y - 88.0f * std::min(cfg_.lyrics_font_scale, 1.8f);
        b.w = kLyrW;
        b.alpha = target_alpha;
        b.from_x = cfg_.lyrics_x;
        b.from_y = slide_in ? (b.y + 14.0f) : b.y;
        b.from_alpha = slide_in ? 0.0f : b.alpha;
        b.anim_dur_ms = cfg_.reduced_motion ? 180u : kBannerFadeInMs;
        b.anim_seq++;
        banner_visible_ = true;
        banner_interlude_mode_ = (hide_at_ms == 0);
        banner_hide_at_ms_ = hide_at_ms;
        dirty_ = true;
    }

    void hide_banner_smooth(uint32_t dur_ms) {
        if (!banner_visible_) return;
        auto& b = shadow_mb_.texts[VH_BANNER_SLOT];
        b.flags = VH_TF_VISIBLE | VH_TF_SHADOW | VH_TF_FADE_HIDE;
        b.alpha = 0.0f;
        b.anim_dur_ms = dur_ms;
        b.anim_seq++;
        banner_visible_ = false;
        banner_interlude_mode_ = false;
        banner_hide_at_ms_ = 0;
        dirty_ = true;
    }

    void fade_out_lyrics(uint32_t dur_ms, uint64_t now) {
        for (int p = 0; p < 5; ++p) {
            if (pool_[p].role >= 1) {
                auto& s = shadow_mb_.texts[pool_[p].slot_idx];
                s.flags = VH_TF_VISIBLE | VH_TF_SHADOW | VH_TF_FADE_HIDE;
                s.alpha = 0.0f;
                s.anim_dur_ms = dur_ms;
                s.anim_seq = ++pool_[p].anim_seq;
                pool_[p].role = 0;
                pool_[p].target_a = 0.0f;
                pool_[p].free_after_ms = now + dur_ms + 80u;
                dirty_ = true;
            }
        }
        last_prev_idx_ = static_cast<size_t>(-1);
        last_cur_idx_  = static_cast<size_t>(-1);
        last_nxt_idx_  = static_cast<size_t>(-1);
    }

    void on_song_stop(uint64_t now) {
        if (active_track_id_ == 0 && !banner_visible_) return;
        fade_out_lyrics(kSongFadeOutMs, now);
        hide_banner_smooth(kSongFadeOutMs);
        active_track_id_ = 0;
        banner_title_.clear();
        banner_artist_.clear();
        banner_station_.clear();
    }

    void update_scrolling_lyrics(uint32_t track_id,
                                 const LyricCueInput& prev_c,
                                 const LyricCueInput& cur_c,
                                 const LyricCueInput& nxt_c,
                                 uint64_t now) {
        // Reclaim finished exiting slots
        for (int p = 0; p < 5; ++p) {
            if (pool_[p].role == 0 && now >= pool_[p].free_after_ms) {
                pool_[p].role = -1;
                pool_[p].track_id = 0;
                pool_[p].cue_idx = static_cast<size_t>(-1);
                shadow_mb_.texts[pool_[p].slot_idx].flags = 0;
            }
        }

        // Pure instrumental interlude: no active lyric and no upcoming lyric within preview window
        if (!cur_c.active && !nxt_c.active) {
            if (last_cur_idx_ != static_cast<size_t>(-1) || last_nxt_idx_ != static_cast<size_t>(-1)) {
                fade_out_lyrics(360u, now);
            }
            // During long instrumental break (>6s without vocals), gently show song info if hidden
            if (!banner_visible_ && !banner_title_.empty() && now - last_vocal_ms_ >= 6000ULL) {
                show_banner(0.62f, true, 0);
            }
            return;
        }

        last_vocal_ms_ = now;
        // If banner was only showing for interlude, fade it out once vocals resume
        if (banner_visible_ && banner_interlude_mode_) {
            hide_banner_smooth(420u);
        }

        bool show_prev = cfg_.lyrics_show_prev && prev_c.active;
        size_t p_idx = show_prev ? prev_c.cue_idx : static_cast<size_t>(-1);
        size_t c_idx = cur_c.active  ? cur_c.cue_idx  : static_cast<size_t>(-1);
        size_t n_idx = nxt_c.active  ? nxt_c.cue_idx  : static_cast<size_t>(-1);

        if (track_id == active_track_id_ &&
            p_idx == last_prev_idx_ && c_idx == last_cur_idx_ && n_idx == last_nxt_idx_) {
            return;
        }

        active_track_id_ = track_id;
        last_prev_idx_ = p_idx;
        last_cur_idx_  = c_idx;
        last_nxt_idx_  = n_idx;

        // Assign distinct recycled slots for prev / cur / nxt (Pass 1 preserves existing cues; Pass 2 reserves fresh slots)
        LyricSlotAssignment sa = assign_lyric_pool_slots(
            pool_.data(), track_id,
            show_prev,    prev_c.cue_idx,
            cur_c.active, cur_c.cue_idx,
            nxt_c.active, nxt_c.cue_idx);
        int slot_prev = sa.prev;
        int slot_cur  = sa.cur;
        int slot_nxt  = sa.nxt;

        // Any previously active slot not in {prev, cur, nxt} glides out cleanly at top
        for (int p = 0; p < 5; ++p) {
            if (p == slot_prev || p == slot_cur || p == slot_nxt) continue;
            if (pool_[p].role >= 1) {
                auto& s = shadow_mb_.texts[pool_[p].slot_idx];
                s.flags = VH_TF_VISIBLE | VH_TF_SHADOW | VH_TF_FADE_HIDE;
                s.y = std::min(pool_[p].target_y - 56.0f, -48.0f);
                s.alpha = 0.0f;
                s.anim_dur_ms = kLyricScrollMs;
                s.anim_seq = ++pool_[p].anim_seq;
                pool_[p].role = 0;
                pool_[p].target_y = s.y;
                pool_[p].target_a = 0.0f;
                pool_[p].free_after_ms = now + kLyricScrollMs + 80u;
                dirty_ = true;
            }
        }

        auto configure_role = [&](int p, int new_role, const LyricCueInput& c,
                                  int zh_sz, int en_sz, bool bold,
                                  const char* zh_col, const char* en_col,
                                  float target_y, float target_a, float enter_dy) {
            if (p < 0) return;
            auto& ps = pool_[p];
            auto& s = shadow_mb_.texts[ps.slot_idx];
            bool fresh = (ps.role < 1 || ps.track_id != track_id || ps.cue_idx != c.cue_idx);

            std::string html = format_lyric_html(c.zh, cfg_.lyrics_bilingual ? c.en : std::string{}, zh_sz, en_sz, bold, zh_col, en_col);
            if (html.empty()) {
                ps.role = -1;
                s.flags = 0;
                return;
            }
            if (html != ps.last_html || fresh) {
                copy_cstr(s.html, sizeof(s.html), html);
                s.html_seq = ++ps.html_seq;
                ps.last_html = html;
                ps.est_h = estimate_lyric_height(c.zh, cfg_.lyrics_bilingual ? c.en : std::string{}, zh_sz, en_sz);
            }
            ps.track_id = track_id;
            ps.cue_idx = c.cue_idx;
            ps.role = new_role;
            ps.target_y = target_y;
            ps.target_a = target_a;

            bool use_scroll = cfg_.lyrics_scroll && !cfg_.reduced_motion;
            uint32_t anim_ms = use_scroll ? cfg_.lyrics_anim_ms : (cfg_.reduced_motion ? 160u : 0u);
            s.x = 0.0f;
            s.y = target_y;
            s.w = kLyrW;
            s.alpha = target_a;
            s.anim_dur_ms = anim_ms;
            if (fresh) {
                s.flags = VH_TF_VISIBLE | VH_TF_SHADOW | (anim_ms > 0 ? VH_TF_FROM_EXPLICIT : 0u);
                s.from_x = 0.0f;
                s.from_y = use_scroll ? (target_y + enter_dy) : target_y;
                s.from_alpha = 0.0f;
            } else {
                // Mid-flight retarget: keep VH_TF_FROM_EXPLICIT clear so microkernel continues from live cur_y/cur_a!
                s.flags = VH_TF_VISIBLE | VH_TF_SHADOW;
            }
            s.anim_seq = ++ps.anim_seq;
            dirty_ = true;
        };

        const float ls = cfg_.lyrics_font_scale;
        const int p_zh = scale_sz(27, ls), p_en = scale_sz(20, ls);
        const int c_zh = scale_sz(35, ls), c_en = scale_sz(26, ls);
        const int n_zh = scale_sz(30, ls), n_en = scale_sz(22, ls);

        // Pre-estimate heights for accurate initial layout (refined to pixel-exact once measured_h arrives)
        float est_cur_h = (slot_cur >= 0)
            ? ((pool_[slot_cur].role == 2 && pool_[slot_cur].cue_idx == cur_c.cue_idx && !pool_[slot_cur].last_html.empty())
               ? pool_[slot_cur].est_h
               : estimate_lyric_height(cur_c.zh, cfg_.lyrics_bilingual ? cur_c.en : std::string{}, c_zh, c_en))
            : (68.0f * ls);
        float est_prev_h = (slot_prev >= 0)
            ? estimate_lyric_height(prev_c.zh, cfg_.lyrics_bilingual ? prev_c.en : std::string{}, p_zh, p_en)
            : (54.0f * ls);

        float y_cur  = lyric_anchor_y();
        float y_prev = y_cur - est_prev_h - 22.0f * ls;
        float y_nxt  = (slot_cur >= 0) ? (y_cur + est_cur_h + 24.0f * ls) : y_cur;

        configure_role(slot_prev, 1, prev_c, p_zh, p_en, false, "#E2E8F0", "#94A3B8", y_prev, 0.28f, 36.0f * ls);
        configure_role(slot_cur,  2, cur_c,  c_zh, c_en, true,  "#FFFFFF", "#CBD5E1", y_cur,  1.00f, 44.0f * ls);
        configure_role(slot_nxt,  3, nxt_c,  n_zh, n_en, false, "#E2E8F0", "#CBD5E1", y_nxt,  0.65f, 54.0f * ls);
    }

    void sync(uint64_t now, bool hide_now) {
        if (!installed || menu_mode_) return;

        // Read back Scaleform textHeight for newly measured slots (zero IPC once settled)
        poll_measured_heights();

        // Expire old police entries
        for (auto it = entries_.begin(); it != entries_.end();) {
            if (now >= it->expire_ms) {
                it = entries_.erase(it);
                dirty_ = true;
            } else {
                ++it;
            }
        }

        // Auto-fade song banner after initial hold
        if (banner_visible_ && banner_hide_at_ms_ != 0 && now >= banner_hide_at_ms_) {
            hide_banner_smooth(500u);
        }

        // Update Tactical Status Pill (slot 9): expiration, breathing pulse, and post-fade cleanup
        if (tactical_visible_) {
            if (now >= tactical_expire_ms_) {
                auto& s = shadow_mb_.texts[kTacticalSlot];
                s.flags = VH_TF_VISIBLE | VH_TF_HUG_STRIP | VH_TF_FADE_HIDE;
                s.alpha = 0.0f;
                s.anim_dur_ms = cfg_.reduced_motion ? 180u : kPoliceFadeMs;
                s.anim_seq++;
                tactical_visible_ = false;
                tactical_breathing_ = false;
                tactical_fade_until_ms_ = now + s.anim_dur_ms + 80u;
                dirty_ = true;
            } else if (tactical_breathing_ && now >= tactical_breath_next_ms_) {
                tactical_breath_high_ = !tactical_breath_high_;
                tactical_breath_next_ms_ = now + 750ULL;
                auto& s = shadow_mb_.texts[kTacticalSlot];
                s.flags = VH_TF_VISIBLE | VH_TF_HUG_STRIP;
                s.alpha = tactical_breath_high_ ? 0.96f : 0.46f;
                s.anim_dur_ms = 700u;
                s.anim_seq++;
                dirty_ = true;
            }
        } else if (tactical_fade_until_ms_ != 0 && now >= tactical_fade_until_ms_) {
            shadow_mb_.texts[kTacticalSlot].flags = 0;
            tactical_html_.clear();
            tactical_fade_until_ms_ = 0;
            dirty_ = true;
        }

        // Sync police strips into slots 0..2 (Basic instant vs Tactical slide-in / push-down / 400ms fade-out)
        constexpr float kRowAlphas[3] = {1.0f, 0.84f, 0.66f};
        constexpr float kBgScales[3]  = {1.0f, 0.78f, 0.56f};
        constexpr const char* kTextColors[3] = {"#FFFFFF", "#E5E7EB", "#CBD5E1"};
        const bool tac_anim = (cfg_.police_tactical && !cfg_.reduced_motion);
        const int pol_sz = scale_sz(29, cfg_.police_font_scale);
        const float pol_w = police_strip_w();
        float pol_y = cfg_.police_y;
        for (int i = 0; i < 3; ++i) {
            auto& s = shadow_mb_.texts[i];
            if (static_cast<size_t>(i) < entries_.size()) {
                const auto& e = entries_[i];
                bool uid_changed = (police_slot_uid_[i] != e.uid);
                bool was_fading  = (police_fade_until_[i] != 0);
                police_fade_until_[i] = 0;
                std::string safe_txt = truncate_utf8(e.text, 210);
                std::string html = "<p align=\"left\"><font face=\"$font1\" size=\"" + std::to_string(pol_sz) + "\" color=\"" + e.tag_hex +
                                   "\"><b>" + html_escape(e.tag) + "：</b></font><font face=\"$font0\" size=\"" + std::to_string(pol_sz) + "\" color=\"" +
                                   kTextColors[i] + "\">" + html_escape(safe_txt) + "</font></p>";
                if (html != police_last_html_[i]) {
                    copy_cstr(s.html, sizeof(s.html), html);
                    s.html_seq++;
                    police_last_html_[i] = html;
                    police_h_[i] = estimate_police_height(e.tag, safe_txt) * cfg_.police_font_scale;
                    dirty_ = true;
                }
                if (uid_changed || was_fading || std::fabs(s.y - pol_y) > 1.0f ||
                    std::fabs(s.x - cfg_.police_x) > 1.0f || std::fabs(s.w - pol_w) > 1.0f ||
                    std::fabs(s.bg_alpha - cfg_.police_bg_alpha * kBgScales[i]) > 0.01f ||
                    !(s.flags & VH_TF_VISIBLE) || s.bar_rgb != e.bar_rgb) {
                    bool slide_in = tac_anim && (i == 0) && uid_changed;
                    s.flags = VH_TF_VISIBLE | VH_TF_HUG_STRIP | (slide_in ? VH_TF_FROM_EXPLICIT : 0u);
                    s.x = cfg_.police_x;
                    s.y = pol_y;
                    s.w = pol_w;
                    s.alpha = kRowAlphas[i];
                    s.from_x = slide_in ? (cfg_.police_x - 44.0f) : cfg_.police_x;
                    s.from_y = slide_in ? pol_y : s.y;
                    s.from_alpha = slide_in ? 0.0f : kRowAlphas[i];
                    s.bg_alpha = cfg_.police_bg_alpha * kBgScales[i];
                    s.bar_alpha = 0.92f;
                    s.bar_rgb = e.bar_rgb;
                    s.anim_dur_ms = tac_anim ? kPoliceSlideMs : 0u;
                    s.anim_seq++;
                    police_slot_uid_[i] = e.uid;
                    dirty_ = true;
                }
                pol_y += police_h_[i] + 24.0f * cfg_.police_font_scale;
            } else if (police_fade_until_[i] != 0) {
                if (now >= police_fade_until_[i]) {
                    s.flags = 0;
                    police_last_html_[i].clear();
                    police_slot_uid_[i] = 0;
                    police_fade_until_[i] = 0;
                    dirty_ = true;
                }
            } else if (s.flags & VH_TF_VISIBLE) {
                if (tac_anim) {
                    s.flags = VH_TF_VISIBLE | VH_TF_HUG_STRIP | VH_TF_FADE_HIDE;
                    s.alpha = 0.0f;
                    s.anim_dur_ms = kPoliceFadeMs;
                    s.anim_seq++;
                    police_fade_until_[i] = now + kPoliceFadeMs + 80u;
                } else {
                    s.flags = 0;
                    police_last_html_[i].clear();
                    police_slot_uid_[i] = 0;
                }
                dirty_ = true;
            }
        }

        bool any_panel = !entries_.empty() || banner_visible_ || tactical_visible_ || (tactical_fade_until_ms_ != 0);
        if (!any_panel) {
            for (int i = 0; i < 3; ++i) {
                if (police_fade_until_[i] != 0) { any_panel = true; break; }
            }
        }
        if (!any_panel) {
            for (int p = 0; p < 5; ++p) {
                if (pool_[p].role >= 0) { any_panel = true; break; }
            }
        }
        bool want_master = (cfg_.enabled && !hide_now && any_panel);
        if (!dirty_ && want_master == cur_master_vis_) return;

        shadow_mb_.master_visible = want_master ? 1u : 0u;
        if (!want_master) {
            uint32_t z = 0;
            ++rev_;
            mem_.put(kCardMboxAddr + offsetof(VhMailbox, master_visible), z);
            mem_.put(kCardMboxAddr + offsetof(VhMailbox, revision), rev_);
            cur_master_vis_ = false;
            dirty_ = false;
            return;
        }

        // Write from master_visible onward (preserve hud_obj, orig_acq, applied_rev, ticks, init_ok), then bump revision!
        constexpr size_t kWriteOff = offsetof(VhMailbox, master_visible);
        mem_.write(kCardMboxAddr + kWriteOff,
                   reinterpret_cast<const uint8_t*>(&shadow_mb_) + kWriteOff,
                   sizeof(shadow_mb_) - kWriteOff);
        ++rev_;
        mem_.put(kCardMboxAddr + offsetof(VhMailbox, revision), rev_);
        cur_master_vis_ = true;
        dirty_ = false;
    }

    bool is_menu_mode() const { return menu_mode_; }

    void enter_menu_mode() {
        if (!installed || menu_mode_) return;
        menu_mode_ = true;
        for (auto& s : menu_last_html_) s.clear();
        // Detach rects 1,2,4,5,6,7 from text slots 1,2,9 so menu can drive them directly as standalone rects
        // (Keep slot 0 owning rect 0 + rect 3 for the live Left Police Card preview!)
        shadow_mb_.texts[1].bg_rect_idx = -1; shadow_mb_.texts[1].bar_rect_idx = -1;
        shadow_mb_.texts[2].bg_rect_idx = -1; shadow_mb_.texts[2].bar_rect_idx = -1;
        shadow_mb_.texts[kTacticalSlot].bg_rect_idx = -1; shadow_mb_.texts[kTacticalSlot].bar_rect_idx = -1;
        for (int r : {1, 2, 4, 5, 6, 7}) {
            shadow_mb_.rects[r].flags = 0;
        }
        // Clear unused lyric slots 6..7
        shadow_mb_.texts[6].flags = 0;
        shadow_mb_.texts[7].flags = 0;
    }

    void render_menu_frame(const vicehud_menu::MenuRenderState& ms) {
        if (!installed || !menu_mode_) return;

        // 0. Sync lyric_clip viewport immediately so right-side preview tracks live X/Y/scale!
        float clip_h = std::clamp(kClipH * std::max(1.0f, cfg_.lyrics_font_scale * 0.85f), kClipH, 1100.0f);
        if (std::fabs(shadow_mb_.clip_x - cfg_.lyrics_x) > 0.5f ||
            std::fabs(shadow_mb_.clip_y - cfg_.lyrics_y) > 0.5f ||
            std::fabs(shadow_mb_.clip_h - clip_h) > 0.5f) {
            shadow_mb_.clip_x = cfg_.lyrics_x;
            shadow_mb_.clip_y = cfg_.lyrics_y;
            shadow_mb_.clip_h = clip_h;
            shadow_mb_.clip_seq = shadow_mb_.clip_seq + 1u;
        }

        auto set_rect = [&](int idx, uint32_t rgb, float x, float y, float w, float h, float a) {
            auto& r = shadow_mb_.rects[idx];
            r.flags = VH_RF_VISIBLE;
            r.rgb = rgb;
            r.x = x; r.y = y; r.w = w; r.h = h;
            r.alpha = a;
            r.anim_dur_ms = 0;
            r.anim_seq++;
        };
        auto set_txt = [&](int idx, const std::string& html, float x, float y, float w, float a, uint32_t extra_flags) {
            auto& s = shadow_mb_.texts[idx];
            if (html != menu_last_html_[idx]) {
                copy_cstr(s.html, sizeof(s.html), html);
                s.html_seq++;
                menu_last_html_[idx] = html;
            }
            s.flags = VH_TF_VISIBLE | extra_flags;
            s.x = x; s.y = y; s.w = w;
            s.alpha = a;
            s.anim_dur_ms = 0;
            s.anim_seq++;
        };

        // 1. Center Native 4K Menu Card (x=1140..2460, clear of left police card & right lyrics!)
        constexpr float kMx = 1140.0f;
        constexpr float kMy = 470.0f;
        constexpr float kMw = 1320.0f;
        constexpr float kMh = 990.0f;
        set_rect(1, 0x090D16u, kMx, kMy, kMw, kMh, 0.90f);                // Obsidian card backdrop
        set_rect(2, 0x111827u, kMx, kMy, kMw, 140.0f, 0.96f);             // Top header band
        set_rect(4, 0x38BDF8u, kMx, kMy, kMw, 5.0f, 0.98f);               // Top cyan neon stripe
        set_rect(5, 0x0F172Au, kMx, kMy + 846.0f, kMw, 144.0f, 0.95f);    // Bottom footer band
        set_rect(7, 0x334155u, kMx, kMy + 844.0f, kMw, 2.0f, 0.85f);      // Footer divider

        // Right-edge proportional Scrollbar Thumb (rect 6) when tab has more rows than 1 screen!
        if (ms.total_rows > vicehud_menu::kVisibleRows) {
            constexpr float kTrackY = kMy + 162.0f;
            constexpr float kTrackH = 660.0f;
            float thumb_h = kTrackH * static_cast<float>(vicehud_menu::kVisibleRows) / static_cast<float>(ms.total_rows);
            float max_scroll = static_cast<float>(ms.total_rows - vicehud_menu::kVisibleRows);
            float thumb_y = kTrackY + (kTrackH - thumb_h) * (static_cast<float>(ms.scroll) / max_scroll);
            set_rect(6, 0x38BDF8u, kMx + kMw - 20.0f, thumb_y, 6.0f, thumb_h, 0.85f);
        } else {
            shadow_mb_.rects[6].flags = 0;
        }

        // 2. Header + 4 Tab Pills (text slot 10 — compact HTML ~345 B << 448 B cap, zero clipping!)
        std::string hdr = "<p align=\"left\"><font face=\"$font1\" size=\"34\" color=\"#38BDF8\"><b>ViceHUD Native v0.10.2</b></font>"
                          "<font face=\"$font0\" size=\"24\" color=\"#94A3B8\">  ·  离线设置 (" +
                          std::to_string(ms.row + 1) + "/" + std::to_string(ms.total_rows) + ")";
        if (ms.items_above > 0) hdr += " ↑" + std::to_string(ms.items_above);
        if (ms.items_below > 0) hdr += " ↓" + std::to_string(ms.items_below);
        hdr += "</font><br/><font face=\"$font0\" size=\"26\" color=\"#64748B\">";
        for (int t = 0; t < vicehud_menu::kTabCount; ++t) {
            if (t > 0) hdr += "   ";
            if (t == ms.tab) {
                hdr += "<font face=\"$font1\" size=\"28\" color=\"#FFFFFF\"><b>[" + std::string(ms.tab_names[t]) + "]</b></font>";
            } else {
                hdr += ms.tab_names[t];
            }
        }
        hdr += "</font></p>";
        set_txt(10, hdr, kMx + 36.0f, kMy + 18.0f, kMw - 72.0f, 1.0f, 0u);

        // 3. Menu Rows (6 uniform-spaced rows across 3 root text slots: 1, 2, 11 + dimmed 7th peek row if scrollable!)
        const int row_slots[3] = {1, 2, 11};
        for (int blk = 0; blk < 3; ++blk) {
            int r0 = blk * 2;
            if (r0 >= ms.visible_count) {
                shadow_mb_.texts[row_slots[blk]].flags = 0;
                continue;
            }
            std::string body = "<p align=\"left\"><font face=\"$font0\">";
            for (int k = 0; k < 2 && (r0 + k) < ms.visible_count; ++k) {
                int idx = r0 + k;
                bool sel = (ms.scroll + idx == ms.row);
                if (k > 0) body += "<br/><br/>";
                if (sel) {
                    body += "<font face=\"$font1\" size=\"33\" color=\"#38BDF8\"><b>&gt; " +
                            html_escape(ms.rows[idx].label) + "</b></font>    "
                            "<font face=\"$font1\" size=\"33\" color=\"#F472B6\"><b>&lt; " +
                            html_escape(ms.rows[idx].value) + " &gt;</b></font>";
                } else {
                    body += "<font size=\"30\" color=\"#CBD5E1\">   " +
                            html_escape(ms.rows[idx].label) + "</font>    "
                            "<font size=\"29\" color=\"#94A3B8\">" +
                            html_escape(ms.rows[idx].value) + "</font>";
                }
            }
            // Game-dev scroll affordance: peek the next off-screen item dimmed at the bottom edge!
            if (blk == 2 && ms.has_peek_next) {
                body += "<br/><br/><font size=\"25\" color=\"#475569\">   " +
                        html_escape(ms.peek_next.label) + "    " +
                        html_escape(ms.peek_next.value) + "    (↓ 还有" +
                        std::to_string(ms.items_below) + "项)</font>";
            }
            body += "</font></p>";
            set_txt(row_slots[blk], body, kMx + 40.0f, kMy + 168.0f + static_cast<float>(blk) * 184.0f, kMw - 92.0f, 1.0f, 0u);
        }

        // 4. Footer Description + PlayStation Color-Coded Keycaps (text slot 9, 100% PS5-verified glyphs, <= 424 B < 448 B!)
        std::string ftr = "<p align=\"left\"><font face=\"$font0\">";
        if (!ms.toast.empty()) {
            ftr += "<font face=\"$font1\" size=\"25\" color=\"#34D399\">" + html_escape(ms.toast) + "</font>";
        } else {
            ftr += "<font size=\"25\" color=\"#E2E8F0\">" + html_escape(ms.selected_desc) + "</font>";
        }
        ftr += "<br/><font size=\"23\" color=\"#94A3B8\">"
               "<font color=\"#F8FAFC\">[L1/R1]</font> 切页 · "
               "<font color=\"#38BDF8\">↑↓</font> 选择 · "
               "<font color=\"#38BDF8\">←→</font> 调节 · "
               "<font color=\"#34D399\">[三角]</font> 还原 · "
               "<font color=\"#F87171\">[圆圈]</font> 保存退出</font></font></p>";
        set_txt(kTacticalSlot, ftr, kMx + 36.0f, kMy + 864.0f, kMw - 72.0f, 1.0f, 0u);

        // 5. Left Live Preview (Police Card slot 0, owning rect 0 + rect 3)
        if (cfg_.enabled) {
            int pol_sz = scale_sz(29, cfg_.police_font_scale);
            const char* tag_col = cfg_.police_tactical ? "#38BDF8" : "#93C5FD";
            const char* sample = cfg_.police_tactical
                ? "2-L-4 收到，空中单位已就位，前往华盛顿海滩拦截。"
                : "2-L-4 收到，正在前往华盛顿海滩拦截。";
            std::string phtml = "<p align=\"left\"><font face=\"$font1\" size=\"" + std::to_string(pol_sz) +
                                "\" color=\"" + tag_col + "\"><b>警频：</b></font>"
                                "<font face=\"$font0\" size=\"" + std::to_string(pol_sz) +
                                "\" color=\"#FFFFFF\">" + sample + "</font></p>";
            auto& ps = shadow_mb_.texts[0];
            ps.bg_rect_idx = 0;
            ps.bar_rect_idx = 3;
            ps.bg_alpha = cfg_.police_bg_alpha;
            ps.bar_alpha = 0.94f;
            ps.bar_rgb = cfg_.police_tactical ? 0x06B6D4u : 0x38BDF8u;
            set_txt(0, phtml, cfg_.police_x, cfg_.police_y, police_strip_w(), 1.0f, VH_TF_HUG_STRIP);
        } else {
            shadow_mb_.texts[0].flags = 0;
        }

        // 6. Right Live Preview (Scrolling Lyrics slots 3..5 + Song Banner slot 8)
        if (cfg_.enabled && cfg_.lyrics_enabled) {
            const float ls = cfg_.lyrics_font_scale;
            if (cfg_.lyrics_banner) {
                int t_sz = scale_sz(26, ls), s_sz = scale_sz(20, ls);
                std::string bhtml = "<p align=\"right\"><font face=\"$font1\" size=\"" + std::to_string(t_sz) +
                                    "\" color=\"#FFFFFF\"><b>Blinding Lights</b></font><br/>"
                                    "<font face=\"$font0\" size=\"" + std::to_string(s_sz) +
                                    "\" color=\"#CBD5E1\">THE WEEKND  <font color=\"#38BDF8\">·</font>  "
                                    "<font color=\"#38BDF8\">闪电 FM</font></font></p>";
                set_txt(VH_BANNER_SLOT, bhtml, cfg_.lyrics_x, cfg_.lyrics_y - 88.0f * std::min(ls, 1.8f), kLyrW, 0.94f, VH_TF_SHADOW);
            } else {
                shadow_mb_.texts[VH_BANNER_SLOT].flags = 0;
            }
            const int p_zh = scale_sz(27, ls), p_en = scale_sz(20, ls);
            const int c_zh = scale_sz(35, ls), c_en = scale_sz(26, ls);
            const int n_zh = scale_sz(30, ls), n_en = scale_sz(22, ls);
            float y_cur = lyric_anchor_y();
            std::string cur_en = cfg_.lyrics_bilingual ? "I said, ooh, I'm blinded by the lights" : "";
            std::string prv_en = cfg_.lyrics_bilingual ? "I've been tryna call" : "";
            std::string nxt_en = cfg_.lyrics_bilingual ? "No, I can't sleep until I feel your touch" : "";
            float est_cur_h = estimate_lyric_height("我说哦，我被炫目的灯光照晕了眼", cur_en, c_zh, c_en);
            float est_prv_h = estimate_lyric_height("我一直在试图联系你", prv_en, p_zh, p_en);
            if (cfg_.lyrics_show_prev) {
                set_txt(3, format_lyric_html("我一直在试图联系你", prv_en, p_zh, p_en, false, "#E2E8F0", "#94A3B8"),
                        0.0f, y_cur - est_prv_h - 22.0f * ls, kLyrW, 0.28f, VH_TF_SHADOW);
            } else {
                shadow_mb_.texts[3].flags = 0;
            }
            set_txt(4, format_lyric_html("我说哦，我被炫目的灯光照晕了眼", cur_en, c_zh, c_en, true, "#FFFFFF", "#CBD5E1"),
                    0.0f, y_cur, kLyrW, 1.00f, VH_TF_SHADOW);
            set_txt(5, format_lyric_html("不，直到感受到你的触碰前我无法入眠", nxt_en, n_zh, n_en, false, "#E2E8F0", "#CBD5E1"),
                    0.0f, y_cur + est_cur_h + 24.0f * ls, kLyrW, 0.65f, VH_TF_SHADOW);
        } else {
            shadow_mb_.texts[3].flags = 0;
            shadow_mb_.texts[4].flags = 0;
            shadow_mb_.texts[5].flags = 0;
            shadow_mb_.texts[VH_BANNER_SLOT].flags = 0;
        }

        // Flush immediately to in-game VhMailbox
        shadow_mb_.master_visible = 1u;
        constexpr size_t kWriteOff = offsetof(VhMailbox, master_visible);
        mem_.write(kCardMboxAddr + kWriteOff,
                   reinterpret_cast<const uint8_t*>(&shadow_mb_) + kWriteOff,
                   sizeof(shadow_mb_) - kWriteOff);
        ++rev_;
        mem_.put(kCardMboxAddr + offsetof(VhMailbox, revision), rev_);
        cur_master_vis_ = true;
        dirty_ = false;
    }

    void exit_menu_mode(uint64_t now) {
        if (!installed || !menu_mode_) return;
        menu_mode_ = false;
        // 1. Force hide_all() inside card_stub.c so every standalone menu rect & text slot hides cleanly
        uint32_t z = 0;
        ++rev_;
        mem_.put(kCardMboxAddr + offsetof(VhMailbox, master_visible), z);
        mem_.put(kCardMboxAddr + offsetof(VhMailbox, revision), rev_);
        for (int i = 0; i < 12; ++i) {
            uint32_t app = 0;
            if (mem_.get(kCardMboxAddr + offsetof(VhMailbox, applied_rev), app) && app == rev_) break;
            usleep(4000);
        }
        cur_master_vis_ = false;

        // 2. Restore normal rect ownership and clear all menu/preview text flags
        for (int i = 0; i < 8; ++i) shadow_mb_.rects[i].flags = VH_RF_OWNED_BY_TEXT;
        for (int i = 0; i < VH_MAX_TEXTS; ++i) shadow_mb_.texts[i].flags = 0;
        for (int i = 0; i < 3; ++i) {
            shadow_mb_.texts[i].bg_rect_idx = static_cast<int16_t>(i);
            shadow_mb_.texts[i].bar_rect_idx = static_cast<int16_t>(3 + i);
            police_last_html_[i].clear();
            police_slot_uid_[i] = 0;
            police_fade_until_[i] = 0;
        }
        shadow_mb_.texts[kTacticalSlot].bg_rect_idx = 6;
        shadow_mb_.texts[kTacticalSlot].bar_rect_idx = 7;
        tactical_html_.clear();
        tactical_visible_ = false;
        tactical_fade_until_ms_ = 0;
        for (int p = 0; p < 5; ++p) {
            pool_[p].role = -1;
            pool_[p].last_html.clear();
        }
        on_config_reloaded(now);
    }
};

// ---- In-Game Gamepad Hook Bridge (CAVE_SUB + 0x2c0, VhPadMailbox @ card_mbox_addr + 0x2000) ----
class PadBridge {
    GameMem& mem_;
    uint8_t prev_call5_[5]{};
    uint8_t patch_call5_[5]{};
    uint32_t last_suppress_mask_ = 0;
public:
    bool installed = false;

    explicit PadBridge(GameMem& m) : mem_(m) {}

    bool install() {
        uint8_t cur5[5]{};
        if (!mem_.read(kAddrPadCallSite, cur5, 5)) return false;

        int64_t rel = static_cast<int64_t>(kPadCaveAddr) - static_cast<int64_t>(kAddrPadCallSite + 5ULL);
        if (rel < INT32_MIN || rel > INT32_MAX) return false;
        int32_t rel32 = static_cast<int32_t>(rel);
        patch_call5_[0] = 0xe8;
        std::memcpy(patch_call5_ + 1, &rel32, 4);

        uint64_t orig_fn = kAddrPadPlt;
        if (std::memcmp(cur5, kOrigPadCall, 5) == 0) {
            std::memcpy(prev_call5_, cur5, 5);
        } else if (std::memcmp(cur5, patch_call5_, 5) == 0) {
            // Hot-restart: already pointing to our pad_stub; preserve existing chained orig_fn
            std::memcpy(prev_call5_, kOrigPadCall, 5);
            uint64_t saved = 0;
            if (mem_.get(kPadMboxAddr + offsetof(VhPadMailbox, orig_fn), saved) && saved >= 0x400000ULL) {
                orig_fn = saved;
            }
        } else if (cur5[0] == 0xe8) {
            // Coexistence: another plugin patched ioPad::Update() call -> chain cleanly!
            int32_t other_rel = 0;
            std::memcpy(&other_rel, cur5 + 1, 4);
            orig_fn = static_cast<uint64_t>(static_cast<int64_t>(kAddrPadCallSite + 5ULL) + other_rel);
            std::memcpy(prev_call5_, cur5, 5);
            logf("PadBridge: Chaining upstream scePadReadState hook @ 0x%llx",
                 static_cast<unsigned long long>(orig_fn));
        } else {
            logf("PadBridge: Unexpected bytes at 0x%llx (%02x %02x %02x %02x %02x), skipping gamepad menu hook",
                 static_cast<unsigned long long>(kAddrPadCallSite),
                 cur5[0], cur5[1], cur5[2], cur5[3], cur5[4]);
            return false;
        }

        VhPadMailbox mb{};
        mb.magic = VH_PAD_MAGIC;
        mb.orig_fn = orig_fn;
        mb.enabled = 1u;
        if (!mem_.write(kPadMboxAddr, &mb, sizeof(mb))) return false;
        if (!mem_.write(kPadCaveAddr, kPadStubBytes, g_gp->pad_stub_size)) return false;
        if (!mem_.write(kAddrPadCallSite, patch_call5_, 5)) return false;

        last_suppress_mask_ = 0;
        installed = true;
        logf("PadBridge v0.10.2 [%s]: Installed scePadReadState hook (%zu B) @ 0x%llx -> MBOX 0x%llx (orig=0x%llx)",
             g_gp->version_name, g_gp->pad_stub_size,
             static_cast<unsigned long long>(kPadCaveAddr),
             static_cast<unsigned long long>(kPadMboxAddr),
             static_cast<unsigned long long>(orig_fn));
        return true;
    }

    bool poll(vicehud_menu::PadSample& out) const {
        if (!installed) return false;
        // Read buttons(+0x10), pad_ticks(+0x14), hb(+0x18), suppress(+0x1c), connected(+0x20), enabled(+0x24), touch_info(+0x28), touch_xy(+0x2c)
        uint32_t w[8]{};
        if (!mem_.read(kPadMboxAddr + offsetof(VhPadMailbox, buttons), w, sizeof(w))) return false;
        out.buttons   = w[0];
        out.pad_ticks = w[1];
        out.connected = (w[4] != 0u);
        out.touch_num = static_cast<uint8_t>(w[6] & 0xffu);
        out.touch_id  = static_cast<uint8_t>((w[6] >> 8) & 0xffu);
        out.touch_x   = static_cast<uint16_t>(w[7] & 0xffffu);
        out.touch_y   = static_cast<uint16_t>((w[7] >> 16) & 0xffffu);
        return true;
    }

    void apply_suppress(uint32_t mask, uint32_t pad_ticks) {
        if (!installed) return;
        if (mask == 0u && last_suppress_mask_ == 0u) return;
        uint32_t pair[2] = {pad_ticks, mask}; // hb_pad_ticks (+0x18), suppress_mask (+0x1c)
        mem_.write(kPadMboxAddr + offsetof(VhPadMailbox, hb_pad_ticks), pair, sizeof(pair));
        last_suppress_mask_ = mask;
    }

    void uninstall() {
        if (!installed) return;
        uint32_t zeros[3]{0u, 0u, 0u}; // suppress_mask, connected, enabled
        mem_.write(kPadMboxAddr + offsetof(VhPadMailbox, suppress_mask), zeros, sizeof(zeros));
        usleep(35000);
        uint8_t cur5[5]{};
        if (mem_.read(kAddrPadCallSite, cur5, 5) && std::memcmp(cur5, patch_call5_, 5) == 0) {
            mem_.write(kAddrPadCallSite, prev_call5_, 5);
        }
        installed = false;
        logf("PadBridge: Restored scePadReadState call site cleanly");
    }
};

// ---- Mailbox IPC with in-process CAVE_A12 bottom subtitle stub ----
struct MailboxHead {
    uint32_t cmd;
    uint32_t seq;
    uint32_t duration;
    uint32_t target_id;
    uint32_t result_id;
    uint32_t status;
    uint32_t ticks;
    uint32_t text_len;
};

class SubtitleBridge {
    GameMem& mem_;
    uint32_t last_seq_ = 0;
public:
    bool installed = false;
    explicit SubtitleBridge(GameMem& m) : mem_(m) {}

    bool install() {
        uint8_t pp[8]{}, hc[5]{}, cv[8]{};
        if (!mem_.read(kAddrPlayerPedId, pp, 8) || std::memcmp(pp, kOrigPlayerPedPrologue, 8) != 0) {
            logf("Signature mismatch at PLAYER_PED_ID (0x%llx)", static_cast<unsigned long long>(kAddrPlayerPedId));
            return false;
        }
        if (!mem_.read(kAddrHookSite, hc, 5)) return false;
        uint8_t patched_call[5];
        patched_call[0] = 0xe8;
        int32_t rel = static_cast<int32_t>(kAddrCaveA12 - (kAddrHookSite + 5));
        std::memcpy(patched_call + 1, &rel, 4);

        bool hook_orig = (std::memcmp(hc, kOrigHookCall, 5) == 0);
        bool hook_ours = (std::memcmp(hc, patched_call, 5) == 0);
        if (!hook_orig && !hook_ours) {
            logf("Unexpected bytes at GET_ENTITY_COORDS hook site (0x%llx): %02x%02x%02x%02x%02x",
                 static_cast<unsigned long long>(kAddrHookSite), hc[0], hc[1], hc[2], hc[3], hc[4]);
            return false;
        }
        if (!mem_.read(kAddrCaveA12, cv, 8)) return false;
        bool cave_orig = (std::memcmp(cv, kOrigCaveA12, 8) == 0);
        bool cave_ours = (std::memcmp(cv, kSubStubBytes, 8) == 0);
        if (!cave_orig && !cave_ours) {
            logf("CAVE_A12 (0x%llx) occupied by another mod!", static_cast<unsigned long long>(kAddrCaveA12));
            return false;
        }

        if (kernel_set_vmem_protection(mem_.pid, static_cast<intptr_t>(kAddrCaveA12 & ~0x3fffULL), 0x8000, 7) != 0) {
            logf("kernel_set_vmem_protection failed on CAVE_A12");
            return false;
        }
        if (kernel_set_vmem_protection(mem_.pid, static_cast<intptr_t>(kAddrHookSite & ~0x3fffULL), 0x4000, 7) != 0) {
            logf("kernel_set_vmem_protection failed on hook page");
            return false;
        }

        if (hook_ours) {
            mem_.write(kAddrHookSite, kOrigHookCall, 5);
            usleep(30000);
        }

        uint8_t zeros[600]{};
        if (!mem_.write(kAddrMailbox, zeros, sizeof(zeros))) return false;
        if (!mem_.write(kAddrCaveA12, kSubStubBytes, g_gp->sub_stub_size)) return false;
        if (!mem_.write(kAddrHookSite, patched_call, 5)) return false;

        last_seq_ = 0;
        installed = true;
        logf("Installed CAVE_A12 stub (0x%llx) & hook at GET_ENTITY_COORDS (0x%llx)",
             static_cast<unsigned long long>(kAddrCaveA12), static_cast<unsigned long long>(kAddrHookSite));
        return true;
    }

    void uninstall() {
        if (!installed) return;
        mem_.write(kAddrHookSite, kOrigHookCall, 5);
        usleep(50000);
        installed = false;
        logf("Restored original bytes at GET_ENTITY_COORDS (0x%llx)", static_cast<unsigned long long>(kAddrHookSite));
    }

    bool wait_done(MailboxHead& out, uint32_t timeout_ms = 500) {
        uint64_t t0 = mono_ms();
        while (mono_ms() - t0 < timeout_ms) {
            if (!mem_.get(kAddrMailbox, out)) return false;
            if (out.cmd == 0 && out.seq != last_seq_) {
                last_seq_ = out.seq;
                return true;
            }
            usleep(3000);
        }
        return false;
    }

    uint32_t submit(const std::string& utf8, uint32_t dur_ms) {
        if (!installed || utf8.empty()) return 0;
        size_t len = std::min<size_t>(utf8.size(), 490);
        if (len < utf8.size()) {
            while (len > 0 && (static_cast<uint8_t>(utf8[len]) & 0xc0u) == 0x80u) --len;
        }
        if (len == 0) return 0;
        char buf[500]{};
        std::memcpy(buf, utf8.data(), len);
        buf[len] = '\0';
        if (!mem_.write(kAddrMailbox + 0x20, buf, len + 1)) return 0;
        uint32_t ulen = static_cast<uint32_t>(len);
        uint32_t udur = std::clamp(dur_ms, 300u, 15000u);
        if (!mem_.put(kAddrMailbox + 0x1c, ulen)) return 0;
        if (!mem_.put(kAddrMailbox + 0x08, udur)) return 0;
        uint32_t cmd = 1;
        if (!mem_.put(kAddrMailbox + 0x00, cmd)) return 0;
        MailboxHead h{};
        if (!wait_done(h) || h.status != 1) return 0;
        return h.result_id;
    }

    bool withdraw(uint32_t id) {
        if (!installed || id == 0) return false;
        if (!mem_.put(kAddrMailbox + 0x0c, id)) return false;
        uint32_t cmd = 2;
        if (!mem_.put(kAddrMailbox + 0x00, cmd)) return false;
        MailboxHead h{};
        return wait_done(h) && h.status == 1;
    }
};

struct SubMgrState {
    bool ok = false;
    bool own_visible = false;
    bool story_visible = false;
    uint32_t pending = 0;
};

SubMgrState inspect_sub_mgr(const GameMem& mem, uint32_t own_id) {
    SubMgrState s{};
    uint64_t mgr = 0;
    if (!mem.get(kAddrSubMgrPtr, mgr) || mgr < 0x10000000ULL) return s;
    uint8_t hdr[0x118]{};
    if (!mem.read(mgr, hdr, sizeof(hdr))) return s;
    uint32_t cats = 0;
    std::memcpy(&cats, hdr + 4, 4);
    std::memcpy(&s.pending, hdr + 0x114, 4);
    if (cats > 5 || s.pending > 20) return s;
    s.ok = true;
    for (uint32_t c = 0; c < cats; ++c) {
        uint32_t cap = 0, cnt = 0;
        uint64_t ptr = 0;
        std::memcpy(&cap, hdr + 8 + c * 16, 4);
        std::memcpy(&cnt, hdr + 12 + c * 16, 4);
        std::memcpy(&ptr, hdr + 16 + c * 16, 8);
        if (cnt == 0 || cnt > 64 || cnt > cap || ptr < 0x10000000ULL) continue;
        uint32_t ids[64]{};
        if (!mem.read(ptr, ids, cnt * 4)) continue;
        for (uint32_t i = 0; i < cnt; ++i) {
            if (own_id != 0 && ids[i] == own_id) s.own_visible = true;
            else s.story_visible = true;
        }
    }
    return s;
}

struct PoliceRoleStyle {
    bool is_radio_role = false;
    std::string tag;
    uint32_t bar_rgb = 0x38BDF8u;
    std::string tag_hex = "#38BDF8";
    int urgency = 1;
};

bool has_high_alert_keyword(const std::string& text) {
    static const char* kAlertWords[] = {
        "路障", "钉刺", "撞击", "开枪", "开火", "警员倒下", "警员倒地", "警员受伤",
        "重武器", "霰弹枪", "步枪", "爆炸", "SWAT", "特警", "人质"
    };
    for (const char* w : kAlertWords) {
        if (text.find(w) != std::string::npos) return true;
    }
    return false;
}

PoliceRoleStyle classify_police_role(const Cue& cue, bool via_scanner_fe) {
    PoliceRoleStyle st{};
    const std::string& sp = cue.role;
    bool alert = has_high_alert_keyword(cue.text);
    if (sp == "military" || sp.find("Military") != std::string::npos) {
        st.is_radio_role = true;
        st.tag = "军方";
        st.bar_rgb = 0xDC2626u;
        st.tag_hex = "#F87171";
        st.urgency = 3;
        return st;
    }
    if (sp == "air_unit" ||
        ((sp.find("heli") != std::string::npos || sp.find("Heli") != std::string::npos || sp.find("Air") != std::string::npos) &&
         sp.find("Central") == std::string::npos && sp.find("dispatch") == std::string::npos && sp.find("Dispatch") == std::string::npos)) {
        st.is_radio_role = true;
        st.tag = "空中单位";
        st.bar_rgb = alert ? 0xDC2626u : 0xEAB308u;
        st.tag_hex = alert ? "#FCA5A5" : "#FCD34D";
        st.urgency = alert ? 3 : 2;
        return st;
    }
    if (sp.find("Dispatch") != std::string::npos || sp.find("dispatch") != std::string::npos ||
        sp.find("Central") != std::string::npos || sp.find("central") != std::string::npos ||
        sp.find("调度") != std::string::npos) {
        st.is_radio_role = true;
        st.tag = "调度";
        st.bar_rgb = alert ? 0xDC2626u : 0x60A5FAu;
        st.tag_hex = alert ? "#FCA5A5" : "#8ED6FF";
        st.urgency = alert ? 3 : 1;
        return st;
    }
    if (sp.find("Intercom") != std::string::npos || sp.find("intercom") != std::string::npos ||
        sp.find("Megaphone") != std::string::npos || sp.find("megaphone") != std::string::npos ||
        sp.find("扩音") != std::string::npos) {
        st.is_radio_role = true;
        st.tag = "扩音";
        st.bar_rgb = alert ? 0xDC2626u : 0x8B5CF6u;
        st.tag_hex = alert ? "#FCA5A5" : "#C4B5FD";
        st.urgency = alert ? 3 : 1;
        return st;
    }
    if (sp == "角色对讲") {
        // Enemy / gang walkie-talkie chatter: route to bottom bar (yields to story subtitles)
        st.is_radio_role = false;
        st.tag = "对讲";
        return st;
    }
    if (sp == "警务无线电") {
        st.is_radio_role = true;
        st.tag = "调度";
        st.bar_rgb = alert ? 0xDC2626u : 0x60A5FAu;
        st.tag_hex = alert ? "#FCA5A5" : "#8ED6FF";
        st.urgency = alert ? 3 : 1;
        return st;
    }
    if (sp == "机场塔台") {
        st.is_radio_role = true;
        st.tag = "塔台";
        st.bar_rgb = alert ? 0xDC2626u : 0xEAB308u;
        st.tag_hex = alert ? "#FCA5A5" : "#FCD34D";
        st.urgency = alert ? 3 : 2;
        return st;
    }
    if (sp == "场所广播" || sp == "监狱广播") {
        st.is_radio_role = true;
        st.tag = "广播";
        st.bar_rgb = alert ? 0xDC2626u : 0x8B5CF6u;
        st.tag_hex = alert ? "#FCA5A5" : "#C4B5FD";
        st.urgency = alert ? 3 : 1;
        return st;
    }
    if (sp == "安保对讲") {
        st.is_radio_role = true;
        st.tag = "安保";
        st.bar_rgb = alert ? 0xDC2626u : 0x64748Bu;
        st.tag_hex = alert ? "#FCA5A5" : "#93C5FD";
        st.urgency = alert ? 3 : 1;
        return st;
    }
    if (!sp.empty()) {
        st.is_radio_role = true;
        st.tag = sp;
        st.bar_rgb = alert ? 0xDC2626u : 0x8B5CF6u;
        st.tag_hex = alert ? "#FCA5A5" : "#C4B5FD";
        st.urgency = alert ? 3 : 1;
        return st;
    }
    if (via_scanner_fe) {
        st.is_radio_role = true;
        st.tag = "警员";
        st.bar_rgb = alert ? 0xDC2626u : 0x64748Bu;
        st.tag_hex = alert ? "#FCA5A5" : "#93C5FD";
        st.urgency = alert ? 3 : 1;
        return st;
    }
    st.is_radio_role = false;
    st.tag = "警员";
    return st;
}

std::string format_bottom_cue(int prio, const Cue& cue) {
    if (prio == 0) {
        auto rs = classify_police_role(cue, false);
        if (rs.is_radio_role) {
            return std::string("~HC_0x") + kColorDispatch + "~" + rs.tag + ":~s~ " + cue.text;
        }
        return std::string("~HC_0x") + kColorPolice + "~" + rs.tag + ":~s~ " + cue.text;
    }
    if (prio == 1) {
        std::string role = cue.role.empty() ? "路人" : cue.role;
        return std::string("~HC_0x") + kColorNpc + "~" + role + ":~s~ " + cue.text;
    }
    std::string role = cue.role.empty() ? "电台" : cue.role;
    return std::string("~HC_0x") + kColorRadio + "~" + role + ":~s~ " + cue.text;
}

struct CachedBank {
    uint64_t adat_ptr = 0;
    uint64_t table_ptr = 0;
    uint32_t flags = 0;
    uint8_t layout = 0;
    uint32_t count = 0;
    uint32_t first_word = 0;
    uint32_t last_word = 0;
    int matched_bank = -1;
};

struct SlotTrack {
    uint16_t bank = 0xffff;
    uint16_t ord = 0xffff;
    uint32_t samp = 0;
    uint64_t last_adv_ms = 0;
    bool admitted = false;
    bool via_fe = false;
    uint64_t last_good_gain_ms = 0;
};

struct RawVoiceHit {
    int prio = 9;
    uint16_t slot = 0;
    uint16_t ctrl = 0xffff;
    uint16_t out_bufs[4]{0xffff, 0xffff, 0xffff, 0xffff};
    std::string asset;
    uint32_t pos_ms = 0;
    uint32_t rem_ms = 0;
    Cue cue;
};

struct Candidate {
    int prio = 9;      // 0 = Dispatch(fallback), 1 = Officer, 2 = NPC, 3 = Radio
    int sub_prio = 9;
    float gain = 0.0f;
    uint16_t slot = 0;
    const char* bus = "none";
    std::string asset;
    uint32_t pos_ms = 0;
    uint32_t rem_ms = 0;
    std::string formatted;
};

void run_session(pid_t pid, const BankTable& bank_tbl, TrackCache& track_cache, ViceConfig& cfg) {
    GameMem mem;
    mem.pid = pid;

    const GameProfile* detected = detect_game_profile(mem);
    if (!detected) {
        logf("Unsupported GTA VI build on PID %d (neither 01.002.001 nor 01.003.001 signature matched); retrying later",
             static_cast<int>(pid));
        return;
    }
    g_gp = detected;
    logf("Detected GTA VI build %s on PID %d", g_gp->version_name, static_cast<int>(pid));

    SubtitleBridge bridge(mem);
    PoliceCardBridge card(mem, cfg);
    PadBridge pad(mem);
    vicehud_menu::NativeMenuController menu;

    for (int tries = 0; tries < 50 && !g_stop; ++tries) {
        uint64_t sub_mgr = 0, bank_pool = 0;
        if (mem.get(kAddrSubMgrPtr, sub_mgr) && sub_mgr > 0x10000000ULL &&
            mem.get(kAddrBankPoolPtr, bank_pool) && bank_pool > 0x10000000ULL) {
            break;
        }
        usleep(200000);
    }
    if (g_stop) return;

    if (!bridge.install()) {
        logf("Failed to install bottom subtitle stub on PID %d; will retry later", static_cast<int>(pid));
        return;
    }
    const bool has_leonida = (access("/data/leonida", F_OK) == 0) &&
                             (std::strcmp(g_gp->version_name, "01.002.001") == 0);
    const uint64_t session_start_ms = mono_ms();
    uint64_t leonida_seen_ms = 0;
    auto can_install_card = [&](uint64_t now) -> bool {
        uint64_t cur_acq = 0;
        if (!mem.get(kAddrAcqSlot, cur_acq) || cur_acq < 0x400000ULL) return false;
        if (cur_acq == kCardCaveAddr) return true; // already ours (hot-upgrade / re-run)
        if (cur_acq == kAddrAcqOrig) {
            if (!has_leonida) return true;
            // Still original game fn ptr on 01.002.001 with /data/leonida: give LeonidaLoader up to 20s to hook first
            if (now - session_start_ms < 20000ULL) return false;
            logf("PoliceCard: LeonidaLoader wait timed out (20s), installing standalone");
            return true;
        }
        // LeonidaLoader (or another chainable mod) has hooked OnAcquire: wait 1.5s for stability then chain!
        if (leonida_seen_ms == 0) {
            leonida_seen_ms = now;
            logf("PoliceCard: Detected upstream OnAcquire hook 0x%llx, settling 1.5s before chaining",
                 static_cast<unsigned long long>(cur_acq));
            return false;
        }
        return (now - leonida_seen_ms >= 1500ULL);
    };

    if (can_install_card(mono_ms())) {
        card.install(); // Optional graceful fallback to bottom bar if HUD movie not ready yet
    }
    pad.install(); // Optional: enables offline in-game gamepad settings menu (L1+R1+Down)

    uint64_t pool_base = 0;
    uint32_t pool_cnt = 0, pool_stride = 0;
    uint64_t bank_pool = 0, audio_engine = 0;
    {
        uint8_t ph[16]{};
        if (!mem.read(kAddrWavePool, ph, 16) || !mem.get(kAddrBankPoolPtr, bank_pool) ||
            !mem.get(kAddrAudioEngine, audio_engine)) {
            pad.uninstall();
            card.uninstall();
            bridge.uninstall();
            return;
        }
        std::memcpy(&pool_base, ph, 8);
        std::memcpy(&pool_cnt, ph + 8, 4);
        std::memcpy(&pool_stride, ph + 12, 4);
    }
    if (pool_base < 0x10000000ULL || pool_cnt == 0 || pool_cnt > 2048 || pool_stride < 0x100 || pool_stride > 0x1000) {
        logf("Invalid WAVE_POOL: base=0x%llx cnt=%u stride=0x%x",
             static_cast<unsigned long long>(pool_base), pool_cnt, pool_stride);
        pad.uninstall();
        card.uninstall();
        bridge.uninstall();
        return;
    }
    logf("Attached v0.10.2 [%s] PID=%d WAVE_POOL=0x%llx (%u x 0x%x) BANK_POOL=0x%llx AE=0x%llx card=%d pad=%d mode=%s leonida_dir=%d",
         g_gp->version_name,
         static_cast<int>(pid), static_cast<unsigned long long>(pool_base),
         pool_cnt, pool_stride, static_cast<unsigned long long>(bank_pool),
         static_cast<unsigned long long>(audio_engine), card.installed ? 1 : 0, pad.installed ? 1 : 0,
         cfg.police_tactical ? "tactical" : "basic", has_leonida ? 1 : 0);

    bool startup_toast_sent = false;
    uint64_t last_story_visible_ms = 0;
    std::array<uint64_t, 256> ctrl_audio_active_ms{};
    uint32_t seen_cfg_gen = g_cfg_gen.load(std::memory_order_acquire);
    time_t last_cfg_mtime = 0;
    {
        struct stat st_cfg{};
        if (stat(kConfigPath, &st_cfg) == 0) last_cfg_mtime = st_cfg.st_mtime;
    }
    uint64_t last_cfg_poll_ms = mono_ms();
    uint32_t freeze_tid = 0;
    uint32_t freeze_pos_ms = 0;
    uint64_t freeze_last_adv_ms = mono_ms();

    std::unordered_map<uint16_t, CachedBank> bank_cache;
    std::vector<SlotTrack> slots(pool_cnt);
    std::array<uint8_t, 256> mask{};
    std::vector<uint8_t> kinds(pool_cnt, 0);
    uint8_t node_buf[0x120]{};
    uint64_t ae_routes[0x300]{};

    RadioMonitor radio_mon;
    MixerSnapshot mixer_snap;
    StationNameCache station_names;

    // Bottom subtitle anti-flicker presenter state
    uint32_t own_id = 0;
    int own_prio = 9;
    std::vector<std::string> own_lines;
    std::string own_text;
    uint64_t own_shown_ms = 0;
    uint64_t own_expire_ms = 0;
    uint16_t own_npc_slot = 0xffff;
    uint64_t own_npc_lock_until = 0;

    uint32_t last_gt = 0;
    uint64_t last_gt_change_ms = mono_ms();
    uint64_t total_shown_sub = 0;
    uint64_t total_shown_card = 0;
    uint64_t total_shown_lyrics = 0;
    uint64_t total_dropped_radio = 0;
    uint64_t total_dropped_mix = 0;
    uint32_t last_song_tid = 0;
    size_t last_song_cue_idx = static_cast<size_t>(-1);
    uint64_t last_diag_tuned = 0;
    uint8_t last_diag_on = 0xff;
    uint32_t last_diag_tid = 0;
    uint64_t last_stat_ms = mono_ms();
    uint64_t last_card_retry_ms = mono_ms();
    uint64_t last_passenger_mix_ms = 0;
    std::unordered_map<std::string, uint64_t> drop_log_cd;

    auto log_drop = [&](const std::string& key, uint64_t now, const char* reason, float g, uint16_t ctrl) {
        auto it = drop_log_cd.find(key);
        if (it != drop_log_cd.end() && now - it->second < 5000) return;
        drop_log_cd[key] = now;
        if (drop_log_cd.size() > 256) drop_log_cd.clear();
        logf("DROP %s reason=%s g=%.4f ctrl=%u", key.c_str(), reason, g, static_cast<unsigned>(ctrl));
    };

    auto get_bank = [&](uint16_t b) -> const CachedBank* {
        uint64_t res = 0;
        if (!mem.get(bank_pool + static_cast<uint64_t>(b) * kBankStride + 8, res) || res < 0x10000000ULL)
            return nullptr;
        uint64_t refs[3]{};
        if (!mem.read(res + 0x30, refs, sizeof(refs))) return nullptr;
        uint64_t adat_ptr = refs[0];
        uint64_t table_ptr = refs[2];
        if (adat_ptr < 0x10000000ULL || table_ptr < 0x10000000ULL) return nullptr;

        uint32_t hdr[4]{};
        if (!mem.read(adat_ptr, hdr, sizeof(hdr)) || hdr[0] != 0x54414441u) return nullptr;
        uint32_t flags = hdr[1], cnt = hdr[2];
        uint8_t layout = static_cast<uint8_t>((flags >> 16) & 0xffu);
        if (cnt == 0 || cnt > 32768) return nullptr;

        uint32_t first_w = 0, last_w = 0;
        if (!mem.get(table_ptr, first_w)) return nullptr;
        if (cnt > 1) {
            if (!mem.get(table_ptr + static_cast<uint64_t>(cnt - 1) * 4, last_w)) return nullptr;
        } else {
            last_w = first_w;
        }

        auto it = bank_cache.find(b);
        if (it != bank_cache.end() &&
            it->second.adat_ptr == adat_ptr &&
            it->second.table_ptr == table_ptr &&
            it->second.flags == flags &&
            it->second.count == cnt &&
            it->second.first_word == first_w &&
            it->second.last_word == last_w) {
            return &it->second;
        }

        CachedBank cb;
        cb.adat_ptr = adat_ptr;
        cb.table_ptr = table_ptr;
        cb.flags = flags;
        cb.layout = layout;
        cb.count = cnt;
        cb.first_word = first_w;
        cb.last_word = last_w;

        if (layout == 0x02 || (layout == 0x25 && cnt == 2)) {
            std::vector<uint32_t> words(cnt);
            if (!mem.read(table_ptr, words.data(), cnt * 4)) return nullptr;
            BankMatchInfo mi = bank_tbl.match_adat(layout, words);
            cb.matched_bank = mi.bank_idx;
            if (cb.matched_bank >= 0) {
                const auto& br = bank_tbl.banks[cb.matched_bank];
                logf("BANK slot=%u lay=0x%02x -> 0x%llx p=%u hit=%u/%u uniq=%u",
                     static_cast<unsigned>(b), static_cast<unsigned>(layout),
                     static_cast<unsigned long long>(br.bank_val), static_cast<unsigned>(br.prio),
                     mi.hit, static_cast<unsigned>(br.stream_cnt), mi.uniq);
            }
        }
        auto [ins, _] = bank_cache.insert_or_assign(b, std::move(cb));
        return &ins->second;
    };

    while (!g_stop) {
        if (access(kStopPath, F_OK) == 0) {
            logf("Stop sentinel %s detected; exiting cleanly", kStopPath);
            g_stop = 1;
            break;
        }

        uint64_t now = mono_ms();
        uint32_t gt = 0;
        uint8_t p_code = 0, p_user = 0, p_sys = 0, hud_ready = 1;
        if (!mem.get(kAddrGameTimeMs, gt)) {
            logf("Lost process PID %d (game exited)", static_cast<int>(pid));
            pad.installed = false;
            bridge.installed = false;
            card.installed = false;
            break;
        }
        mem.get(kAddrCodePaused, p_code);
        mem.get(kAddrUserPaused, p_user);
        mem.get(kAddrSysPaused, p_sys);
        mem.get(kAddrHudReady, hud_ready);
        if (gt != last_gt) {
            last_gt = gt;
            last_gt_change_ms = now;
        }
        bool paused = (p_code != 0 || p_user != 0 || p_sys != 0 || (now - last_gt_change_ms > 250));

        // Hot-reload ViceConfig from Web Settings UI (g_cfg_gen) or direct /data/vicehud/config.ini edits
        if (now - last_cfg_poll_ms >= 500ULL) {
            last_cfg_poll_ms = now;
            uint32_t cur_gen = g_cfg_gen.load(std::memory_order_acquire);
            bool reloaded = false;
            if (cur_gen != seen_cfg_gen) {
                pthread_mutex_lock(&g_cfg_mtx);
                cfg = g_shared_cfg;
                pthread_mutex_unlock(&g_cfg_mtx);
                seen_cfg_gen = cur_gen;
                struct stat st_cfg{};
                if (stat(kConfigPath, &st_cfg) == 0) last_cfg_mtime = st_cfg.st_mtime;
                reloaded = true;
            } else {
                struct stat st_cfg{};
                if (stat(kConfigPath, &st_cfg) == 0 && st_cfg.st_mtime != last_cfg_mtime) {
                    last_cfg_mtime = st_cfg.st_mtime;
                    ViceConfig tmp = cfg;
                    if (tmp.load(kConfigPath)) {
                        cfg = tmp;
                        pthread_mutex_lock(&g_cfg_mtx);
                        g_shared_cfg = cfg;
                        pthread_mutex_unlock(&g_cfg_mtx);
                        reloaded = true;
                    }
                }
            }
            if (reloaded) {
                if (menu.is_open() && card.installed) {
                    card.render_menu_frame(menu.build_view(cfg));
                } else {
                    card.on_config_reloaded(now);
                }
                logf("Config hot-reloaded (en=%d pol=%s pscale=%.2f lyr=%d lscale=%.2f npc_g=%.3f npc_lines=%d combo=%d)",
                     cfg.enabled ? 1 : 0, cfg.police_tactical ? "tactical" : "basic", cfg.police_font_scale,
                     cfg.lyrics_enabled ? 1 : 0, cfg.lyrics_font_scale, cfg.npc_min_gain, cfg.npc_max_lines, cfg.menu_combo);
            }
        }

        // Retry attaching GFx card if HUD wasn't ready at launch (respecting LeonidaLoader timing gate),
        // or heal if HUD movie reloaded (e.g. save load). Also send startup toast on first live gameplay frame!
        if (!paused && hud_ready != 0) {
            if (!startup_toast_sent) {
                startup_toast_sent = true;
                std::string toast = std::string("~HC_0x") + kColorDispatch + "~ViceHUD Native v0.10.2~s~ 已启动";
                if (cfg.menu_combo >= 0 && cfg.menu_combo <= 4) {
                    toast += " · ";
                    toast += vicehud_menu::NativeMenuController::combo_label(cfg.menu_combo);
                    toast += "打开设置";
                }
                uint32_t tid = bridge.submit(toast, 3000);
                if (tid) {
                    // Track toast as own_id so inspect_sub_mgr does NOT misclassify it as story_visible!
                    own_id = tid;
                    own_prio = -1;
                    own_lines = {toast};
                    own_text = toast;
                    own_shown_ms = now;
                    own_expire_ms = now + 3000ULL;
                }
            }
            if (!card.installed && now - last_card_retry_ms >= 1000) {
                last_card_retry_ms = now;
                if (can_install_card(now)) {
                    card.install();
                }
            } else if (card.installed) {
                card.check_hud_health(now);
            }
        }

        // ---- In-Game Native 4K GFx Gamepad Settings Menu (pure offline, zero PKG, 500ms anti-lockout watchdog) ----
        if (pad.installed && card.installed) {
            vicehud_menu::PadSample ps{};
            if (pad.poll(ps)) {
                bool can_open_menu = (!paused && hud_ready != 0 && ps.connected);
                auto mo = menu.update(ps, can_open_menu, cfg, now);
                pad.apply_suppress(mo.suppress_mask, ps.pad_ticks);
                if (mo.opened_now) {
                    if (own_id) {
                        bridge.withdraw(own_id);
                        own_id = 0;
                        own_prio = 9;
                        own_lines.clear();
                        own_text.clear();
                    }
                    card.enter_menu_mode();
                    card.render_menu_frame(menu.build_view(cfg));
                    logf("NativeMenu: Opened via gamepad combo (mode=%d)", cfg.menu_combo);
                } else if (mo.closed_now) {
                    cfg.save(kConfigPath);
                    pthread_mutex_lock(&g_cfg_mtx);
                    g_shared_cfg = cfg;
                    pthread_mutex_unlock(&g_cfg_mtx);
                    seen_cfg_gen = g_cfg_gen.fetch_add(1u, std::memory_order_acq_rel) + 1u;
                    struct stat st_cfg{};
                    if (stat(kConfigPath, &st_cfg) == 0) last_cfg_mtime = st_cfg.st_mtime;
                    card.exit_menu_mode(now);
                    logf("NativeMenu: Saved config.ini & closed cleanly");
                } else if (mo.need_render && menu.is_open()) {
                    card.render_menu_frame(menu.build_view(cfg));
                }
                if (menu.is_open()) {
                    usleep(20000);
                    continue;
                }
            }
        }

        SubMgrState sm = inspect_sub_mgr(mem, own_id);
        if (own_id && sm.ok && !sm.own_visible && now > own_expire_ms) {
            own_id = 0;
            own_prio = 9;
            own_lines.clear();
            own_text.clear();
        }

        // Hide left card & lyrics cleanly on pause / map / menu / HUD hidden
        bool hide_card = (paused || hud_ready == 0);

        if (paused) {
            if (own_id) {
                bridge.withdraw(own_id);
                own_id = 0;
                own_prio = 9;
                own_lines.clear();
                own_text.clear();
            }
            card.sync(now, hide_card);
            usleep(40000);
            continue;
        }

        // Story subtitle visible: immediately yield bottom native subtitle bar (never overwrite story lines!),
        // while keeping WavePool scan, left police card, and right lyrics alive (unless lyrics_hide_on_story=true).
        const bool story_active = (sm.ok && sm.story_visible);
        if (story_active) {
            last_story_visible_ms = now;
            if (own_id) {
                bridge.withdraw(own_id);
                own_id = 0;
                own_prio = 9;
                own_lines.clear();
                own_text.clear();
            }
        }

        size_t mask_bytes = (pool_cnt + 7) / 8;
        if (!mem.read(kAddrActiveMask, mask.data(), mask_bytes) ||
            !mem.read(kAddrNodeKinds, kinds.data(), pool_cnt)) {
            card.sync(now, hide_card);
            usleep(25000);
            continue;
        }
        bool have_routes = mem.read(audio_engine + 0x1b80, ae_routes, sizeof(ae_routes));
        radio_mon.begin_tick(mem);

        std::vector<RawVoiceHit> raw_hits;
        raw_hits.reserve(16);

        for (uint32_t j = 0; j < pool_cnt; ++j) {
            if (!(mask[j >> 3] & (1u << (j & 7u)))) {
                slots[j] = SlotTrack{};
                continue;
            }
            if (kinds[j] != 0) continue;

            if (!mem.read(pool_base + static_cast<uint64_t>(j) * pool_stride, node_buf, sizeof(node_buf)))
                continue;
            uint64_t vt = 0, dec = 0;
            std::memcpy(&vt, node_buf, 8);
            std::memcpy(&dec, node_buf + 0x60, 8);
            if (vt != kAddrWaveVtable || dec == 0) continue;

            uint16_t out_bufs[4]{0xffff, 0xffff, 0xffff, 0xffff};
            std::memcpy(out_bufs, node_buf + 0x08, 8);
            if (out_bufs[0] == 0xffff && out_bufs[1] == 0xffff) continue;

            uint16_t route_slot = 0xffff, ctrl = 0xffff, bank = 0xffff, ord = 0xffff;
            std::memcpy(&route_slot, node_buf + 0x32, 2);
            std::memcpy(&ctrl, node_buf + 0x34, 2);
            std::memcpy(&bank, node_buf + 0x68, 2);
            std::memcpy(&ord,  node_buf + 0x6a, 2);

            uint32_t c0 = 0;
            std::memcpy(&c0, node_buf + 0xc0, 4);
            // Mono speech (police/NPC, ctrl==0xffff) uses c0==1 & (flags&3)==2;
            // ALL radio controller streams (ctrl<256: DJ chatter, commercials, talk shows — both lay=0x02 and lay=0x25, mono or stereo)
            // are admitted with c0==1 or c0==2 so stereo DJ/ads/talk shows are never dropped!
            bool is_radio_ctrl = (ctrl < 256u && (c0 == 1u || c0 == 2u));
            if (!is_radio_ctrl && (c0 != 1u || (node_buf[0x117] & 3u) != 2u)) continue;

            if (have_routes && route_slot < 0x300) {
                uint16_t hi = static_cast<uint16_t>((ae_routes[route_slot] >> 32) & 0xffffu);
                if ((hi & 0x7fffu) == 0x7fffu || (hi & 0x8000u) != 0) continue;
            }

            uint16_t rate = 0, ch = 1;
            uint32_t samp = 0, len = 0;
            std::memcpy(&ch,   node_buf + 0x78, 2);
            std::memcpy(&samp, node_buf + 0xac, 4);
            std::memcpy(&rate, node_buf + 0xbc, 2);
            std::memcpy(&len,  node_buf + 0xd8, 4);
            if (bank >= 32768 || rate < 8000 || len == 0 || samp >= len) continue;

            auto& st = slots[j];
            bool same_clip = (st.bank == bank && st.ord == ord && samp >= st.samp);
            bool advancing = (same_clip && samp > st.samp);
            if (!same_clip) {
                st.last_adv_ms = 0;
                st.admitted = false;
                st.via_fe = false;
                st.last_good_gain_ms = 0;
            }
            st.bank = bank;
            st.ord = ord;
            st.samp = samp;
            if (advancing) st.last_adv_ms = now;
            if (st.last_adv_ms == 0 || now - st.last_adv_ms > 160) continue;
            if (ctrl < ctrl_audio_active_ms.size()) {
                ctrl_audio_active_ms[ctrl] = now;
            }

            const CachedBank* cb = get_bank(bank);
            if (!cb || cb->matched_bank < 0 || ord >= cb->count) continue;
            if (cb->layout == 0x25 && ord != 1) continue;

            uint32_t raw_word = 0;
            if (!mem.get(cb->table_ptr + static_cast<uint64_t>(ord) * 4, raw_word)) continue;
            uint32_t sid = raw_word & 0x1fffffffu;

            int prio = -1;
            std::string asset;
            if (!bank_tbl.lookup_asset(cb->matched_bank, sid, ord, prio, asset)) continue;

            auto tr = track_cache.find(prio, asset);
            if (!tr || tr->cues.empty()) continue;

            uint32_t denom = rate;
            if (cb->layout == 0x25 && ch >= 1 && ch <= 2) denom = rate * ch;
            uint32_t pos_ms = static_cast<uint32_t>((static_cast<uint64_t>(samp) * 1000ULL) / denom);
            uint32_t dur_ms = static_cast<uint32_t>((static_cast<uint64_t>(len) * 1000ULL) / denom);

            for (const auto& cue : tr->cues) {
                uint32_t ce = cue.end > cue.start ? cue.end : dur_ms;
                if (pos_ms + 120 >= cue.start && pos_ms <= ce + 150) {
                    uint32_t rem = (ce > pos_ms) ? (ce - pos_ms) : 450u;
                    if (rem < 450u) rem = 450u;
                    RawVoiceHit rh{};
                    rh.prio = prio;
                    rh.slot = static_cast<uint16_t>(j);
                    rh.ctrl = ctrl;
                    std::memcpy(rh.out_bufs, out_bufs, sizeof(out_bufs));
                    rh.asset = std::move(asset);
                    rh.pos_ms = pos_ms;
                    rh.rem_ms = rem;
                    rh.cue = cue;
                    raw_hits.push_back(std::move(rh));
                    break;
                }
            }
        }

        // Build MixerSnapshot on ticks with actual matched voice hits, OR every 150ms in passenger seat
        // to resolve partner-driven car radio lane from RadioMgr+0x980 (saves 80%+ idle kernel IPC!)
        bool need_passenger_mix = radio_mon.needs_passenger_resolve() && (now - last_passenger_mix_ms >= 150ULL);
        bool have_mix = false;
        if (!raw_hits.empty() || need_passenger_mix) {
            have_mix = mixer_snap.build(mem, pool_base, pool_cnt, pool_stride, mask.data(), kinds.data());
            if (have_mix && radio_mon.needs_passenger_resolve()) {
                last_passenger_mix_ms = now;
                radio_mon.resolve_passenger_station(mem, mixer_snap.radio_lane_gains(), now);
            }
        }

        // ---- Right-Side Native 4K GFx Continuous Scrolling Bilingual Lyrics + Song Banner ----
        const bool hide_lyrics_for_story =
            cfg.lyrics_hide_on_story && last_story_visible_ms != 0 && (now - last_story_visible_ms < 2500ULL);
        if (card.installed && cfg.lyrics_enabled && hide_lyrics_for_story) {
            card.fade_out_lyrics(260u, now);
        } else if (card.installed && cfg.lyrics_enabled) {
            std::shared_ptr<const Track> song_tr;
            StationProbeDiag diag{};
            ActiveSong song = radio_mon.detect_active_song(mem, audio_engine, ae_routes, have_routes,
                                                           track_cache, song_tr, &diag);
            if (diag.tuned_sp != last_diag_tuned || diag.radio_on != last_diag_on || diag.tid != last_diag_tid) {
                last_diag_tuned = diag.tuned_sp;
                last_diag_on = diag.radio_on;
                last_diag_tid = diag.tid;
                logf("RADIO STATE tuned=0x%llx on=%u ctrl=%u st=0x%08x tcnt=%u tid=%08x vhi=%d pos=%ums/%ums",
                     static_cast<unsigned long long>(diag.tuned_sp), static_cast<unsigned>(diag.radio_on),
                     static_cast<unsigned>(diag.ctrl), diag.st_hash, diag.tcnt, diag.tid,
                     diag.in_vhi ? 1 : 0, diag.pos_ms, diag.dur_ms);
            }

            // Double-lock lyrics: live WavePool audio stream + playback clock Freeze Guard (auto-clears stalled track)
            bool clock_advancing = false;
            if (song.active) {
                if (song.track_id != freeze_tid || song.pos_ms != freeze_pos_ms) {
                    freeze_tid = song.track_id;
                    freeze_pos_ms = song.pos_ms;
                    freeze_last_adv_ms = now;
                }
                clock_advancing = (now - freeze_last_adv_ms <= 1800ULL);
            } else {
                freeze_tid = 0;
            }
            bool song_audio_live = song.active && clock_advancing &&
                                   song.ctrl < ctrl_audio_active_ms.size() &&
                                   ctrl_audio_active_ms[song.ctrl] != 0 &&
                                   (now - ctrl_audio_active_ms[song.ctrl] <= 1200ULL);
            if (song_audio_live && song_tr && !song_tr->cues.empty()) {
                if (song.track_id != last_song_tid) {
                    last_song_tid = song.track_id;
                    last_song_cue_idx = static_cast<size_t>(-1);
                    const TrackMeta* tm = find_track_meta(song.track_id);
                    std::string title  = tm ? tm->title  : std::string{};
                    std::string artist = tm ? tm->artist : std::string{};
                    std::string stname = station_names.resolve(mem, song.station_hash);
                    card.on_song_start(song.track_id, title, artist, stname, now);
                    logf("MUSIC START st=0x%08x(%s) ctrl=%u tuned=%d tid=%08x '%s - %s' pos=%ums/%ums cues=%zu",
                         song.station_hash, stname.c_str(), static_cast<unsigned>(song.ctrl), song.is_tuned ? 1 : 0,
                         song.track_id, title.c_str(), artist.c_str(), song.pos_ms, song.dur_ms, song_tr->cues.size());
                }
                const auto& cues = song_tr->cues;
                auto find_next_real = [&](size_t from) -> size_t {
                    for (size_t k = from; k < cues.size(); ++k) {
                        if (!is_stage_direction_cue(cues[k])) return k;
                    }
                    return static_cast<size_t>(-1);
                };
                auto find_prev_real = [&](size_t before) -> size_t {
                    for (size_t k = before; k > 0; --k) {
                        if (!is_stage_direction_cue(cues[k - 1])) return k - 1;
                    }
                    return static_cast<size_t>(-1);
                };
                size_t prev_i = static_cast<size_t>(-1);
                size_t cur_i  = static_cast<size_t>(-1);
                size_t nxt_i  = static_cast<size_t>(-1);
                for (size_t ci = 0; ci < cues.size(); ++ci) {
                    if (is_stage_direction_cue(cues[ci])) continue;
                    uint32_t cs = static_cast<uint32_t>(cues[ci].start);
                    uint32_t ce = static_cast<uint32_t>(cues[ci].end);
                    size_t next_real = find_next_real(ci + 1);
                    // Continuous lyrics timeline: keep current line on screen seamlessly across normal phrasing gaps (<= 8.5s);
                    // only fade out into instrumental interlude when silence between sung lines exceeds 8.5s!
                    uint32_t hold_end = ce + 1200u;
                    if (next_real != static_cast<size_t>(-1)) {
                        uint32_t ns = static_cast<uint32_t>(cues[next_real].start);
                        if (ns > ce && ns - ce <= 8500u) {
                            hold_end = (ns > 180u) ? (ns - 180u) : ns;
                        } else if (ns > ce) {
                            hold_end = std::min(ce + 1200u, ns > 180u ? ns - 180u : ns);
                        }
                    }
                    if (song.pos_ms + 180u >= cs && song.pos_ms <= hold_end) {
                        cur_i = ci;
                        size_t pr = find_prev_real(ci);
                        if (pr != static_cast<size_t>(-1) &&
                            cs <= static_cast<uint32_t>(cues[pr].end) + 15000u) {
                            prev_i = pr;
                        }
                        if (next_real != static_cast<size_t>(-1) &&
                            static_cast<uint32_t>(cues[next_real].start) <= ce + 18000u) {
                            nxt_i = next_real;
                        }
                        break;
                    }
                    if (cs > song.pos_ms) {
                        if (cs - song.pos_ms <= 3500u) nxt_i = ci;
                        break;
                    }
                }

                LyricCueInput prev_in{}, cur_in{}, nxt_in{};
                if (prev_i != static_cast<size_t>(-1)) {
                    prev_in = {true, prev_i, cues[prev_i].text, cues[prev_i].original};
                }
                if (cur_i != static_cast<size_t>(-1)) {
                    cur_in = {true, cur_i, cues[cur_i].text, cues[cur_i].original};
                    if (cur_i != last_song_cue_idx) {
                        last_song_cue_idx = cur_i;
                        ++total_shown_lyrics;
                        if (total_shown_lyrics <= 10 || cur_i == 0) {
                            logf("LYRIC tid=%08x @%ums [%zu] -> %s", song.track_id, song.pos_ms, cur_i,
                                 (!cur_in.zh.empty() ? cur_in.zh : cur_in.en).c_str());
                        }
                    }
                }
                if (nxt_i != static_cast<size_t>(-1)) {
                    nxt_in = {true, nxt_i, cues[nxt_i].text, cues[nxt_i].original};
                }
                card.update_scrolling_lyrics(song.track_id, prev_in, cur_in, nxt_in, now);
            } else {
                if (last_song_tid != 0) {
                    logf("MUSIC STOP tid=%08x", last_song_tid);
                    last_song_tid = 0;
                    last_song_cue_idx = static_cast<size_t>(-1);
                }
                card.on_song_stop(now);
            }
        }

        std::vector<Candidate> cands;
        if (!raw_hits.empty()) {
            cands.reserve(raw_hits.size());

            for (const auto& h : raw_hits) {
                auto& st = slots[h.slot];
                VoiceMixInfo mv = have_mix ? mixer_snap.query_voice(mem, h.slot, h.out_bufs) : VoiceMixInfo{};

                if (h.prio == 2) {
                    float rad_g = (have_mix && mv.in_mixer) ? mv.gain_radio : 0.0f;
                    RadioCheck rc = radio_mon.check(mem, h.ctrl, rad_g, cfg.radio_world_gain);
                    if (!rc.active) {
                        ++total_dropped_radio;
                        log_drop("p2:" + h.asset, now, "radio_off", rad_g, h.ctrl);
                        continue;
                    }
                    float g = rc.is_tuned ? std::max(rad_g, 1.0f) : rad_g;
                    cands.push_back({3, rc.is_tuned ? 0 : 1, g, h.slot, rc.is_tuned ? "RadioTuned" : "RadioWorld",
                                     h.asset, h.pos_ms, h.rem_ms, format_bottom_cue(2, h.cue)});
                    continue;
                }

                if (h.prio == 0) {
                    bool ok = false;
                    bool via_fe = false;
                    float eff_g = 0.0f;
                    const char* bus_nm = "NoAE";

                    if (have_mix) {
                        if (mv.in_mixer) {
                            float pol_thr = st.admitted ? cfg.pol_keep_gain : cfg.pol_min_gain;
                            if (mv.has_fe && mv.gain_fe >= kMinGainScannerFE) {
                                ok = true; via_fe = true; eff_g = mv.gain_fe; bus_nm = "ScannerFE";
                            } else if (mv.has_speech && mv.gain_speech >= pol_thr) {
                                ok = true; eff_g = mv.gain_speech; bus_nm = "Speech";
                            } else if (mv.has_pos && !mv.pos_blocked_or_closed && mv.gain_pos >= kMinGainScannerPos) {
                                ok = true; eff_g = mv.gain_pos; bus_nm = "ScannerPos";
                            } else if (mv.has_spchdsp && ((!mv.has_pos && mv.gain_spchdsp >= pol_thr) || mv.gain_spchdsp >= 0.08f)) {
                                ok = true; eff_g = mv.gain_spchdsp; bus_nm = "SpchDsp";
                            }
                        }
                        // Hysteresis grace: keep an already-admitted active line across brief dip
                        if (!ok && st.admitted && st.last_good_gain_ms && now - st.last_good_gain_ms <= cfg.hysteresis_ms) {
                            ok = true;
                            via_fe = st.via_fe;
                            eff_g = cfg.pol_keep_gain;
                            bus_nm = "Hold";
                        }
                    } else {
                        ok = true; eff_g = 0.5f;
                    }

                    if (!ok) {
                        ++total_dropped_mix;
                        float best_g = std::max({mv.gain_fe, mv.gain_speech, mv.gain_pos, mv.gain_spchdsp});
                        const char* why = !mv.in_mixer ? "no_mix"
                                          : (mv.pos_blocked_or_closed ? "scannerpos_closed"
                                          : (mv.has_pos ? "scannerpos_low" : "police_gain_low"));
                        log_drop("p0:" + h.asset, now, why, best_g, h.ctrl);
                        continue;
                    }
                    st.admitted = true;
                    if (via_fe) st.via_fe = true;
                    if (std::strcmp(bus_nm, "Hold") != 0) st.last_good_gain_ms = now;

                    // Route Police Radio (Dispatch / Air Unit / Military / Intercom / ScannerFE) to Left Tactical Card!
                    PoliceRoleStyle rs = classify_police_role(h.cue, via_fe);
                    if (rs.is_radio_role && card.installed) {
                        uint32_t hold_ms = std::max<uint32_t>(h.rem_ms + 4500u, 7500u);
                        uint32_t bar_rgb = rs.bar_rgb;
                        std::string tag_hex = rs.tag_hex;
                        if (cfg.police_tactical) {
                            PoliceTacticalUpdate tev = classify_tactical_event(h.cue.role, h.cue.text, h.cue.original);
                            bar_rgb = tev.bar_rgb;
                            tag_hex = tev.tag_hex;
                            card.apply_tactical_event(tev, now);
                        }
                        card.push_entry(rs.tag, h.cue.text, bar_rgb, tag_hex, rs.urgency, hold_ms, now);
                        ++total_shown_card;
                        log_drop("card:" + h.asset, now, bus_nm, eff_g, h.ctrl);
                        continue;
                    }

                    int bprio = rs.is_radio_role ? 0 : 1;
                    int sp = via_fe ? 0 : 1;
                    cands.push_back({bprio, sp, eff_g, h.slot, bus_nm, h.asset, h.pos_ms, h.rem_ms,
                                     format_bottom_cue(0, h.cue)});
                    continue;
                }

                // prio == 1 (NPC) with configurable off/1/2 line limit, distance threshold, hysteresis & active-speaker lock
                if (cfg.npc_max_lines <= 0) {
                    continue;
                }
                float npc_g = 0.0f;
                bool npc_ok = false;
                const char* npc_bus = "NoAE";
                const float npc_min_thr = cfg.npc_min_gain;
                const float npc_keep_thr = cfg.npc_keep_gain;
                if (have_mix) {
                    if (mv.in_mixer) {
                        npc_g = std::max(mv.gain_speech, mv.gain_spchdsp);
                        float thr = st.admitted ? npc_keep_thr : npc_min_thr;
                        if (npc_g >= thr) {
                            npc_ok = true;
                            npc_bus = mv.primary_bus;
                            st.last_good_gain_ms = now;
                        }
                    }
                    if (!npc_ok && st.admitted && st.last_good_gain_ms && now - st.last_good_gain_ms <= cfg.hysteresis_ms) {
                        npc_ok = true;
                        npc_g = npc_keep_thr;
                        npc_bus = "Hold";
                    }
                } else {
                    npc_ok = true; npc_g = 0.5f;
                }
                if (!npc_ok) {
                    ++total_dropped_mix;
                    log_drop("p1:" + h.asset, now, mv.in_mixer ? "npc_gain_low" : "no_mix", npc_g, h.ctrl);
                    continue;
                }
                st.admitted = true;
                float sort_g = npc_g;
                if (h.slot == own_npc_slot && now < own_npc_lock_until) {
                    sort_g += 0.15f; // Active-speaker lock: finish current pedestrian's conversation before switching
                }
                cands.push_back({2, 0, sort_g, h.slot, npc_bus, h.asset, h.pos_ms, h.rem_ms,
                                 format_bottom_cue(1, h.cue)});
            }
        }

        // Sync Left Tactical Police Radio Card
        card.sync(now, hide_card);

        // ---- Bottom Native Subtitle Bar: Anti-Flicker 4-Piece Scheduler ----
        std::sort(cands.begin(), cands.end(), [](const Candidate& a, const Candidate& b) {
            if (a.prio != b.prio) return a.prio < b.prio;
            if (a.sub_prio != b.sub_prio) return a.sub_prio < b.sub_prio;
            if (std::fabs(a.gain - b.gain) > 1e-4f) return a.gain > b.gain;
            if (a.asset != b.asset) return a.asset < b.asset;
            return a.slot < b.slot;
        });

        bool has_speech = (!cands.empty() && cands[0].prio <= 2);
        std::vector<std::string> lines;
        uint32_t desired_rem = 0;
        const Candidate* primary = nullptr;

        const size_t max_lines = (!cands.empty() && cands[0].prio == 2)
                                     ? static_cast<size_t>(cfg.npc_max_lines)
                                     : 2u;

        // Sticky Line Order: if an already-displayed line is still active among same/top priority candidates, keep it first!
        if (!own_lines.empty() && now < own_expire_ms) {
            for (const auto& ol : own_lines) {
                for (const auto& c : cands) {
                    if (has_speech && c.prio >= 3) break;
                    if (c.formatted == ol) {
                        // Only keep sticky if no strictly higher-priority candidate preempts it
                        if (!cands.empty() && cands[0].prio < c.prio) break;
                        if (std::find(lines.begin(), lines.end(), c.formatted) == lines.end()) {
                            if (!primary) primary = &c;
                            lines.push_back(c.formatted);
                            desired_rem = std::max(desired_rem, c.rem_ms);
                        }
                        break;
                    }
                }
                if (lines.size() >= max_lines) break;
            }
        }

        // Fill remaining slot(s), avoiding cluttering a long line (>105 bytes) with a lower-priority 2nd line
        for (const auto& c : cands) {
            if (lines.size() >= max_lines) break;
            if (has_speech && c.prio >= 3) break;
            if (std::find(lines.begin(), lines.end(), c.formatted) != lines.end()) continue;
            if (!lines.empty()) {
                if (lines[0].size() >= 105 && primary && c.prio > primary->prio) continue;
                if (lines[0].size() >= 135) break; // already a long multi-wrap monologue
            }
            if (!primary) primary = &c;
            lines.push_back(c.formatted);
            desired_rem = std::max(desired_rem, c.rem_ms);
            if (lines.size() >= max_lines) break;
        }

        // Anti-Flicker Rule: If desired lines are a pure subset of currently visible own_lines (e.g. A~n~B -> A),
        // DO NOT withdraw+resubmit while still within expiry!
        bool is_subset_of_current = false;
        if (own_id != 0 && !lines.empty() && lines.size() < own_lines.size() && now < own_expire_ms) {
            is_subset_of_current = true;
            for (const auto& l : lines) {
                if (std::find(own_lines.begin(), own_lines.end(), l) == own_lines.end()) {
                    is_subset_of_current = false;
                    break;
                }
            }
        }

        std::string desired;
        for (size_t i = 0; i < lines.size(); ++i) {
            if (i > 0) desired += "~n~";
            desired += lines[i];
        }

        // Priority hold + minimum dwell time (1400ms for NPCs to avoid crowd thrashing, 700ms for police/radio)
        const uint64_t min_dwell_ms = (own_prio == 2) ? 1400ULL : 700ULL;
        bool hold_higher_prio = (own_id != 0 && primary != nullptr && primary->prio > own_prio && now < own_expire_ms);
        bool hold_min_dwell   = (own_id != 0 && primary != nullptr && primary->prio == own_prio &&
                                 now < own_expire_ms && (now - own_shown_ms) < min_dwell_ms &&
                                 (own_lines.empty() || std::find(lines.begin(), lines.end(), own_lines[0]) == lines.end()));

        if (!story_active && !desired.empty() && desired != own_text && !is_subset_of_current && !hold_higher_prio && !hold_min_dwell) {
            uint32_t submit_dur = desired_rem + 500u;
            if (primary && primary->prio == 0 && submit_dur < 2800u) submit_dur = 2800u; // fallback dispatch hold
            if (own_id) bridge.withdraw(own_id);
            uint32_t rid = bridge.submit(desired, submit_dur);
            if (rid) {
                own_id = rid;
                own_prio = primary ? primary->prio : 9;
                own_lines = lines;
                own_text = desired;
                own_shown_ms = now;
                own_expire_ms = now + submit_dur;
                if (primary && primary->prio == 2) {
                    own_npc_slot = primary->slot;
                    own_npc_lock_until = now + std::max<uint64_t>(submit_dur, 4000ULL);
                }
                ++total_shown_sub;
                if (primary) {
                    logf("SHOW id=%u p=%d bus=%s g=%.3f %s @%ums rem=%ums -> %s",
                         rid, primary->prio, primary->bus, primary->gain, primary->asset.c_str(),
                         primary->pos_ms, primary->rem_ms, desired.c_str());
                }
            }
        }

        if (now - last_stat_ms >= 30000) {
            last_stat_ms = now;
            logf("Heartbeat v0.10.2 [%s]: PID=%d card=%d pad=%d banks=%zu sub=%llu card_ev=%llu lyr=%llu drop_rad=%llu drop_mix=%llu",
                 g_gp->version_name,
                 static_cast<int>(pid), card.installed ? 1 : 0, pad.installed ? 1 : 0, bank_cache.size(),
                 static_cast<unsigned long long>(total_shown_sub),
                 static_cast<unsigned long long>(total_shown_card),
                 static_cast<unsigned long long>(total_shown_lyrics),
                 static_cast<unsigned long long>(total_dropped_radio),
                 static_cast<unsigned long long>(total_dropped_mix));
        }

        usleep(25000);
    }

    if (own_id) bridge.withdraw(own_id);
    if (menu.is_open()) {
        menu.force_close(mono_ms());
        card.exit_menu_mode(mono_ms());
    }
    pad.uninstall();
    card.uninstall();
    bridge.uninstall();
}

} // namespace

int main() {
    signal(SIGTERM, on_signal);
    signal(SIGINT, on_signal);

    mkdir("/data/vicehud", 0777);

    // Singleton guard: gracefully stop any previous ViceHUD-Native instance before taking over
    pid_t my_pid = getpid();
    {
        FILE* pf = fopen(kPidPath, "rb");
        if (pf) {
            long prev = 0;
            if (fscanf(pf, "%ld", &prev) == 1 && prev > 0 && static_cast<pid_t>(prev) != my_pid) {
                pid_t old_pid = static_cast<pid_t>(prev);
                if (kill(old_pid, 0) == 0) {
                    kill(old_pid, SIGTERM);
                    for (int i = 0; i < 30; ++i) {
                        if (kill(old_pid, 0) != 0) break;
                        usleep(50000);
                    }
                }
            }
            fclose(pf);
        }
        pf = fopen(kPidPath, "wb");
        if (pf) {
            fprintf(pf, "%d\n", static_cast<int>(my_pid));
            fclose(pf);
        }
    }

    g_log = fopen(kLogPath, "wb");
    logf("ViceHUD Native PS5 v0.10.2 starting (pid=%d, multi-title PPSA* + dual-build 01.002.001 + 01.003.001 standalone payload)", static_cast<int>(my_pid));

    ViceConfig cfg;
    if (cfg.load(kConfigPath)) {
        logf("Loaded config %s (police=%s pscale=%.2f lyrics=%d lscale=%.2f npc_g=%.3f reduced_motion=%d)",
             kConfigPath, cfg.police_tactical ? "tactical" : "basic", cfg.police_font_scale,
             cfg.lyrics_enabled ? 1 : 0, cfg.lyrics_font_scale, cfg.npc_min_gain, cfg.reduced_motion ? 1 : 0);
    } else {
        cfg.save(kConfigPath);
        logf("Created default config %s (police=tactical, lyrics=bilingual+scroll)", kConfigPath);
    }
    pthread_mutex_lock(&g_cfg_mtx);
    g_shared_cfg = cfg;
    pthread_mutex_unlock(&g_cfg_mtx);

    vicehud_web::WebSettingsServer web_srv;
    if (web_srv.start(&g_shared_cfg, &g_cfg_mtx, &g_cfg_gen, &g_stop, kConfigPath)) {
        logf("Web Settings UI listening on http://<PS5-IP>:%u/ (optional LAN hot-reload)",
             static_cast<unsigned>(vicehud_web::kWebPort));
    } else {
        logf("Web Settings UI unavailable (offline/port busy); continuing in pure offline mode");
    }

    if (access(kStopPath, F_OK) == 0) {
        unlink(kStopPath);
    }

    BankTable bank_tbl;
    if (!bank_tbl.load(kVhbPath)) {
        logf("FATAL: cannot load bank table %s", kVhbPath);
        if (g_log) fclose(g_log);
        return 1;
    }
    logf("Loaded %s: %zu banks, %zu stream entries", kVhbPath, bank_tbl.banks.size(), bank_tbl.streams.size());

    std::unique_ptr<Index> index;
    try {
        index = std::make_unique<Index>(kVhiPath);
    } catch (const std::exception& e) {
        logf("FATAL: cannot open %s: %s", kVhiPath, e.what());
        if (g_log) fclose(g_log);
        return 1;
    }
    logf("Loaded %s successfully", kVhiPath);
    TrackCache track_cache(*index);

    while (!g_stop) {
        if (access(kStopPath, F_OK) == 0) {
            logf("Stop sentinel %s detected; exiting", kStopPath);
            break;
        }
        char tid[16]{};
        pid_t pid = find_gta6_pid(tid);
        if (pid > 0) {
            logf("Found GTA VI (%s) PID=%d", tid[0] ? tid : "PPSA*", static_cast<int>(pid));
            run_session(pid, bank_tbl, track_cache, cfg);
            if (!g_stop) sleep(3);
        } else {
            sleep(2);
        }
    }

    web_srv.stop();
    logf("ViceHUD Native PS5 v0.10.2 stopped cleanly");
    if (g_log) fclose(g_log);
    {
        FILE* pf = fopen(kPidPath, "rb");
        if (pf) {
            long cur = 0;
            bool is_mine = (fscanf(pf, "%ld", &cur) == 1 && static_cast<pid_t>(cur) == my_pid);
            fclose(pf);
            if (is_mine) unlink(kPidPath);
        }
    }
    return 0;
}
