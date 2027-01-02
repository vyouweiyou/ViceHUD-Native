#pragma once
// ViceHUD Native v0.13.0 — Platform-Independent Standalone Dialogue Bar Engine & Menu Card Layout.
// Shared identically by ps5/main.cpp (live + menu preview) and desktop CTest.
// Handles top/bottom/custom anchor stacking, single gap scaling, measure-before-reveal,
// finite 250ms fallback, stale measurement rejection, and collision-free 10-row menu layout.

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <string>
#include <vector>

#include "dialogue_policy.h"
#include "gfx_html.h"
#include "gfx_protocol.h"
#include "lyric_layout.h"

namespace vicehud_bar {

inline constexpr float kBottomBarX       = 600.0f;
inline constexpr float kBottomBarW       = 2640.0f; // 600..3240 centered on 3840
inline constexpr float kTopBarX          = 840.0f;
inline constexpr float kTopBarW          = 2160.0f; // 840..3000 clear of top-left alerts & top-right HUD
inline constexpr float kSafeTopY         = 80.0f;
inline constexpr float kSafeBottomY      = 2145.0f;
inline constexpr uint64_t kMeasureWaitMs = 250ULL;
inline constexpr float kEntranceSlidePx  = 10.0f;
inline constexpr uint32_t kEntranceDurMs = 110u;
inline constexpr uint32_t kFadeOutDurMs  = 140u;

inline float bar_x_for_anchor(vicehud_dialogue::DialogueAnchor anchor) noexcept {
    return (anchor == vicehud_dialogue::DialogueAnchor::Top) ? kTopBarX : kBottomBarX;
}

inline float bar_w_for_anchor(vicehud_dialogue::DialogueAnchor anchor) noexcept {
    return (anchor == vicehud_dialogue::DialogueAnchor::Top) ? kTopBarW : kBottomBarW;
}

inline float scaled_line_gap(float line_gap, float font_scale) noexcept {
    const float g = std::isfinite(line_gap)
        ? std::clamp(line_gap, vicehud_dialogue::kLineGapMin, vicehud_dialogue::kLineGapMax)
        : vicehud_dialogue::kLineGapDefault;
    const float s = std::isfinite(font_scale)
        ? std::clamp(font_scale, 0.70f, 1.60f)
        : 1.00f;
    return g * s;
}

// Word-wrap aware height estimate for a standalone dialogue bar line (single-language or bilingual).
inline float estimate_dialogue_line_height(const std::string& tag,
                                           const std::string& primary,
                                           const std::string& secondary,
                                           int main_sz,
                                           int en_sz,
                                           float box_w,
                                           vicehud_html::ScriptLocale locale = vicehud_html::ScriptLocale::Chinese) {
    std::string main_line = tag.empty() ? primary : (tag + ": " + primary);
    const int mlines = vicehud_lyric::estimate_wrapped_lines(main_line, main_sz, false, box_w);
    float h = static_cast<float>(mlines) * (static_cast<float>(main_sz) * 1.28f);
    if (!secondary.empty() && secondary != primary && vicehud_html::is_scaleform_safe_text(secondary, locale)) {
        const int elines = vicehud_lyric::estimate_wrapped_lines(secondary, en_sz, false, box_w);
        h += static_cast<float>(elines) * (static_cast<float>(en_sz) * 1.24f) + 6.0f;
    }
    return std::max(h, 40.0f);
}

// Chronological [0..count-1] -> slot[0..1] index mapping so reading order is always top-to-bottom.
// Bottom anchor: slot 0 = bottom-most (newest), slot 1 = stacked upward above slot 0 (older).
// Top anchor:    slot 0 = top-most (older), slot 1 = stacked downward below slot 0 (newest).
inline std::array<int, 2> map_items_to_slots(vicehud_dialogue::DialogueAnchor anchor, size_t item_count) noexcept {
    if (item_count == 0u) return {-1, -1};
    if (item_count == 1u) return {0, -1};
    if (anchor == vicehud_dialogue::DialogueAnchor::Top) {
        return {0, 1};
    }
    return {1, 0};
}

struct DialogueBarLayout {
    float x = kBottomBarX;
    float w = kBottomBarW;
    float gap = 12.0f;
    float y[2] = {0.0f, 0.0f};
    float entrance_dy = kEntranceSlidePx; // +10 bottom-anchor (slide up), -10 top-anchor (slide down)
};

inline DialogueBarLayout solve_dialogue_bar_layout(vicehud_dialogue::DialogueAnchor anchor,
                                                   float anchor_y,
                                                   float font_scale,
                                                   float line_gap,
                                                   const bool visible[2],
                                                   const float heights[2]) noexcept {
    DialogueBarLayout out{};
    out.x = bar_x_for_anchor(anchor);
    out.w = bar_w_for_anchor(anchor);
    out.gap = scaled_line_gap(line_gap, font_scale);
    out.entrance_dy = (anchor == vicehud_dialogue::DialogueAnchor::Top) ? -kEntranceSlidePx : kEntranceSlidePx;

    const float ay = std::isfinite(anchor_y)
        ? std::clamp(anchor_y, vicehud_dialogue::kCustomMinY, vicehud_dialogue::kCustomMaxY)
        : vicehud_dialogue::kBottomDefaultY;
    const float h0 = std::max(24.0f, std::isfinite(heights[0]) ? heights[0] : 92.0f);
    const float h1 = std::max(24.0f, std::isfinite(heights[1]) ? heights[1] : 92.0f);

    if (anchor == vicehud_dialogue::DialogueAnchor::Top) {
        float cur_top = std::clamp(ay, kSafeTopY, kSafeBottomY - h0);
        if (visible[0]) {
            out.y[0] = cur_top;
            cur_top = out.y[0] + h0 + out.gap;
        }
        if (visible[1]) {
            float y1 = cur_top;
            if (y1 + h1 > kSafeBottomY) {
                y1 = std::max(visible[0] ? (out.y[0] + h0 + 4.0f) : kSafeTopY, kSafeBottomY - h1);
            }
            out.y[1] = std::max(kSafeTopY, y1);
        }
    } else {
        float cur_bot = std::clamp(ay, kSafeTopY + h0, kSafeBottomY);
        if (visible[0]) {
            out.y[0] = std::max(kSafeTopY, cur_bot - h0);
            cur_bot = out.y[0] - out.gap;
        }
        if (visible[1]) {
            float y1 = cur_bot - h1;
            if (y1 < kSafeTopY) {
                y1 = kSafeTopY;
            }
            out.y[1] = y1;
        }
    }
    return out;
}

// Complete layout signature required for a cached historical measured height to be valid in preview mode (R3 R2-P1-01).
struct DialogueHeightCacheKey {
    vicehud_dialogue::DialogueLangMode lang_mode = vicehud_dialogue::DialogueLangMode::Translated;
    bool want_bilingual = false;
    int main_sz = 0;
    int en_sz = 0;
    float box_w = 0.0f;
    std::string tag;
    std::string primary;
    std::string secondary;

    bool matches(const DialogueHeightCacheKey& o) const noexcept {
        return lang_mode == o.lang_mode &&
               want_bilingual == o.want_bilingual &&
               main_sz == o.main_sz &&
               en_sz == o.en_sz &&
               std::fabs(box_w - o.box_w) <= 0.5f &&
               tag == o.tag &&
               primary == o.primary &&
               secondary == o.secondary;
    }
};

struct CachedDialogueHeight {
    bool valid = false;
    float height = 0.0f;
    DialogueHeightCacheKey key{};
};

// Validates whether a cached historical height can safely be reused for the current layout.
// Rejects on ANY layout mismatch (lang_mode, bilingual flag, font sizes, box width, tag, primary, secondary)
// OR if the cached height conflicts strongly with the current calibrated estimate (ratio outside [0.65, 1.55]).
inline bool is_cached_dialogue_height_usable(const CachedDialogueHeight& cached,
                                             const DialogueHeightCacheKey& current_key,
                                             float current_est_h,
                                             float calib_ratio = 1.05f) noexcept {
    if (!cached.valid || !vicehud_lyric::is_valid_measured_height(cached.height)) return false;
    if (!cached.key.matches(current_key)) return false;
    const float expected = std::max(32.0f, current_est_h) * std::clamp(calib_ratio, 0.85f, 1.35f);
    const float ratio = cached.height / expected;
    if (!std::isfinite(ratio) || ratio < 0.65f || ratio > 1.55f) return false;
    return true;
}

// Pure measure-before-reveal & stale-measurement-rejection state machine for slots 0..1.
struct DialogueSlotState {
    bool visible = false;
    bool pending = false;
    bool revealed = false;
    uint64_t pending_since_ms = 0;
    uint32_t expected_html_seq = 0;
    uint32_t adopted_measured_seq = 0;
    float est_h = 92.0f;
    float active_h = 92.0f;
    std::string last_html;
    std::string last_raw_zh;
    std::string last_raw_en;
    DialogueHeightCacheKey last_layout_key{};

    void reset() {
        visible = false;
        pending = false;
        revealed = false;
        pending_since_ms = 0;
        expected_html_seq = 0;
        adopted_measured_seq = 0;
        est_h = 92.0f;
        active_h = 92.0f;
        last_html.clear();
        last_raw_zh.clear();
        last_raw_en.clear();
        last_layout_key = DialogueHeightCacheKey{};
    }
};

struct DialogueBarTracker {
    DialogueSlotState slots[2]{};
    float calib_ratio = 1.05f;

    void reset_all() {
        slots[0].reset();
        slots[1].reset();
    }

    bool any_visible() const noexcept { return slots[0].visible || slots[1].visible; }
    bool any_pending() const noexcept {
        return (slots[0].visible && slots[0].pending) || (slots[1].visible && slots[1].pending);
    }

    void begin_line(int i, uint32_t html_seq, float est_h,
                    const CachedDialogueHeight& cached_h,
                    const DialogueHeightCacheKey& layout_key,
                    bool preview_mode, uint64_t now_ms,
                    const std::string& html,
                    const std::string& raw_zh,
                    const std::string& raw_en) {
        auto& st = slots[i];
        st.visible = true;
        st.expected_html_seq = html_seq;
        st.est_h = std::max(32.0f, est_h);
        st.last_html = html;
        st.last_raw_zh = raw_zh;
        st.last_raw_en = raw_en;
        st.last_layout_key = layout_key;
        if (preview_mode) {
            st.pending = false;
            st.revealed = true;
            st.active_h = is_cached_dialogue_height_usable(cached_h, layout_key, st.est_h, calib_ratio)
                ? cached_h.height
                : (st.est_h * calib_ratio);
        } else {
            st.pending = true;
            st.revealed = false;
            st.pending_since_ms = now_ms;
            st.active_h = st.est_h * calib_ratio;
        }
    }

    // Returns true if layout/reveal should be updated.
    // Strictly rejects stale measurements (mseq != expected_html_seq or already adopted).
    // Explicit 0.0f failure sentinel ends pending cleanly without corrupting active_h.
    bool on_measurement(int i, uint32_t mseq, float mh, bool& out_adopted_valid_height) {
        out_adopted_valid_height = false;
        auto& st = slots[i];
        if (!st.visible) return false;
        if (mseq != st.expected_html_seq) return false;
        if (mseq == st.adopted_measured_seq) return false;

        st.adopted_measured_seq = mseq;
        const bool was_pending = st.pending;
        st.pending = false;

        if (vicehud_lyric::is_valid_measured_height(mh)) {
            const bool delta = std::fabs(mh - st.active_h) > 2.0f;
            st.active_h = mh;
            out_adopted_valid_height = true;
            if (st.est_h > 25.0f) {
                const float r = mh / st.est_h;
                if (r > 0.75f && r < 1.45f) {
                    calib_ratio = std::clamp(calib_ratio * 0.65f + r * 0.35f, 0.85f, 1.35f);
                }
            }
            return was_pending || delta;
        }
        // Invalid/failure sentinel (e.g. 0.0f): preserve safe calibrated estimate and reveal immediately
        return was_pending;
    }

    bool check_timeouts(uint64_t now_ms, bool timed_out_slot[2]) noexcept {
        bool any = false;
        for (int i = 0; i < 2; ++i) {
            timed_out_slot[i] = false;
            auto& st = slots[i];
            if (st.visible && st.pending && now_ms >= st.pending_since_ms &&
                (now_ms - st.pending_since_ms) >= kMeasureWaitMs) {
                st.pending = false;
                timed_out_slot[i] = true;
                any = true;
            }
        }
        return any;
    }

    // Returns true for each slot that should transition from hidden (alpha=0) to revealed (alpha=1).
    bool compute_reveal_mask(bool reveal_slot[2]) noexcept {
        reveal_slot[0] = reveal_slot[1] = false;
        if (any_pending()) return false;
        bool any = false;
        for (int i = 0; i < 2; ++i) {
            if (slots[i].visible && !slots[i].revealed) {
                slots[i].revealed = true;
                reveal_slot[i] = true;
                any = true;
            }
        }
        return any;
    }
};

// ---- Pure 10-Row Centered Adaptive Menu Card Geometry & Module-Focused Preview Policy (R2 P1-03 + R3 R2-P2-01 + R4 P1/P2) ----
inline constexpr std::array<int, 5> kMenuRowSlots = {1, 2, 11, VH_MENU_ROW_SLOT3, VH_MENU_ROW_SLOT4};
inline constexpr float kStageWidth           = 3840.0f;
inline constexpr float kStageHeight          = 2160.0f;
inline constexpr float kMenuSafeLeft         = 48.0f;
inline constexpr float kMenuSafeRight        = 3792.0f;
inline constexpr float kMenuSideClearance    = 36.0f;
inline constexpr float kMenuLyricsPreviewW   = 1284.0f;
inline constexpr float kMenuMinWidthCompact  = 820.0f;
inline constexpr float kMenuMinWidthWide     = 920.0f;
inline constexpr float kMenuCardWidthNormal  = 1160.0f; // Standard (default): centered [1340..2500] (was v0.14.0-dev Large)
inline constexpr float kMenuCardWidthWide    = 1220.0f; // Standard wide (Latin): centered [1310..2530]
inline constexpr float kMenuSafeTop          = 48.0f;
inline constexpr float kMenuSafeBot          = 2112.0f;
inline constexpr float kMenuPreviewClearance = 24.0f;
inline constexpr float kMenuHeaderH          = 162.0f;
inline constexpr float kMenuRowsYOff         = 180.0f;
inline constexpr float kMenuFooterH          = 172.0f;
inline constexpr float kMenuChromeH          = kMenuRowsYOff + 16.0f + kMenuFooterH; // 368 px
inline constexpr float kMenuPitchRoomy       = 184.0f; // ~4 * L -> visually uniform 10-row rhythm
inline constexpr float kMenuPitchCompact     = 156.0f;

// v0.14.0 Menu display size presets (upscaled from PS5 living-room 4K TV testing)
enum class MenuSizePreset : uint8_t {
    Compact  = 0, // Desktop monitor / max preview room (1000/1040 px, 30/28 pt — previous Standard)
    Standard = 1, // Default: comfortable mid-range & TV readability (1160/1220 px, 36/33 pt — previous Large)
    Large    = 2, // XL living-room 4K TV mode (1480/1580 px, 48/44 pt)
};

inline const char* menu_size_to_str(MenuSizePreset p) noexcept {
    switch (p) {
        case MenuSizePreset::Compact: return "compact";
        case MenuSizePreset::Large:   return "large";
        default:                      return "standard";
    }
}

inline bool parse_menu_size_strict(const std::string& v, MenuSizePreset& out) noexcept {
    if (v == "compact")  { out = MenuSizePreset::Compact;  return true; }
    if (v == "standard") { out = MenuSizePreset::Standard; return true; }
    if (v == "large")    { out = MenuSizePreset::Large;    return true; }
    return false;
}

inline MenuSizePreset parse_menu_size_lenient(const std::string& v) {
    MenuSizePreset out = MenuSizePreset::Standard;
    parse_menu_size_strict(vicehud_dialogue::to_lower_ascii(v), out);
    return out;
}

struct MenuSizeMetrics {
    float card_w_normal = kMenuCardWidthNormal;
    float card_w_wide   = kMenuCardWidthWide;
    float header_h      = kMenuHeaderH;
    float rows_y_off    = kMenuRowsYOff;
    float footer_h      = kMenuFooterH;
    float chrome_h      = kMenuChromeH;
    float pitch_roomy   = kMenuPitchRoomy;
    float pitch_compact = kMenuPitchCompact;
    float pitch_min     = 132.0f;
    int row_sz_normal   = 36;
    int row_sz_wide     = 33;
    int hdr_title_sz    = 40;
    int hdr_sub_sz      = 28;
    int hdr_tab_sz      = 30;
    int ftr_top_sz      = 27;
    int ftr_bot_sz      = 24;
    float est_line_h    = 52.0f; // Baseline single-line height (refined live from Scaleform measured_h/3)
    float focus_pad_v   = 12.0f;
};

inline MenuSizeMetrics get_menu_size_metrics(MenuSizePreset preset) noexcept {
    MenuSizeMetrics m{};
    if (preset == MenuSizePreset::Compact) {
        m.card_w_normal = 1000.0f;
        m.card_w_wide   = 1040.0f;
        m.header_h      = 140.0f;
        m.rows_y_off    = 156.0f;
        m.footer_h      = 148.0f;
        m.chrome_h      = m.rows_y_off + 16.0f + m.footer_h; // 320 px
        m.pitch_roomy   = 156.0f;
        m.pitch_compact = 132.0f;
        m.pitch_min     = 112.0f;
        m.row_sz_normal = 30;
        m.row_sz_wide   = 28;
        m.hdr_title_sz  = 34;
        m.hdr_sub_sz    = 24;
        m.hdr_tab_sz    = 26;
        m.ftr_top_sz    = 23;
        m.ftr_bot_sz    = 21;
        m.est_line_h    = 43.5f;
        m.focus_pad_v   = 10.0f;
    } else if (preset == MenuSizePreset::Large) {
        m.card_w_normal = 1480.0f;
        m.card_w_wide   = 1580.0f;
        m.header_h      = 204.0f;
        m.rows_y_off    = 224.0f;
        m.footer_h      = 216.0f;
        m.chrome_h      = m.rows_y_off + 16.0f + m.footer_h; // 456 px
        m.pitch_roomy   = 244.0f;
        m.pitch_compact = 208.0f;
        m.pitch_min     = 184.0f;
        m.row_sz_normal = 48;
        m.row_sz_wide   = 44;
        m.hdr_title_sz  = 52;
        m.hdr_sub_sz    = 36;
        m.hdr_tab_sz    = 38;
        m.ftr_top_sz    = 34;
        m.ftr_bot_sz    = 30;
        m.est_line_h    = 69.5f;
        m.focus_pad_v   = 14.0f;
    }
    return m;
}

// Active module editing focus for menu layout collision handling (R5 R4-P1-01 & R4-P1-02).
// Distinguishes the currently edited module (whose preview stays visible via temporary minimal avoidance)
// from auxiliary previews (which hide cleanly on collision so Level-1 pages stay stably centered at (1920, 1080)).
enum class MenuEditFocus : uint8_t {
    None = 0,     // Level-1 General / NPC: all previews auxiliary -> menu stays centered (1920, 1080)
    Lyrics = 1,   // Tab 1 (Lyrics): lyrics preview is active editing target (temporary horizontal avoidance)
    Police = 2,   // Tab 2 (Police): police preview is active editing target (temporary horizontal avoidance)
    Dialogue = 3, // Dialogue Submenu: dialogue preview is active editing target (temporary vertical avoidance)
};

inline MenuEditFocus resolve_menu_edit_focus(int active_tab, int submenu) noexcept {
    if (submenu == 1) return MenuEditFocus::Dialogue;
    if (active_tab == 1) return MenuEditFocus::Lyrics;
    if (active_tab == 2) return MenuEditFocus::Police;
    return MenuEditFocus::None;
}

// Module-focused live preview policy per menu page (R4 Section 7).
// Guarantees the active editing module takes preview priority while non-relevant overlays stay out of the way.
struct MenuPreviewPolicy {
    bool want_police = false;
    bool want_lyrics = false;
    bool want_dialogue = false;
    int police_priority = 0; // 2=high, 1=normal/low, 0=hidden
    int lyrics_priority = 0; // 2=high, 1=normal/low, 0=hidden
};

inline MenuPreviewPolicy resolve_menu_preview_policy(int active_tab,
                                                     int submenu,
                                                     bool cfg_enabled,
                                                     bool lyrics_enabled,
                                                     bool standalone_bar_active) noexcept {
    MenuPreviewPolicy p{};
    if (!cfg_enabled) return p;
    if (submenu == 1) {
        // Dialogue Subtitles submenu: hide police & lyrics, showcase live dialogue bar preview
        p.want_dialogue = true;
        return p;
    }
    switch (active_tab) {
        case 0: // General: police + lyrics optional, dialogue per real config
            p.want_police = true;
            p.want_lyrics = lyrics_enabled;
            p.want_dialogue = standalone_bar_active;
            p.police_priority = 1;
            p.lyrics_priority = lyrics_enabled ? 1 : 0;
            break;
        case 1: // Scrolling Lyrics: lyrics high, police low, dialogue hidden
            p.want_police = true;
            p.want_lyrics = lyrics_enabled;
            p.want_dialogue = false;
            p.police_priority = 1;
            p.lyrics_priority = lyrics_enabled ? 2 : 0;
            break;
        case 2: // Police Panel: police high, lyrics low, dialogue hidden
            p.want_police = true;
            p.want_lyrics = lyrics_enabled;
            p.want_dialogue = false;
            p.police_priority = 2;
            p.lyrics_priority = lyrics_enabled ? 1 : 0;
            break;
        case 3: // NPC & Sensitivity: dialogue high (when standalone active), police/lyrics low
            p.want_police = true;
            p.want_lyrics = lyrics_enabled;
            p.want_dialogue = standalone_bar_active;
            p.police_priority = 1;
            p.lyrics_priority = lyrics_enabled ? 1 : 0;
            break;
        default:
            break;
    }
    return p;
}

// Pure song/station banner hot-reload decision (R4 P0 integrating Savues PR #3 commit e9bb4925).
enum class BannerReloadAction : uint8_t {
    None = 0,
    Hide,
    ShowPersistent,     // Bring back or switch to persistent (no hide timer)
    RefreshCutinTimer,  // Was persistent, now switched back to song-change cut-in -> arm 6.5s timer
    RefreshInPlace,     // Keep current visibility/interlude state & re-apply position/scale/HTML
};

inline BannerReloadAction resolve_banner_reload_action(bool lyrics_enabled,
                                                       bool lyrics_banner,
                                                       bool lyrics_station_keep,
                                                       bool banner_visible,
                                                       bool banner_interlude_mode,
                                                       uint64_t banner_hide_at_ms,
                                                       bool has_banner_content) noexcept {
    if (!lyrics_enabled || !lyrics_banner) {
        return banner_visible ? BannerReloadAction::Hide : BannerReloadAction::None;
    }
    if (banner_visible) {
        if (lyrics_station_keep) {
            return BannerReloadAction::ShowPersistent;
        }
        if (banner_hide_at_ms == 0ULL && !banner_interlude_mode) {
            return BannerReloadAction::RefreshCutinTimer;
        }
        return BannerReloadAction::RefreshInPlace;
    }
    if (lyrics_station_keep && has_banner_content) {
        return BannerReloadAction::ShowPersistent;
    }
    return BannerReloadAction::None;
}

struct DialoguePreviewBounds {
    bool valid = false;
    float top = 0.0f;
    float bottom = 0.0f;
};

inline DialoguePreviewBounds compute_dialogue_preview_bounds(const DialogueBarLayout& lay,
                                                             const bool visible[2],
                                                             const float heights[2],
                                                             bool with_backdrop = false) noexcept {
    DialoguePreviewBounds b{};
    const float pad_top = with_backdrop ? 6.0f : 4.0f;
    const float pad_bot = with_backdrop ? 8.0f : 6.0f;
    for (int i = 0; i < 2; ++i) {
        if (!visible[i]) continue;
        const float h = std::max(24.0f, std::isfinite(heights[i]) ? heights[i] : 92.0f);
        const float t = std::max(0.0f, lay.y[i] - pad_top);
        const float bt = std::min(2160.0f, lay.y[i] + h + pad_bot);
        if (!b.valid) {
            b.valid = true;
            b.top = t;
            b.bottom = bt;
        } else {
            b.top = std::min(b.top, t);
            b.bottom = std::max(b.bottom, bt);
        }
    }
    return b;
}

struct HorizontalLane {
    float left = kMenuSafeLeft;
    float right = kMenuSafeRight;
    float width() const noexcept { return std::max(0.0f, right - left); }
};

inline HorizontalLane find_widest_horizontal_lane(bool has_obs1, float o1_l, float o1_r,
                                                  bool has_obs2, float o2_l, float o2_r) noexcept {
    struct Span { float l; float r; };
    Span spans[4] = {{kMenuSafeLeft, kMenuSafeRight}, {}, {}, {}};
    int count = 1;

    auto subtract_obs = [&](float ol, float or_) {
        if (or_ <= ol) return;
        Span next[4]{};
        int ncnt = 0;
        for (int i = 0; i < count; ++i) {
            const float a = spans[i].l;
            const float b = spans[i].r;
            if (or_ <= a || ol >= b) {
                if (ncnt < 4) next[ncnt++] = {a, b};
            } else {
                if (ol > a && ncnt < 4) next[ncnt++] = {a, ol};
                if (b > or_ && ncnt < 4) next[ncnt++] = {or_, b};
            }
        }
        count = ncnt;
        for (int i = 0; i < count; ++i) spans[i] = next[i];
    };

    if (has_obs1) subtract_obs(o1_l, o1_r);
    if (has_obs2) subtract_obs(o2_l, o2_r);

    HorizontalLane best{kMenuSafeLeft, kMenuSafeLeft};
    float best_w = -1.0f;
    float best_center_dist = 1e9f;
    for (int i = 0; i < count; ++i) {
        const float ql = std::ceil(spans[i].l);
        const float qr = std::floor(spans[i].r);
        const float w = qr - ql;
        const float cdist = std::fabs((ql + qr) * 0.5f - 1920.0f);
        if (w > best_w + 0.5f || (std::fabs(w - best_w) <= 0.5f && cdist < best_center_dist)) {
            best_w = w;
            best_center_dist = cdist;
            best = {ql, std::max(ql, qr)};
        }
    }
    return best;
}

struct MenuCardGeometry {
    float x = 1340.0f;
    float y = 436.0f;
    float w = kMenuCardWidthNormal;
    float h = 1288.0f;
    float header_h = kMenuHeaderH;
    float rows_y_off = kMenuRowsYOff;
    float footer_h = kMenuFooterH;
    float row_pitch = kMenuPitchRoomy;
    int blocks_used = 3;
    int max_visible_rows = 10;
    bool allow_peek = true;
    bool placed_below_preview = false;
    bool horizontal_avoidance_active = false;
    bool vertical_avoidance_active = false;
    bool show_police_preview = true;
    bool show_lyrics_preview = true;
    bool show_dialogue_preview = false;
};

// Directional horizontal avoidance hysteresis (v0.14.0 Phase 5):
// Eliminates left/right screen-edge oscillation when dragging a wide preview (e.g. Police 2.5x across X=1166..1186).
enum class MenuAvoidSide : uint8_t {
    None = 0,
    Left = 1,
    Right = 2,
};

struct MenuAvoidanceState {
    MenuAvoidSide last_side = MenuAvoidSide::None;
    float hysteresis_px = 160.0f; // Stay on current side while it fits and is within 160 px of the opposite side
    void reset() noexcept { last_side = MenuAvoidSide::None; }
};

// Finds the horizontal X closest to target_x inside [kMenuSafeLeft, kMenuSafeRight] that holds
// a card of width card_w without overlapping obstacle [obs_l, obs_r]. Returns false if no lane fits.
// When avoid_state is supplied, preserves last_side across small midpoint crossings via hysteresis_px.
inline bool find_closest_x_avoiding_obstacle(float obs_l, float obs_r,
                                             float card_w, float target_x,
                                             float& out_x,
                                             MenuAvoidanceState* avoid_state = nullptr) noexcept {
    struct Span { float l; float r; MenuAvoidSide side; };
    Span cands[2] = {
        {kMenuSafeLeft, std::floor(std::min(kMenuSafeRight, obs_l)), MenuAvoidSide::Left},
        {std::ceil(std::max(kMenuSafeLeft, obs_r)), kMenuSafeRight, MenuAvoidSide::Right},
    };
    bool fits[2] = {false, false};
    float cx[2] = {target_x, target_x};
    float dist[2] = {1e9f, 1e9f};
    float sw[2] = {-1.0f, -1.0f};
    for (int i = 0; i < 2; ++i) {
        sw[i] = cands[i].r - cands[i].l;
        if (sw[i] + 0.5f < card_w) continue;
        fits[i] = true;
        const float max_x = std::max(cands[i].l, cands[i].r - card_w);
        cx[i] = std::floor(std::clamp(target_x, cands[i].l, max_x));
        dist[i] = std::fabs(cx[i] - target_x);
    }
    if (!fits[0] && !fits[1]) {
        if (avoid_state) avoid_state->reset();
        return false;
    }
    int pick = -1;
    if (fits[0] && !fits[1]) {
        pick = 0;
    } else if (!fits[0] && fits[1]) {
        pick = 1;
    } else {
        // Both sides fit: determine natural closest side, then apply directional hysteresis if previously shifted
        int natural_pick = (dist[0] < dist[1] - 0.5f || (std::fabs(dist[0] - dist[1]) <= 0.5f && sw[0] >= sw[1])) ? 0 : 1;
        pick = natural_pick;
        if (avoid_state && avoid_state->last_side != MenuAvoidSide::None) {
            const int prev_idx = (avoid_state->last_side == MenuAvoidSide::Left) ? 0 : 1;
            const int other_idx = 1 - prev_idx;
            const float hyst = std::isfinite(avoid_state->hysteresis_px)
                ? std::max(0.0f, avoid_state->hysteresis_px)
                : 160.0f;
            if ((dist[prev_idx] - dist[other_idx]) <= hyst + 0.5f) {
                pick = prev_idx;
            } else {
                pick = other_idx;
            }
        }
    }
    out_x = cx[pick];
    if (avoid_state) avoid_state->last_side = cands[pick].side;
    return true;
}

inline MenuCardGeometry compute_menu_card_geometry(bool wide_menu,
                                                   float police_x,
                                                   float police_strip_w,
                                                   float lyrics_x,
                                                   int visible_count,
                                                   bool has_peek_next,
                                                   bool dialogue_preview_active,
                                                   vicehud_dialogue::DialogueAnchor dialogue_anchor,
                                                   DialoguePreviewBounds preview_bounds = {},
                                                   bool want_police_preview = true,
                                                   bool want_lyrics_preview = true,
                                                   int active_tab = 0,
                                                   MenuEditFocus edit_focus = MenuEditFocus::Dialogue,
                                                   MenuSizePreset size_preset = MenuSizePreset::Standard,
                                                   MenuAvoidanceState* avoid_state = nullptr) noexcept {
    const auto sm = get_menu_size_metrics(size_preset);
    MenuCardGeometry g{};
    // Default layout (R4 P1): stable width centered at X=1920, Y=1080.
    // Temporary minimal avoidance activates ONLY for the currently edited module (R5 R4-P1-01 / R4-P1-02);
    // leaving that module immediately restores exact (1920, 1080) centering!
    g.w = wide_menu ? sm.card_w_wide : sm.card_w_normal;
    const float center_x = std::floor((kStageWidth - g.w) * 0.5f);
    g.x = center_x;

    // Exact horizontal obstacle spans (including hug-strip margins + side clearance)
    const float px = std::isfinite(police_x) ? std::clamp(police_x, 0.0f, kStageWidth) : 86.0f;
    const float pw = std::isfinite(police_strip_w) ? std::clamp(police_strip_w, 200.0f, 1600.0f) : 728.0f;
    const float lx = std::isfinite(lyrics_x) ? std::clamp(lyrics_x, 0.0f, kStageWidth) : 2480.0f;
    const float pol_obs_l = std::max(0.0f, std::floor(px - 14.0f - kMenuSideClearance));
    const float pol_obs_r = std::min(kStageWidth, std::ceil(px + pw + 18.0f + kMenuSideClearance));
    const float lyr_obs_l = std::max(0.0f, std::floor(lx - kMenuSideClearance));
    const float lyr_obs_r = std::min(kStageWidth, std::ceil(lx + kMenuLyricsPreviewW + kMenuSideClearance));

    auto spans_overlap = [](float a_l, float a_r, float b_l, float b_r) noexcept {
        return (a_r > b_l) && (a_l < b_r);
    };

    bool keep_pol = want_police_preview;
    bool keep_lyr = want_lyrics_preview;
    const bool pol_hits_center = keep_pol && spans_overlap(pol_obs_l, pol_obs_r, center_x, center_x + g.w);
    const bool lyr_hits_center = keep_lyr && spans_overlap(lyr_obs_l, lyr_obs_r, center_x, center_x + g.w);

    if (edit_focus == MenuEditFocus::Lyrics && lyr_hits_center) {
        // Actively editing Lyrics & lyrics collides with centered menu:
        // 1. Hide auxiliary Police preview first; 2. Shift menu minimally (with directional hysteresis) so Lyrics preview stays visible!
        keep_pol = false;
        float shifted_x = center_x;
        if (find_closest_x_avoiding_obstacle(lyr_obs_l, lyr_obs_r, g.w, center_x, shifted_x, avoid_state)) {
            g.x = shifted_x;
            g.horizontal_avoidance_active = true;
            keep_lyr = true;
        } else {
            keep_lyr = false;
        }
    } else if (edit_focus == MenuEditFocus::Police && pol_hits_center) {
        // Actively editing Police & police strip collides with centered menu:
        // 1. Hide auxiliary Lyrics preview first; 2. Shift menu minimally (with directional hysteresis) so Police preview stays visible!
        keep_lyr = false;
        float shifted_x = center_x;
        if (find_closest_x_avoiding_obstacle(pol_obs_l, pol_obs_r, g.w, center_x, shifted_x, avoid_state)) {
            g.x = shifted_x;
            g.horizontal_avoidance_active = true;
            keep_pol = true;
        } else {
            keep_pol = false;
        }
    } else {
        // Non-colliding active module OR auxiliary previews (Tab 0 General / Tab 3 NPC / Dialogue Submenu):
        // Keep menu rock-solid centered at X=1920, clear directional avoidance hysteresis, and degrade only colliding auxiliary previews.
        if (avoid_state) avoid_state->reset();
        if (pol_hits_center) keep_pol = false;
        if (lyr_hits_center) keep_lyr = false;
        if (keep_pol && keep_lyr && spans_overlap(pol_obs_l, pol_obs_r, lyr_obs_l, lyr_obs_r)) {
            if (active_tab == 1) keep_pol = false;
            else keep_lyr = false;
        }
    }
    g.show_police_preview = keep_pol;
    g.show_lyrics_preview = keep_lyr;

    const int eff_rows = std::max(1, visible_count);
    const int desired_blocks = std::clamp((eff_rows + (has_peek_next ? 1 : 0) + 1) / 2, 1, 5);
    g.header_h = sm.header_h;
    g.rows_y_off = sm.rows_y_off;
    g.footer_h = sm.footer_h;

    // Default centered vertical geometry (center Y = 1080)
    const float full_roomy_h = sm.chrome_h + static_cast<float>(desired_blocks) * sm.pitch_roomy;
    const float center_y = std::floor(std::clamp((kStageHeight - full_roomy_h) * 0.5f,
                                                 kMenuSafeTop,
                                                 std::max(kMenuSafeTop, kMenuSafeBot - full_roomy_h)));

    if (!dialogue_preview_active) {
        g.blocks_used = desired_blocks;
        g.row_pitch = sm.pitch_roomy;
        g.max_visible_rows = std::min(10, g.blocks_used * 2);
        g.allow_peek = has_peek_next;
        g.h = full_roomy_h;
        g.y = center_y;
        g.vertical_avoidance_active = false;
        g.show_dialogue_preview = false;
        return g;
    }

    if (!preview_bounds.valid) {
        // Conservative default bounds when caller enables preview without explicit bounds
        preview_bounds.valid = true;
        if (dialogue_anchor == vicehud_dialogue::DialogueAnchor::Top) {
            preview_bounds.top = 144.0f;
            preview_bounds.bottom = 378.0f;
        } else {
            preview_bounds.top = 1872.0f;
            preview_bounds.bottom = 2106.0f;
        }
    }

    // If centered card is already strictly clear of preview_bounds (+ 24px clearance), stay centered at (1920, 1080)!
    const bool centered_clear_above = (center_y + full_roomy_h <= preview_bounds.top - kMenuPreviewClearance + 0.5f);
    const bool centered_clear_below = (center_y >= preview_bounds.bottom + kMenuPreviewClearance - 0.5f);
    if (centered_clear_above || centered_clear_below) {
        g.blocks_used = desired_blocks;
        g.row_pitch = sm.pitch_roomy;
        g.max_visible_rows = std::min(10, g.blocks_used * 2);
        g.allow_peek = has_peek_next;
        g.h = full_roomy_h;
        g.y = center_y;
        g.placed_below_preview = centered_clear_below;
        g.vertical_avoidance_active = false;
        g.show_dialogue_preview = true;
        return g;
    }

    // On Level-1 pages (edit_focus != Dialogue), dialogue preview is auxiliary (R5 R4-P1-02):
    // Hide the colliding auxiliary dialogue preview so saved Custom Y NEVER keeps Level-1 menu off-center!
    if (edit_focus != MenuEditFocus::Dialogue) {
        g.blocks_used = desired_blocks;
        g.row_pitch = sm.pitch_roomy;
        g.max_visible_rows = std::min(10, g.blocks_used * 2);
        g.allow_peek = has_peek_next;
        g.h = full_roomy_h;
        g.y = center_y;
        g.vertical_avoidance_active = false;
        g.show_dialogue_preview = false;
        return g;
    }

    // Inside Dialogue Submenu (edit_focus == Dialogue): temporary vertical collision avoidance keeps
    // the edited dialogue preview visible at its real Custom Y without overlapping the submenu!
    g.show_dialogue_preview = true;
    g.vertical_avoidance_active = true;
    const float zone_a_top = kMenuSafeTop;
    const float zone_a_bot = std::max(zone_a_top, std::floor(preview_bounds.top - kMenuPreviewClearance));
    const float avail_a = zone_a_bot - zone_a_top;

    const float zone_b_top = std::min(kMenuSafeBot, std::ceil(preview_bounds.bottom + kMenuPreviewClearance));
    const float zone_b_bot = kMenuSafeBot;
    const float avail_b = zone_b_bot - zone_b_top;

    bool use_below = false;
    if (dialogue_anchor == vicehud_dialogue::DialogueAnchor::Top && avail_b >= full_roomy_h) {
        use_below = true;
    } else if (dialogue_anchor == vicehud_dialogue::DialogueAnchor::Bottom && avail_a >= full_roomy_h) {
        use_below = false;
    } else {
        use_below = (avail_b > avail_a);
    }

    const float z_top = use_below ? zone_b_top : zone_a_top;
    const float z_bot = use_below ? zone_b_bot : zone_a_bot;
    const float avail = std::max(0.0f, z_bot - z_top);
    g.placed_below_preview = use_below;

    int blocks = desired_blocks;
    while (blocks > 1 && (sm.chrome_h + static_cast<float>(blocks) * sm.pitch_compact) > avail + 0.5f) {
        --blocks;
    }
    const float fit_pitch = (avail > sm.chrome_h)
        ? ((avail - sm.chrome_h) / static_cast<float>(blocks))
        : sm.pitch_min;
    g.blocks_used = blocks;
    g.row_pitch = std::floor(std::clamp(fit_pitch, sm.pitch_min, sm.pitch_roomy));
    g.h = std::floor(std::min(avail, sm.chrome_h + static_cast<float>(blocks) * g.row_pitch));
    if (g.h < sm.chrome_h + static_cast<float>(blocks) * sm.pitch_min) {
        g.h = std::max(0.0f, avail);
    }
    g.max_visible_rows = std::min(10, blocks * 2);
    g.allow_peek = has_peek_next && (g.max_visible_rows >= eff_rows);

    const float max_y = std::max(z_top, z_bot - g.h);
    const float zone_center_y = z_top + (avail - g.h) * 0.5f;
    g.y = std::floor(std::clamp(zone_center_y, z_top, max_y));
    return g;
}

// Full-row focus highlight plate (rect 12) & left cyan accent bar (rect 13) geometry (v0.14.0 Phase 4).
// Self-calibrates against real Scaleform 2-row block textHeight (measured_h / 3.0) so even and odd rows
// stay dead-center across Compact / Standard / Large presets and all CJK / Latin / Cyrillic / Korean fonts.
struct MenuFocusRect {
    bool valid = false;
    float bg_x = 0.0f, bg_y = 0.0f, bg_w = 0.0f, bg_h = 0.0f;
    float bar_x = 0.0f, bar_y = 0.0f, bar_w = 6.0f, bar_h = 0.0f;
};

// Baseline single-line height estimate per size preset and CJK (normal) vs Latin (wide) row point size.
inline float estimate_menu_line_height(MenuSizePreset preset, bool wide_menu = false) noexcept {
    const auto sm = get_menu_size_metrics(preset);
    if (!wide_menu) return sm.est_line_h;
    switch (preset) {
        case MenuSizePreset::Compact: return 34.5f; // 28 pt wide vs 30 pt normal
        case MenuSizePreset::Large:   return 54.0f; // 44 pt wide vs 48 pt normal
        default:                      return 40.5f; // 33 pt wide vs 36 pt normal
    }
}

// Tightened acceptance band [0.82x, 1.18x] mathematically excludes 4-line wrapped blocks
// (4*L / 3 = 1.333*L >> 1.18*L) so wrapped rows can NEVER poison global calibration (R1 P1-03).
inline bool is_acceptable_menu_line_height(float cand_line_h,
                                           MenuSizePreset size_preset,
                                           bool wide_menu = false) noexcept {
    if (!std::isfinite(cand_line_h)) return false;
    const float est = estimate_menu_line_height(size_preset, wide_menu);
    return (cand_line_h >= est * 0.82f && cand_line_h <= est * 1.18f);
}

inline float calibrate_menu_line_height(float measured_2row_h,
                                        MenuSizePreset size_preset,
                                        float current_line_h,
                                        bool wide_menu = false) noexcept {
    const float est = estimate_menu_line_height(size_preset, wide_menu);
    const float base = (std::isfinite(current_line_h) && current_line_h > 10.0f) ? current_line_h : est;
    if (!vicehud_lyric::is_valid_measured_height(measured_2row_h)) return base;
    const float cand = measured_2row_h / 3.0f; // 2 single-line rows + 1 blank <br/> line = 3 * L
    if (!is_acceptable_menu_line_height(cand, size_preset, wide_menu)) return base;
    return cand;
}

// Multi-block, wrap-resistant, probe-recovery menu line-height calibrator (R1 P1-03 + P2-01 + R2-P2-02 + R3-P2-01).
// Tracks all visible non-peek 2-row blocks, refreshes probes immediately when html_seq changes (cursor move / tab switch),
// rejects wrapped 4-line measurements without finalizing, waits (bounded) for pending probes before finalizing so
// cross-frame out-of-order returns cannot prematurely lock an inflated cluster, and takes the median across clean blocks.
struct MenuLineHeightCalibrator {
    static constexpr int kMaxProbes = 5;
    static constexpr int kMaxSamples = 5;
    static constexpr uint64_t kPendingProbeWaitMs = 250ULL;
    static constexpr uint32_t kPendingProbeMaxPolls = 12u;

    struct Probe {
        bool active = false;
        int slot_id = -1;
        uint32_t html_seq = 0;
        uint32_t last_consumed_seq = 0;
        size_t text_bytes = 0;
        uint64_t armed_ms = 0;
    };

    MenuSizePreset preset = MenuSizePreset::Standard;
    bool wide_menu = false;
    float line_h = 44.0f;
    bool finalized = false;
    int sample_count = 0;
    float samples[kMaxSamples]{};
    int sample_slots[kMaxSamples]{};
    Probe probes[kMaxProbes]{};
    uint64_t ready_since_ms = 0;
    uint32_t ready_polls = 0;

    void reset(MenuSizePreset p, bool wide) noexcept {
        preset = p;
        wide_menu = wide;
        line_h = estimate_menu_line_height(p, wide);
        finalized = false;
        sample_count = 0;
        ready_since_ms = 0;
        ready_polls = 0;
        for (int i = 0; i < kMaxProbes; ++i) probes[i] = {};
    }

    int active_probe_count() const noexcept {
        int cnt = 0;
        for (int i = 0; i < kMaxProbes; ++i) {
            if (probes[i].active) ++cnt;
        }
        return cnt;
    }

    void register_block(int blk, int slot_id, uint32_t html_seq,
                        bool eligible_2row_non_peek, size_t text_bytes = 0,
                        uint64_t now_ms = 0ULL) noexcept {
        if (blk < 0 || blk >= kMaxProbes) return;
        if (!eligible_2row_non_peek) {
            probes[blk].active = false;
            probes[blk].slot_id = -1;
            probes[blk].html_seq = 0;
            probes[blk].armed_ms = 0;
            return;
        }
        // Skip redundant re-arming if this exact (slot_id, html_seq) was already measured and consumed
        if (probes[blk].slot_id == slot_id && html_seq != 0u && probes[blk].last_consumed_seq == html_seq) {
            return;
        }
        // Preserve original armed_ms if the exact same pending probe is re-registered across redraws
        // so periodic preview redraws can never extend a stalled probe's deadline indefinitely.
        if (probes[blk].active && probes[blk].slot_id == slot_id && probes[blk].html_seq == html_seq) {
            probes[blk].text_bytes = text_bytes;
            if (probes[blk].armed_ms == 0ULL && now_ms > 0ULL) {
                probes[blk].armed_ms = now_ms;
            }
            return;
        }
        probes[blk].active = true;
        probes[blk].slot_id = slot_id;
        probes[blk].html_seq = html_seq;
        probes[blk].text_bytes = text_bytes;
        probes[blk].armed_ms = now_ms;
        ready_since_ms = 0;
        ready_polls = 0;
    }

    void invalidate_probe(int blk) noexcept {
        if (blk >= 0 && blk < kMaxProbes) {
            probes[blk].active = false;
            probes[blk].html_seq = 0;
            probes[blk].armed_ms = 0;
        }
    }

    static bool is_consistent_pair(float a, float b) noexcept {
        const float lo = std::min(a, b);
        const float hi = std::max(a, b);
        return (hi - lo) <= std::max(2.5f, lo * 0.08f);
    }

    bool compute_best_cluster(float& out_med, int& out_best_len) const noexcept {
        if (sample_count < 2) {
            out_best_len = sample_count;
            return false;
        }
        float sorted[kMaxSamples]{};
        for (int i = 0; i < sample_count; ++i) sorted[i] = samples[i];
        std::sort(sorted, sorted + sample_count);

        int best_i = 0;
        int best_len = 1;
        for (int i = 0; i < sample_count; ++i) {
            int j = i;
            while (j + 1 < sample_count && is_consistent_pair(sorted[i], sorted[j + 1])) {
                ++j;
            }
            const int len = j - i + 1;
            // Strict '>' preserves the lower-height cluster on size ties because wrapping can only inflate height.
            if (len > best_len) {
                best_len = len;
                best_i = i;
            }
        }
        out_best_len = best_len;
        if (best_len < 2) return false;

        out_med = (best_len % 2 == 1)
            ? sorted[best_i + best_len / 2]
            : 0.5f * (sorted[best_i + best_len / 2 - 1] + sorted[best_i + best_len / 2]);
        return true;
    }

    bool evaluate_after_state_change(uint64_t now_ms, bool force_finalize) noexcept {
        if (finalized) return false;
        float cluster_med = line_h;
        int best_len = 0;
        if (!compute_best_cluster(cluster_med, best_len)) {
            return false;
        }

        const int pending = active_probe_count();
        const bool can_finalize = (sample_count >= 3) && (pending == 0 || force_finalize);
        if (can_finalize) {
            for (int i = 0; i < kMaxProbes; ++i) {
                probes[i].active = false;
                probes[i].armed_ms = 0;
            }
            ready_since_ms = 0;
            ready_polls = 0;
            finalized = true;
            const float prev = line_h;
            line_h = cluster_med;
            return (std::fabs(line_h - prev) > 0.75f);
        }

        // Start bounded wait clock once >= 3 samples already have a valid cluster while other probes remain in flight.
        if (sample_count >= 3 && pending > 0 && ready_since_ms == 0ULL && now_ms > 0ULL) {
            ready_since_ms = now_ms;
        }

        // While other probes are still pending, only adopt a tentative update if ALL collected samples agree
        // (zero disagreement). Contested clusters (e.g. {42.67, 42.67, 32.0} with a 4th probe still in flight)
        // stay unfinalized and wait for pending probes or bounded timeout (R3-P2-01).
        if (pending == 0 || best_len == sample_count) {
            const float prev = line_h;
            line_h = cluster_med;
            return (std::fabs(line_h - prev) > 0.75f);
        }
        return false;
    }

    bool on_measurement(int blk, uint32_t measured_seq, float measured_h,
                        uint64_t now_ms = 0ULL) noexcept {
        if (blk < 0 || blk >= kMaxProbes || !probes[blk].active) return false;
        if (measured_seq != probes[blk].html_seq) return false;
        const int slot_id = probes[blk].slot_id;
        probes[blk].active = false;
        probes[blk].armed_ms = 0;
        probes[blk].last_consumed_seq = measured_seq;

        if (!vicehud_lyric::is_valid_measured_height(measured_h)) {
            // Even when rejecting the last pending probe, allow any already-ready >=3-sample cluster to finalize!
            return evaluate_after_state_change(now_ms, false);
        }
        const float cand = measured_h / 3.0f;
        if (!is_acceptable_menu_line_height(cand, preset, wide_menu)) {
            // Wrapped 4-line block or invalid reading: reject cleanly; finalize if no pending probes remain and >=3 valid samples exist.
            return evaluate_after_state_change(now_ms, false);
        }

        int existing = -1;
        for (int i = 0; i < sample_count; ++i) {
            if (sample_slots[i] == slot_id) {
                existing = i;
                break;
            }
        }
        if (existing >= 0) {
            samples[existing] = cand;
        } else if (sample_count < kMaxSamples) {
            sample_slots[sample_count] = slot_id;
            samples[sample_count] = cand;
            ++sample_count;
        }

        return evaluate_after_state_change(now_ms, false);
    }

    // Bounded wait tick (called once per menu poll pass after checking ready measurements, R3-P2-01).
    // Prevents abnormal/stalled probes from blocking finalization indefinitely while giving normal
    // cross-frame Scaleform measurements up to kPendingProbeWaitMs (250 ms) / kPendingProbeMaxPolls (12 ticks).
    bool tick_pending_wait(uint64_t now_ms = 0ULL) noexcept {
        if (finalized) return false;

        // 1. Expire any individually stalled probe whose armed deadline has elapsed
        if (now_ms > 0ULL) {
            for (int i = 0; i < kMaxProbes; ++i) {
                if (probes[i].active && probes[i].armed_ms > 0ULL &&
                    now_ms >= probes[i].armed_ms &&
                    (now_ms - probes[i].armed_ms) >= kPendingProbeWaitMs) {
                    probes[i].active = false;
                    probes[i].html_seq = 0;
                    probes[i].armed_ms = 0;
                }
            }
        }

        float cluster_med = 0.0f;
        int best_len = 0;
        if (sample_count < 3 || !compute_best_cluster(cluster_med, best_len)) {
            return false;
        }

        const int pending = active_probe_count();
        if (pending == 0) {
            return evaluate_after_state_change(now_ms, true);
        }

        ++ready_polls;
        if (ready_since_ms == 0ULL && now_ms > 0ULL) {
            ready_since_ms = now_ms;
        }
        const bool time_expired = (now_ms > 0ULL && ready_since_ms > 0ULL &&
                                   now_ms >= ready_since_ms &&
                                   (now_ms - ready_since_ms) >= kPendingProbeWaitMs);
        const bool polls_expired = (ready_polls >= kPendingProbeMaxPolls);
        if (time_expired || polls_expired) {
            return evaluate_after_state_change(now_ms, true);
        }
        return false;
    }
};

inline MenuFocusRect compute_menu_focus_rect(const MenuCardGeometry& mg,
                                             int rel_row_in_window,
                                             int visible_count,
                                             float calibrated_line_h,
                                             MenuSizePreset size_preset = MenuSizePreset::Standard,
                                             bool has_scrollbar = false,
                                             bool wide_menu = false) noexcept {
    MenuFocusRect fr{};
    if (visible_count <= 0 || rel_row_in_window < 0 || rel_row_in_window >= visible_count) return fr;
    const auto sm = get_menu_size_metrics(size_preset);
    const float est = estimate_menu_line_height(size_preset, wide_menu);
    const float line_h = std::isfinite(calibrated_line_h)
        ? std::clamp(calibrated_line_h, est * 0.82f, est * 1.18f)
        : est;

    const int blk = rel_row_in_window / 2;
    const int in_blk = rel_row_in_window % 2;
    const float block_y = mg.y + mg.rows_y_off + static_cast<float>(blk) * mg.row_pitch;
    const float text_top = block_y + 2.0f + ((in_blk == 1) ? (2.0f * line_h) : 0.0f);

    const float min_y = mg.y + mg.header_h + 4.0f;
    const float max_bot = mg.y + mg.h - mg.footer_h - 4.0f;
    if (max_bot <= min_y + 20.0f) return fr;

    float y0 = std::floor(text_top - sm.focus_pad_v);
    float h0 = std::ceil(line_h + 2.0f * sm.focus_pad_v);
    if (y0 < min_y) y0 = min_y;
    if (y0 + h0 > max_bot) {
        y0 = std::max(min_y, std::floor(max_bot - h0));
        if (y0 + h0 > max_bot) h0 = std::max(16.0f, std::floor(max_bot - y0));
    }

    const float left_inset = 20.0f;
    const float right_inset = has_scrollbar ? 34.0f : 20.0f;
    fr.valid = true;
    fr.bg_x  = std::floor(mg.x + left_inset);
    fr.bg_y  = y0;
    fr.bg_w  = std::max(120.0f, std::floor(mg.w - left_inset - right_inset));
    fr.bg_h  = h0;
    fr.bar_x = fr.bg_x;
    fr.bar_y = fr.bg_y;
    fr.bar_w = 6.0f;
    fr.bar_h = fr.bg_h;
    return fr;
}

// Pure menu transition & focus glide planner (v0.14.0 Phase 5).
// Drives card_stub's hardware-rate EaseOutCubic step_anim() cleanly while respecting reduced_motion.
struct MenuAnimTracker {
    bool valid = false;
    int last_tab = -1;
    int last_submenu = -1;
    int last_row = -1;
    int last_scroll = -1;
    float last_card_x = 0.0f;
    float last_card_y = 0.0f;
    bool last_focus_valid = false;
    float last_focus_y = 0.0f;
    bool last_reduced_motion = false;
    void reset() noexcept { *this = MenuAnimTracker{}; }
};

struct MenuAnimPlan {
    bool page_changed = false;
    bool glide_focus = false;
    bool force_snap_focus = false; // True when reduced_motion just toggled on -> abort any in-flight glide immediately (R1 P2-04)
    float focus_from_y = 0.0f;
    uint32_t focus_dur_ms = 0u;

    bool animate_page_rows = false;
    float row_from_dx = 0.0f;
    float row_from_alpha = 1.0f;
    uint32_t row_dur_ms = 0u;
};

inline MenuAnimPlan plan_menu_frame_animation(MenuAnimTracker& tr,
                                              int tab,
                                              int submenu,
                                              int row,
                                              int scroll,
                                              float card_x,
                                              float card_y,
                                              bool focus_valid,
                                              float focus_y,
                                              bool reduced_motion) noexcept {
    MenuAnimPlan p{};
    if (tr.valid) {
        if (reduced_motion && !tr.last_reduced_motion) {
            p.force_snap_focus = true;
        }
        const bool same_page = (tr.last_tab == tab && tr.last_submenu == submenu);
        const bool same_card = (std::fabs(card_x - tr.last_card_x) <= 0.5f &&
                                std::fabs(card_y - tr.last_card_y) <= 0.5f);
        if (!same_page) {
            p.page_changed = true;
            if (!reduced_motion) {
                p.animate_page_rows = true;
                p.row_dur_ms = 110u;
                p.row_from_alpha = 0.72f;
                if (tr.last_submenu == 0 && submenu != 0) {
                    p.row_from_dx = 18.0f;  // Drill into submenu: slide gently from right
                } else if (tr.last_submenu != 0 && submenu == 0) {
                    p.row_from_dx = -18.0f; // Back out of submenu: slide gently from left
                } else {
                    const bool forward = (((tr.last_tab + 1) % 4) == tab);
                    p.row_from_dx = forward ? 18.0f : -18.0f;
                }
            }
        } else if (!reduced_motion && same_card && focus_valid && tr.last_focus_valid &&
                   std::fabs(focus_y - tr.last_focus_y) > 0.5f) {
            p.glide_focus = true;
            p.focus_from_y = tr.last_focus_y;
            p.focus_dur_ms = 95u;
        }
    }
    tr.valid = true;
    tr.last_tab = tab;
    tr.last_submenu = submenu;
    tr.last_row = row;
    tr.last_scroll = scroll;
    tr.last_card_x = card_x;
    tr.last_card_y = card_y;
    tr.last_focus_valid = focus_valid;
    tr.last_focus_y = focus_y;
    tr.last_reduced_motion = reduced_motion;
    return p;
}

struct MenuWindowSlice {
    int rel_start = 0;      // offset into MenuRenderState::rows[]
    int scroll = 0;         // global 0-based top row index
    int visible_count = 0;
    int items_above = 0;
    int items_below = 0;
};

inline MenuWindowSlice slice_menu_window(int row,
                                         int total_rows,
                                         int base_scroll,
                                         int base_visible_count,
                                         int max_visible_rows) noexcept {
    MenuWindowSlice s{};
    if (base_visible_count <= 0 || total_rows <= 0) return s;
    const int w = std::clamp(max_visible_rows, 1, base_visible_count);
    const int rel_row = std::clamp(row - base_scroll, 0, base_visible_count - 1);
    int rel_start = 0;
    if (w < base_visible_count) {
        rel_start = std::clamp(rel_row - (w / 2), 0, base_visible_count - w);
    }
    s.rel_start = rel_start;
    s.scroll = base_scroll + rel_start;
    s.visible_count = w;
    s.items_above = std::max(0, s.scroll);
    s.items_below = std::max(0, total_rows - (s.scroll + s.visible_count));
    return s;
}

// ---- Semantic Fallback Preview Pair Resolver (R2 P2-01) ----
struct PreviewTextPair {
    std::string primary;
    std::string en;
};

inline constexpr const char* kCanonicalPrevPoliceEn =
    "2-L-4 copy, Air Unit on station heading to Washington Beach.";
inline constexpr const char* kCanonicalPrevBil1En =
    "That ride is clean, turning heads all down the strip!";
inline constexpr const char* kCanonicalPrevBil2En =
    "That car was flying, almost ran right into me.";

inline PreviewTextPair resolve_fallback_preview_pair(bool custom_loaded,
                                                     const std::string& active_code,
                                                     const char* hans_text,
                                                     const char* hant_text,
                                                     const char* pool_en_text,
                                                     const std::string& lang_prev_text,
                                                     const char* canonical_en_text) {
    if (!custom_loaded && active_code == "zh-Hans") {
        return {hans_text ? hans_text : "", pool_en_text ? pool_en_text : ""};
    }
    if (!custom_loaded && active_code == "zh-Hant") {
        return {hant_text ? hant_text : "", pool_en_text ? pool_en_text : ""};
    }
    if (!custom_loaded && active_code == "en") {
        const std::string s = pool_en_text ? pool_en_text : (canonical_en_text ? canonical_en_text : "");
        return {s, s};
    }
    return {lang_prev_text, canonical_en_text ? canonical_en_text : ""};
}

// ---- Pure Bottom / Standalone Subtitle Scheduler Identity & Dwell Logic (R2 P1-02) ----
inline std::string join_dialogue_display_keys(const std::vector<std::string>& keys) {
    std::string out;
    for (size_t i = 0; i < keys.size(); ++i) {
        if (i > 0) out.push_back('\x1e');
        out += keys[i];
    }
    return out;
}

struct BottomScheduleCandidate {
    int prio = 9;
    int sub_prio = 9;
    float gain = 0.0f;
    uint16_t slot = 0;
    uint32_t rem_ms = 0;
    std::string asset;
    std::string formatted;    // Native GTA VI formatted text (primary only)
    std::string display_key;  // Complete canonical display identity (includes secondary in bilingual mode)
    size_t user_index = 0;
};

struct BottomPresenterState {
    int own_prio = 9;
    std::vector<std::string> own_keys;
    std::string own_display_sig;
    uint64_t own_shown_ms = 0;
    uint64_t own_expire_ms = 0;
};

struct BottomScheduleResult {
    std::vector<size_t> picked_indices;
    std::vector<std::string> picked_keys;
    std::string desired_native;
    std::string desired_sig;
    uint32_t desired_rem_ms = 0;
    int primary_prio = 9;
    bool has_primary = false;
    bool is_subset_of_current = false;
    bool hold_higher_prio = false;
    bool hold_min_dwell = false;
    bool should_submit = false;
};

// Deterministic strict-weak-ordered gain comparison (R3 R2-P2-02).
// Returns -1 if a ranks strictly before b, +1 if b ranks strictly before a, 0 if equivalent.
// Equivalent to lexicographic descending order on the pure key:
//   K(x) = (std::isfinite(x) ? 1 : 0, std::isfinite(x) ? (x == 0.0f ? 0.0f : x) : 0.0f)
// Guarantees irreflexivity, asymmetry, transitivity, and equivalence transitivity across ALL IEEE-754 floats.
// Non-finite floats (NaN, +/-Inf) always rank strictly below all finite gains and fall through to tie-breakers.
inline int compare_gain_desc(float a, float b) noexcept {
    const bool fa = std::isfinite(a);
    const bool fb = std::isfinite(b);
    if (fa != fb) return fa ? -1 : 1;
    if (!fa) return 0;
    const float va = (a == 0.0f) ? 0.0f : a;
    const float vb = (b == 0.0f) ? 0.0f : b;
    if (va > vb) return -1;
    if (va < vb) return 1;
    return 0;
}

inline bool bottom_candidate_before(const BottomScheduleCandidate& a,
                                    const BottomScheduleCandidate& b) noexcept {
    if (a.prio != b.prio) return a.prio < b.prio;
    if (a.sub_prio != b.sub_prio) return a.sub_prio < b.sub_prio;
    const int gcmp = compare_gain_desc(a.gain, b.gain);
    if (gcmp != 0) return gcmp < 0;
    if (a.asset != b.asset) return a.asset < b.asset;
    if (a.slot != b.slot) return a.slot < b.slot;
    if (a.display_key != b.display_key) return a.display_key < b.display_key;
    if (a.formatted != b.formatted) return a.formatted < b.formatted;
    return a.rem_ms > b.rem_ms;
}

// Visual display width & native wire buffer helpers for dual-line subtitle scheduling (R4-P2-01).
// Separates visible display length (excluding ~HC_0x...~ / ~s~ markup and speaker-tag length drift)
// from the underlying sub_stub native UTF-8 mailbox capacity (<= 500 B, submit cap 490 B).
inline constexpr size_t kLongBodyLowerPrioCells  = 60u;  // ~30 CJK chars or ~60 Latin chars
inline constexpr size_t kLongTotalLowerPrioCells = 80u;  // includes 20-cell speaker-tag headroom (covers Military Guard: 16)
inline constexpr size_t kLongBodySingleLineCells = 84u;  // ~42 CJK chars or ~84 Latin chars
inline constexpr size_t kLongTotalSingleLineCells = 104u; // includes 20-cell speaker-tag headroom (covers Military Guard: 16)
inline constexpr size_t kNativeCombinedMaxBytes  = 480u; // safe margin under sub_stub 500 B / submit 490 B

inline bool is_wide_visual_codepoint(uint32_t cp) noexcept {
    return (cp >= 0x1100u && cp <= 0x115Fu) ||
           (cp >= 0x2E80u && cp <= 0x303Eu) ||
           (cp >= 0x3040u && cp <= 0xA4CFu) ||
           (cp >= 0xAC00u && cp <= 0xD7A3u) ||
           (cp >= 0xF900u && cp <= 0xFAFFu) ||
           (cp >= 0xFE10u && cp <= 0xFE6Fu) ||
           (cp >= 0xFF01u && cp <= 0xFF60u) ||
           (cp >= 0xFFE0u && cp <= 0xFFE6u) ||
           (cp >= 0x20000u);
}

// Measures visible East-Asian half-width cells (wide/CJK = 2, narrow/Latin = 1),
// stripping GTA/Scaleform ~...~ control tokens (bounded <= 24 bytes so literal '~' in dialogue is preserved).
inline size_t measure_subtitle_visual_cells(std::string_view s) noexcept {
    size_t cells = 0;
    size_t i = 0;
    const size_t n = s.size();
    while (i < n) {
        const unsigned char c0 = static_cast<unsigned char>(s[i]);
        if (c0 == '~') {
            const size_t limit = std::min(n, i + 25u);
            size_t close = i + 1u;
            bool token_ok = (close < limit);
            while (close < limit && s[close] != '~') {
                const unsigned char tc = static_cast<unsigned char>(s[close]);
                if (!((tc >= 'a' && tc <= 'z') || (tc >= 'A' && tc <= 'Z') ||
                      (tc >= '0' && tc <= '9') || tc == '_')) {
                    token_ok = false;
                    break;
                }
                ++close;
            }
            if (token_ok && close < limit && s[close] == '~' && close > i + 1u) {
                i = close + 1u;
                continue;
            }
        }
        uint32_t cp = c0;
        size_t adv = 1u;
        if (c0 < 0x80u) {
            cp = c0;
            adv = 1u;
        } else if ((c0 & 0xE0u) == 0xC0u && i + 1u < n &&
                   (static_cast<unsigned char>(s[i + 1u]) & 0xC0u) == 0x80u) {
            cp = ((static_cast<uint32_t>(c0 & 0x1Fu) << 6) |
                  static_cast<uint32_t>(static_cast<unsigned char>(s[i + 1u]) & 0x3Fu));
            adv = 2u;
        } else if ((c0 & 0xF0u) == 0xE0u && i + 2u < n &&
                   (static_cast<unsigned char>(s[i + 1u]) & 0xC0u) == 0x80u &&
                   (static_cast<unsigned char>(s[i + 2u]) & 0xC0u) == 0x80u) {
            cp = ((static_cast<uint32_t>(c0 & 0x0Fu) << 12) |
                  (static_cast<uint32_t>(static_cast<unsigned char>(s[i + 1u]) & 0x3Fu) << 6) |
                  static_cast<uint32_t>(static_cast<unsigned char>(s[i + 2u]) & 0x3Fu));
            adv = 3u;
        } else if ((c0 & 0xF8u) == 0xF0u && i + 3u < n &&
                   (static_cast<unsigned char>(s[i + 1u]) & 0xC0u) == 0x80u &&
                   (static_cast<unsigned char>(s[i + 2u]) & 0xC0u) == 0x80u &&
                   (static_cast<unsigned char>(s[i + 3u]) & 0xC0u) == 0x80u) {
            cp = ((static_cast<uint32_t>(c0 & 0x07u) << 18) |
                  (static_cast<uint32_t>(static_cast<unsigned char>(s[i + 1u]) & 0x3Fu) << 12) |
                  (static_cast<uint32_t>(static_cast<unsigned char>(s[i + 2u]) & 0x3Fu) << 6) |
                  static_cast<uint32_t>(static_cast<unsigned char>(s[i + 3u]) & 0x3Fu));
            adv = 4u;
        }
        cells += is_wide_visual_codepoint(cp) ? 2u : 1u;
        i += adv;
    }
    return cells;
}

// Extracts the body substring after ViceHUD's canonical speaker prefix ("~HC_0x...~<Role>:~s~ <body>").
// Falls back to the full formatted view when no canonical color-reset prefix is present.
inline std::string_view extract_subtitle_body_view(std::string_view formatted) noexcept {
    const size_t reset_pos = formatted.find("~s~");
    if (reset_pos == std::string_view::npos) return formatted;
    size_t body_pos = reset_pos + 3u;
    while (body_pos < formatted.size() && formatted[body_pos] == ' ') ++body_pos;
    return formatted.substr(body_pos);
}

inline BottomScheduleResult evaluate_bottom_schedule(std::vector<BottomScheduleCandidate> cands,
                                                     const BottomPresenterState& own,
                                                     size_t npc_max_lines,
                                                     bool cur_bottom_alive,
                                                     bool block_for_story,
                                                     uint64_t now,
                                                     bool standalone_bar = false) {
    BottomScheduleResult res{};
    std::sort(cands.begin(), cands.end(), bottom_candidate_before);

    const bool has_speech = (!cands.empty() && cands[0].prio <= 2);
    const size_t max_lines = (!cands.empty() && cands[0].prio == 2) ? npc_max_lines : 2u;

    std::vector<std::string> picked_formatted;
    auto push_cand = [&](const BottomScheduleCandidate& c) {
        if (!res.has_primary) {
            res.has_primary = true;
            res.primary_prio = c.prio;
        }
        res.picked_indices.push_back(c.user_index);
        res.picked_keys.push_back(c.display_key);
        picked_formatted.push_back(c.formatted);
        res.desired_rem_ms = std::max(res.desired_rem_ms, c.rem_ms);
    };

    // 1. Sticky Line Order (matched by full display_key so bilingual secondary changes never stick to stale text)
    if (!own.own_keys.empty() && now < own.own_expire_ms) {
        for (const auto& ok : own.own_keys) {
            for (const auto& c : cands) {
                if (has_speech && c.prio >= 3) break;
                if (c.display_key == ok) {
                    if (!cands.empty() && cands[0].prio < c.prio) break;
                    if (std::find(res.picked_keys.begin(), res.picked_keys.end(), c.display_key) == res.picked_keys.end()) {
                        push_cand(c);
                    }
                    break;
                }
            }
            if (res.picked_keys.size() >= max_lines) break;
        }
    }

    // 2. Fill remaining slot(s) (dedup by full display_key; visual length separated from native wire byte limit, R4-P2-01)
    size_t primary_body_cells = 0;
    size_t primary_total_cells = 0;
    bool primary_measured = false;
    for (const auto& c : cands) {
        if (res.picked_keys.size() >= max_lines) break;
        if (has_speech && c.prio >= 3) break;
        if (std::find(res.picked_keys.begin(), res.picked_keys.end(), c.display_key) != res.picked_keys.end()) continue;
        if (!picked_formatted.empty()) {
            if (!primary_measured) {
                primary_body_cells = measure_subtitle_visual_cells(extract_subtitle_body_view(picked_formatted[0]));
                primary_total_cells = measure_subtitle_visual_cells(picked_formatted[0]);
                primary_measured = true;
            }
            // Visual crowding guard: immune to ~HC_0x...~ markup and normal speaker-tag length variation
            if ((primary_body_cells >= kLongBodyLowerPrioCells || primary_total_cells >= kLongTotalLowerPrioCells) &&
                res.has_primary && c.prio > res.primary_prio) {
                continue;
            }
            if (primary_body_cells >= kLongBodySingleLineCells || primary_total_cells >= kLongTotalSingleLineCells) {
                break;
            }
            // Native bottom-bar buffer capacity guard (sub_stub mailbox <= 500 B, submit cap 490 B):
            // Standalone 4K bar uses dedicated 640 B GFx slots per line and does not concatenate via ~n~.
            if (!standalone_bar && (picked_formatted[0].size() + 3u + c.formatted.size()) > kNativeCombinedMaxBytes) {
                continue;
            }
        }
        push_cand(c);
        if (res.picked_keys.size() >= max_lines) break;
    }

    // 3. Subset check (by full display_key)
    if (cur_bottom_alive && !res.picked_keys.empty() && res.picked_keys.size() < own.own_keys.size() && now < own.own_expire_ms) {
        res.is_subset_of_current = true;
        for (const auto& k : res.picked_keys) {
            if (std::find(own.own_keys.begin(), own.own_keys.end(), k) == own.own_keys.end()) {
                res.is_subset_of_current = false;
                break;
            }
        }
    }

    for (size_t i = 0; i < picked_formatted.size(); ++i) {
        if (i > 0) res.desired_native += "~n~";
        res.desired_native += picked_formatted[i];
    }
    res.desired_sig = join_dialogue_display_keys(res.picked_keys);

    // 4. Priority hold + minimum dwell time (by full display_key)
    const uint64_t min_dwell_ms = (own.own_prio == 2) ? 1400ULL : 700ULL;
    const bool has_active_bottom = cur_bottom_alive && now < own.own_expire_ms && !own.own_display_sig.empty();
    res.hold_higher_prio = (has_active_bottom && res.has_primary && res.primary_prio > own.own_prio);
    res.hold_min_dwell   = (has_active_bottom && res.has_primary && res.primary_prio == own.own_prio &&
                            (now - own.own_shown_ms) < min_dwell_ms &&
                            (own.own_keys.empty() ||
                             std::find(res.picked_keys.begin(), res.picked_keys.end(), own.own_keys[0]) == res.picked_keys.end()));

    res.should_submit = !block_for_story && !res.desired_sig.empty() &&
                        res.desired_sig != own.own_display_sig &&
                        !res.is_subset_of_current && !res.hold_higher_prio && !res.hold_min_dwell;
    return res;
}

} // namespace vicehud_bar
