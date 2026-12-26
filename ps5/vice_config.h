#pragma once
// Persistent user configuration (/data/vicehud/config.ini) & Veyra Police Event State Machine
// Shared by v0.8.0 hot-reloadable HUD, Web Settings UI (port 10271), and Tactical Police Mode.

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <string>

struct ViceConfig {
    bool enabled = true;
    bool police_tactical = true;    // false = Basic (v0.5.3 smoke strips), true = Tactical (animations + state machine)
    float police_bg_alpha = 0.42f;
    float police_x = 86.0f;
    float police_y = 606.0f;
    float police_font_scale = 1.0f; // Proportional scale (0.80..2.50): font, width & spacing scale together

    bool lyrics_enabled = true;
    bool lyrics_bilingual = true;
    bool lyrics_scroll = true;
    bool lyrics_show_prev = true;   // true = prev+cur+next scrolling, false = cur+next only
    bool lyrics_banner = true;
    bool lyrics_hide_on_story = false; // false = keep lyrics during phone calls / story dialogue (default), true = auto-hide with 2.5s debounce
    uint32_t lyrics_anim_ms = 280u;
    float lyrics_x = 2480.0f;
    float lyrics_y = 824.0f;
    float lyrics_font_scale = 1.0f; // Proportional scale (0.80..2.50): lyrics + song/station banner scale together

    float npc_min_gain = 0.045f;    // Minimum audible gain for NPC speech (higher = closer only)
    float npc_keep_gain = 0.022f;   // Release hysteresis threshold for active NPC speech
    int npc_max_lines = 1;          // 0 = disabled, 1 = clean single NPC line (recommended), 2 = allow 2 NPC lines
    float pol_min_gain = 0.016f;    // Police speech onset gain
    float pol_keep_gain = 0.007f;   // Police speech release hysteresis gain
    uint32_t hysteresis_ms = 650u;  // Audio dip hold window (ms)
    float radio_world_gain = 0.350f;// World-speaker radio threshold when not tuned

    bool reduced_motion = false;    // true = gentle fade-only / minimal slide (friendly for MEMC / motion sensitivity)
    int menu_combo = 0;             // 0=触摸板左滑(默认), 1=右滑, 2=上滑, 3=下滑, 4=L1+R1+下, 5=关闭

    void clamp_all() {
        police_bg_alpha   = std::clamp(police_bg_alpha, 0.10f, 0.85f);
        police_x          = std::clamp(police_x, 20.0f, 1800.0f);
        police_y          = std::clamp(police_y, 120.0f, 1600.0f);
        police_font_scale = std::clamp(police_font_scale, 0.80f, 2.50f);
        lyrics_anim_ms    = std::clamp<uint32_t>(lyrics_anim_ms, 0u, 600u);
        lyrics_x          = std::clamp(lyrics_x, 1400.0f, 3000.0f);
        lyrics_y          = std::clamp(lyrics_y, 200.0f, 1600.0f);
        lyrics_font_scale = std::clamp(lyrics_font_scale, 0.80f, 2.50f);
        npc_min_gain      = std::clamp(npc_min_gain, 0.010f, 0.300f);
        npc_keep_gain     = std::clamp(npc_keep_gain, 0.005f, npc_min_gain);
        npc_max_lines     = std::clamp(npc_max_lines, 0, 2);
        pol_min_gain      = std::clamp(pol_min_gain, 0.005f, 0.250f);
        pol_keep_gain     = std::clamp(pol_keep_gain, 0.003f, pol_min_gain);
        hysteresis_ms     = std::clamp<uint32_t>(hysteresis_ms, 100u, 2000u);
        radio_world_gain  = std::clamp(radio_world_gain, 0.050f, 1.000f);
        menu_combo        = std::clamp(menu_combo, 0, 5);
    }

    static std::string trim(const std::string& s) {
        size_t a = 0, b = s.size();
        while (a < b && std::isspace(static_cast<unsigned char>(s[a]))) ++a;
        while (b > a && std::isspace(static_cast<unsigned char>(s[b - 1]))) --b;
        return s.substr(a, b - a);
    }

    void apply_kv(const std::string& k, const std::string& v) {
        if (k == "enabled") enabled = (v != "0" && v != "false");
        else if (k == "police_mode") police_tactical = (v != "basic" && v != "0");
        else if (k == "police_tactical") police_tactical = (v != "0" && v != "false");
        else if (k == "police_bg_alpha") police_bg_alpha = std::strtof(v.c_str(), nullptr);
        else if (k == "police_x") police_x = std::strtof(v.c_str(), nullptr);
        else if (k == "police_y") police_y = std::strtof(v.c_str(), nullptr);
        else if (k == "police_font_scale") police_font_scale = std::strtof(v.c_str(), nullptr);
        else if (k == "lyrics_enabled") lyrics_enabled = (v != "0" && v != "false");
        else if (k == "lyrics_bilingual") lyrics_bilingual = (v != "0" && v != "false");
        else if (k == "lyrics_scroll") lyrics_scroll = (v != "0" && v != "false");
        else if (k == "lyrics_show_prev") lyrics_show_prev = (v != "0" && v != "false");
        else if (k == "lyrics_banner") lyrics_banner = (v != "0" && v != "false");
        else if (k == "lyrics_hide_on_story") lyrics_hide_on_story = (v == "1" || v == "true");
        else if (k == "lyrics_anim_ms") lyrics_anim_ms = static_cast<uint32_t>(std::strtoul(v.c_str(), nullptr, 10));
        else if (k == "lyrics_x") lyrics_x = std::strtof(v.c_str(), nullptr);
        else if (k == "lyrics_y") lyrics_y = std::strtof(v.c_str(), nullptr);
        else if (k == "lyrics_font_scale") lyrics_font_scale = std::strtof(v.c_str(), nullptr);
        else if (k == "npc_min_gain") npc_min_gain = std::strtof(v.c_str(), nullptr);
        else if (k == "npc_keep_gain") npc_keep_gain = std::strtof(v.c_str(), nullptr);
        else if (k == "npc_max_lines") npc_max_lines = static_cast<int>(std::strtol(v.c_str(), nullptr, 10));
        else if (k == "npc_enabled") {
            bool en = (v != "0" && v != "false");
            if (!en) npc_max_lines = 0;
            else if (npc_max_lines == 0) npc_max_lines = 1;
        }
        else if (k == "pol_min_gain") pol_min_gain = std::strtof(v.c_str(), nullptr);
        else if (k == "pol_keep_gain") pol_keep_gain = std::strtof(v.c_str(), nullptr);
        else if (k == "hysteresis_ms") hysteresis_ms = static_cast<uint32_t>(std::strtoul(v.c_str(), nullptr, 10));
        else if (k == "radio_world_gain") radio_world_gain = std::strtof(v.c_str(), nullptr);
        else if (k == "reduced_motion") reduced_motion = (v == "1" || v == "true");
        else if (k == "menu_combo") menu_combo = static_cast<int>(std::strtol(v.c_str(), nullptr, 10));
    }

    bool load(const char* path) {
        std::ifstream f(path);
        if (!f) return false;
        std::string line;
        while (std::getline(f, line)) {
            size_t hash = line.find('#');
            if (hash != std::string::npos) line.resize(hash);
            size_t eq = line.find('=');
            if (eq == std::string::npos) continue;
            apply_kv(trim(line.substr(0, eq)), trim(line.substr(eq + 1)));
        }
        clamp_all();
        return true;
    }

    bool save(const char* path) const {
        FILE* f = std::fopen(path, "wb");
        if (!f) return false;
        std::fprintf(f,
            "# ViceHUD Native v0.10.2 Configuration (Hot-Reloaded)\n"
            "enabled=%d\n"
            "police_mode=%s\n"
            "police_bg_alpha=%.2f\n"
            "police_x=%.0f\n"
            "police_y=%.0f\n"
            "police_font_scale=%.2f\n"
            "lyrics_enabled=%d\n"
            "lyrics_bilingual=%d\n"
            "lyrics_scroll=%d\n"
            "lyrics_show_prev=%d\n"
            "lyrics_banner=%d\n"
            "lyrics_hide_on_story=%d\n"
            "lyrics_anim_ms=%u\n"
            "lyrics_x=%.0f\n"
            "lyrics_y=%.0f\n"
            "lyrics_font_scale=%.2f\n"
            "npc_min_gain=%.3f\n"
            "npc_keep_gain=%.3f\n"
            "npc_max_lines=%d\n"
            "pol_min_gain=%.3f\n"
            "pol_keep_gain=%.3f\n"
            "hysteresis_ms=%u\n"
            "radio_world_gain=%.3f\n"
            "reduced_motion=%d\n"
            "menu_combo=%d\n",
            enabled ? 1 : 0,
            police_tactical ? "tactical" : "basic",
            police_bg_alpha, police_x, police_y, police_font_scale,
            lyrics_enabled ? 1 : 0,
            lyrics_bilingual ? 1 : 0,
            lyrics_scroll ? 1 : 0,
            lyrics_show_prev ? 1 : 0,
            lyrics_banner ? 1 : 0,
            lyrics_hide_on_story ? 1 : 0,
            lyrics_anim_ms,
            lyrics_x, lyrics_y, lyrics_font_scale,
            npc_min_gain, npc_keep_gain, npc_max_lines,
            pol_min_gain, pol_keep_gain, hysteresis_ms, radio_world_gain,
            reduced_motion ? 1 : 0,
            menu_combo);
        std::fclose(f);
        return true;
    }

    std::string to_json() const {
        char buf[1024];
        std::snprintf(buf, sizeof(buf),
            "{\"version\":\"v0.10.2\",\"enabled\":%s,\"police_tactical\":%s,"
            "\"police_bg_alpha\":%.2f,\"police_x\":%.0f,\"police_y\":%.0f,\"police_font_scale\":%.2f,"
            "\"lyrics_enabled\":%s,\"lyrics_bilingual\":%s,\"lyrics_scroll\":%s,"
            "\"lyrics_show_prev\":%s,\"lyrics_banner\":%s,\"lyrics_hide_on_story\":%s,\"lyrics_anim_ms\":%u,"
            "\"lyrics_x\":%.0f,\"lyrics_y\":%.0f,\"lyrics_font_scale\":%.2f,"
            "\"npc_min_gain\":%.3f,\"npc_keep_gain\":%.3f,\"npc_max_lines\":%d,"
            "\"pol_min_gain\":%.3f,\"pol_keep_gain\":%.3f,\"hysteresis_ms\":%u,"
            "\"radio_world_gain\":%.3f,\"reduced_motion\":%s,\"menu_combo\":%d}",
            enabled ? "true" : "false",
            police_tactical ? "true" : "false",
            police_bg_alpha, police_x, police_y, police_font_scale,
            lyrics_enabled ? "true" : "false",
            lyrics_bilingual ? "true" : "false",
            lyrics_scroll ? "true" : "false",
            lyrics_show_prev ? "true" : "false",
            lyrics_banner ? "true" : "false",
            lyrics_hide_on_story ? "true" : "false",
            lyrics_anim_ms,
            lyrics_x, lyrics_y, lyrics_font_scale,
            npc_min_gain, npc_keep_gain, npc_max_lines,
            pol_min_gain, pol_keep_gain, hysteresis_ms,
            radio_world_gain,
            reduced_motion ? "true" : "false",
            menu_combo);
        return std::string(buf);
    }

    // Minimal zero-dependency flat JSON parser for {"key": val, ...}
    void apply_json(const std::string& body) {
        size_t i = 0, n = body.size();
        while (i < n) {
            size_t q1 = body.find('"', i);
            if (q1 == std::string::npos) break;
            size_t q2 = body.find('"', q1 + 1);
            if (q2 == std::string::npos) break;
            std::string key = body.substr(q1 + 1, q2 - q1 - 1);
            size_t colon = body.find(':', q2 + 1);
            if (colon == std::string::npos) break;
            size_t vs = colon + 1;
            while (vs < n && std::isspace(static_cast<unsigned char>(body[vs]))) ++vs;
            if (vs >= n) break;
            std::string val;
            if (body[vs] == '"') {
                size_t ve = body.find('"', vs + 1);
                if (ve == std::string::npos) break;
                val = body.substr(vs + 1, ve - vs - 1);
                i = ve + 1;
            } else {
                size_t ve = vs;
                while (ve < n && body[ve] != ',' && body[ve] != '}' && !std::isspace(static_cast<unsigned char>(body[ve]))) ++ve;
                val = body.substr(vs, ve - vs);
                i = ve;
            }
            apply_kv(key, val);
        }
        clamp_all();
    }
};

enum class PoliceTacticalKind : uint8_t {
    None = 0,
    NormalDispatch,
    AirUnit,
    EmergencySupport,
    Roadblock,
    OfficerDown,
    TargetLost,
    PursuitRegained,
    StandDown,
};

struct PoliceTacticalUpdate {
    PoliceTacticalKind kind = PoliceTacticalKind::None;
    uint32_t bar_rgb = 0xE2E8F0u; // Cold white default for ordinary dispatch
    const char* tag_hex = "#E2E8F0";
    const char* status_title = nullptr;
    const char* status_detail = nullptr;
    uint32_t hold_ms = 0;
    bool breathing = false;
    bool clear_all = false;
};

inline bool contains_ci(const std::string& hay, const char* needle) {
    if (!needle || !needle[0]) return false;
    size_t nlen = std::strlen(needle);
    if (hay.size() < nlen) return false;
    for (size_t i = 0; i + nlen <= hay.size(); ++i) {
        size_t j = 0;
        for (; j < nlen; ++j) {
            unsigned char a = static_cast<unsigned char>(hay[i + j]);
            unsigned char b = static_cast<unsigned char>(needle[j]);
            if (std::tolower(a) != std::tolower(b)) break;
        }
        if (j == nlen) return true;
    }
    return false;
}

inline PoliceTacticalUpdate classify_tactical_event(const std::string& role,
                                                    const std::string& zh,
                                                    const std::string& en) {
    auto has = [&](const char* k) -> bool {
        return zh.find(k) != std::string::npos || contains_ci(en, k);
    };

    // 1. Stand down / pursuit cleared
    if (has("全体撤离") || has("取消追捕") || has("解除警戒") || has("停止搜寻") ||
        has("stand down") || has("all clear") || has("call off the pursuit")) {
        return {PoliceTacticalKind::StandDown, 0x94A3B8u, "#CBD5E1", nullptr, nullptr, 0, false, true};
    }

    // 2. Roadblock / Spike Strip (Red #EF4444)
    if (has("路障") || has("刺带") || has("钉刺") || has("拦截线") || has("封锁道路") ||
        has("roadblock") || has("spike strip") || has("barricade")) {
        return {PoliceTacticalKind::Roadblock, 0xEF4444u, "#FCA5A5",
                "战术态势", "前方已部署路障", 22000u, false, false};
    }

    // 3. Officer Down (Red #EF4444)
    if (has("警员倒地") || has("同事倒地") || has("警官倒地") || has("警员中弹") ||
        has("officer down") || has("unit down")) {
        return {PoliceTacticalKind::OfficerDown, 0xEF4444u, "#FCA5A5",
                "高危警情", "警员倒地 · 火力升级", 18000u, false, false};
    }

    // 4. Target Lost / Searching (Amber #F59E0B + breathing border/accent)
    if (has("失去目视") || has("丢失目标") || has("失去目标") || has("看不见嫌疑人") ||
        has("目标消失") || has("搜寻周边") || has("搜索区域") ||
        has("lost visual") || has("lost eyes") || has("lost sight") || has("lost the suspect")) {
        return {PoliceTacticalKind::TargetLost, 0xF59E0Bu, "#FCD34D",
                "目标丢失", "警方正在搜寻周边", 24000u, true, false};
    }

    // 5. Regained visual / active pursuit
    if (has("重新目击") || has("重新发现") || has("已发现嫌疑人") || has("已锁定目标") ||
        has("regained visual") || has("visual id") || has("eyes back on")) {
        return {PoliceTacticalKind::PursuitRegained, 0x38BDF8u, "#7DD3FC",
                "追捕态势", "警方已重新锁定目标", 10000u, false, false};
    }

    // 6. Emergency Support / SWAT / Military (Amber #F59E0B, Military Red #EF4444)
    if (role == "military" || contains_ci(role, "military") || has("军方") || has("国民警卫队")) {
        return {PoliceTacticalKind::EmergencySupport, 0xEF4444u, "#FCA5A5",
                "最高警戒", "军方单位已介入", 22000u, false, false};
    }
    if (has("特警") || has("增援") || has("紧急支援") || has("请求支援") || has("重火力") ||
        has("SWAT") || has("NOOSE") || has("backup") || has("reinforcement") || has("tactical unit")) {
        return {PoliceTacticalKind::EmergencySupport, 0xF59E0Bu, "#FCD34D",
                "紧急支援", "增援单位正在赶往现场", 18000u, false, false};
    }

    // 7. Air Unit (Cyan #38BDF8) — strictly exclude central/dispatch/airport roles to avoid false triggers
    bool is_dispatch_role = contains_ci(role, "dispatch") || contains_ci(role, "central") || contains_ci(role, "airport");
    if ((role == "air_unit" || (!is_dispatch_role && contains_ci(role, "heli"))) ||
        has("直升机已到达") || has("直升机正在") || has("空中单位已到达") ||
        has("空中监控") || has("chopper overhead") || has("air unit on scene")) {
        return {PoliceTacticalKind::AirUnit, 0x38BDF8u, "#7DD3FC",
                "空中单位", "警用直升机正在空中监控", 14000u, false, false};
    }

    // 8. Ordinary Dispatch (Cold White #E2E8F0)
    return {PoliceTacticalKind::NormalDispatch, 0xE2E8F0u, "#E2E8F0", nullptr, nullptr, 0, false, false};
}

// ---- Collision-Free 5-Slot Virtual Lyric Pool Allocator ----
// Pass 1 preserves existing on-screen slot identities (smooth mid-flight scroll without jumps).
// Pass 2 assigns distinct free/recyclable slots via a reservation bitmask so cur & nxt never collide.
struct LyricSlotAssignment {
    int prev = -1;
    int cur  = -1;
    int nxt  = -1;
};

template <typename SlotT>
inline LyricSlotAssignment assign_lyric_pool_slots(
    const SlotT* pool,
    uint32_t track_id,
    bool want_prev, size_t prev_idx,
    bool want_cur,  size_t cur_idx,
    bool want_nxt,  size_t nxt_idx)
{
    LyricSlotAssignment out{};
    uint32_t reserved = 0;

    auto find_existing = [&](bool want, size_t cue_idx) -> int {
        if (!want) return -1;
        for (int i = 0; i < 5; ++i) {
            if ((reserved & (1u << i)) != 0u) continue;
            if (pool[i].role >= 1 && pool[i].track_id == track_id && pool[i].cue_idx == cue_idx) {
                reserved |= (1u << i);
                return i;
            }
        }
        return -1;
    };

    auto alloc_fresh = [&]() -> int {
        for (int i = 0; i < 5; ++i) {
            if ((reserved & (1u << i)) == 0u && pool[i].role == -1) {
                reserved |= (1u << i);
                return i;
            }
        }
        int best = -1;
        uint64_t best_t = UINT64_MAX;
        for (int i = 0; i < 5; ++i) {
            if ((reserved & (1u << i)) == 0u && pool[i].role == 0 && pool[i].free_after_ms < best_t) {
                best_t = pool[i].free_after_ms;
                best = i;
            }
        }
        if (best >= 0) {
            reserved |= (1u << best);
            return best;
        }
        for (int i = 0; i < 5; ++i) {
            if ((reserved & (1u << i)) == 0u && pool[i].role != 2) {
                reserved |= (1u << i);
                return i;
            }
        }
        for (int i = 0; i < 5; ++i) {
            if ((reserved & (1u << i)) == 0u) {
                reserved |= (1u << i);
                return i;
            }
        }
        return -1;
    };

    out.cur  = find_existing(want_cur,  cur_idx);
    out.prev = find_existing(want_prev, prev_idx);
    out.nxt  = find_existing(want_nxt,  nxt_idx);

    if (want_cur  && out.cur  < 0) out.cur  = alloc_fresh();
    if (want_nxt  && out.nxt  < 0) out.nxt  = alloc_fresh();
    if (want_prev && out.prev < 0) out.prev = alloc_fresh();

    return out;
}
