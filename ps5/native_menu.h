#pragma once
// In-Game Native 4K GFx Gamepad Settings Menu for ViceHUD Native v0.10.0
// Supports DualSense Touchpad Swipes (Left[default]/Right/Up/Down) + L1+R1+Down combo.
// Zero changes to card_stub.c; includes scroll-peek affordance & PS button glyphs.

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <string>

#include "gfx_protocol.h"
#include "vice_config.h"

namespace vicehud_menu {

// Digital buttons suppressed from GTA VI while the native settings menu is open
static constexpr uint32_t kMenuSuppressMask =
    VH_BTN_DPAD | VH_BTN_L1 | VH_BTN_R1 |
    VH_BTN_TRIANGLE | VH_BTN_CIRCLE | VH_BTN_CROSS | VH_BTN_SQUARE;

static constexpr int kTabCount = 4;
static constexpr int kVisibleRows = 6;

struct MenuItemView {
    const char* label;
    const char* desc;
    std::string value;
};

struct MenuRenderState {
    int tab = 0;
    int row = 0;
    int scroll = 0;
    int total_rows = 0;
    const char* tab_names[kTabCount] = {"通用", "滚动歌词", "警务面板", "NPC与灵敏度"};
    MenuItemView rows[kVisibleRows]{};
    int visible_count = 0;
    int items_above = 0;
    int items_below = 0;
    bool has_peek_next = false;
    MenuItemView peek_next{};
    const char* selected_desc = "";
    std::string toast;
};

struct PadSample {
    uint32_t buttons = 0;
    uint32_t pad_ticks = 0;
    bool connected = false;
    uint8_t touch_num = 0;
    uint8_t touch_id = 0;
    uint16_t touch_x = 0; // 0..1919
    uint16_t touch_y = 0; // 0..1079
};

class NativeMenuController {
    bool open_ = false;
    int tab_ = 0;
    int row_ = 0;
    int scroll_ = 0;

    uint32_t prev_btns_ = 0;
    uint64_t combo_hold_start_ms_ = 0;
    bool wait_combo_release_ = false;
    uint64_t close_grace_until_ms_ = 0;

    // DualSense Touchpad swipe tracker
    bool touch_active_ = false;
    bool swipe_consumed_ = false;
    uint8_t touch_start_id_ = 0;
    int touch_start_x_ = 0;
    int touch_start_y_ = 0;
    uint64_t touch_start_ms_ = 0;

    uint32_t repeat_btn_ = 0;
    uint64_t repeat_next_ms_ = 0;

    std::string toast_;
    uint64_t toast_until_ms_ = 0;
    bool dirty_ = true;

    static int tab_row_count(int t) {
        switch (t) {
            case 0: return 3; // 通用
            case 1: return 10; // 滚动歌词
            case 2: return 5; // 警务面板
            case 3: return 4; // NPC与灵敏度
            default: return 3;
        }
    }

    static std::string fmt_f(const char* fmt, float v) {
        char buf[32];
        std::snprintf(buf, sizeof(buf), fmt, v);
        return buf;
    }

    static std::string fmt_u(const char* fmt, uint32_t v) {
        char buf[32];
        std::snprintf(buf, sizeof(buf), fmt, static_cast<unsigned>(v));
        return buf;
    }

    static const char* combo_name(int mode) {
        switch (mode) {
            case 0: return "触摸板向左滑";
            case 1: return "触摸板向右滑";
            case 2: return "触摸板向上滑";
            case 3: return "触摸板向下滑";
            case 4: return "L1+R1+下";
            default: return "关闭";
        }
    }

    static MenuItemView describe_item(const ViceConfig& cfg, int t, int r) {
        if (t == 0) {
            if (r == 0) return {"插件总开关", "关闭后隐藏所有附加 HUD 面板", cfg.enabled ? "开启" : "关闭"};
            if (r == 1) return {"减少动态效果", "缩短位移改为轻量渐隐，适合开启 MEMC 的显示器", cfg.reduced_motion ? "开启" : "关闭"};
            return {"菜单呼出方式", "支持触摸板四向滑动或 L1+R1+下 呼出离线设置面板", combo_name(cfg.menu_combo)};
        }
        if (t == 1) {
            switch (r) {
                case 0: return {"启用右侧歌词", "支持车载电台、耳机电台与副驾驶听歌", cfg.lyrics_enabled ? "开启" : "关闭"};
                case 1: return {"中英双语显示", "关闭后仅显示中文歌词", cfg.lyrics_bilingual ? "开启" : "关闭"};
                case 2: return {"连续滚动动画", "开启为平滑缓动滚动，关闭为柔和切句", cfg.lyrics_scroll ? "开启" : "关闭"};
                case 3: return {"歌词排数模式", "三排显示上/当前/下一句；双排仅显示当前与下一句", cfg.lyrics_show_prev ? "三排 (含上一句)" : "双排 (当前+下一句)"};
                case 4: return {"切歌信息横幅", "切歌时渐入显示歌名、歌手与原生电台名", cfg.lyrics_banner ? "开启" : "关闭"};
                case 5: return {"剧情对白时歌词", "保持显示可避免接电话/车内聊天时歌词闪烁；自动避让带 2.5s 防抖", cfg.lyrics_hide_on_story ? "自动避让" : "保持显示"};
                case 6: return {"歌词与横幅字号", "右侧歌词与歌曲横幅同比联动缩放", fmt_f("%.2fx", cfg.lyrics_font_scale)};
                case 7: return {"滚动动画时长", "切句平滑缓动耗时 (毫秒)", fmt_u("%u ms", cfg.lyrics_anim_ms)};
                case 8: return {"歌词区域 X 坐标", "4K 舞台横向坐标，右侧预览同步移动", fmt_f("%.0f", cfg.lyrics_x)};
                case 9: return {"歌词区域 Y 坐标", "4K 舞台纵向坐标，右侧预览同步移动", fmt_f("%.0f", cfg.lyrics_y)};
                default: break;
            }
        }
        if (t == 2) {
            switch (r) {
                case 0: return {"警务面板模式", "战术模式含滑入与态势提醒；基础模式为极简贴条", cfg.police_tactical ? "战术模式" : "基础模式"};
                case 1: return {"警务卡字号与宽度", "字号、卡片宽度与行距同比联动防出框", fmt_f("%.2fx", cfg.police_font_scale)};
                case 2: return {"烟熏黑底透明度", "左侧警务卡背景底框透明度", fmt_u("%u%%", static_cast<uint32_t>(std::lround(cfg.police_bg_alpha * 100.0f)))};
                case 3: return {"警务卡 X 坐标", "4K 舞台横向坐标，左侧预览同步移动", fmt_f("%.0f", cfg.police_x)};
                case 4: return {"警务卡 Y 坐标", "4K 舞台纵向坐标，左侧预览同步移动", fmt_f("%.0f", cfg.police_y)};
                default: break;
            }
        }
        if (t == 3) {
            switch (r) {
                case 0: return {"路人最大行数", "关闭可屏蔽路人字幕；推荐 1 行，嘈杂街头更清爽", cfg.npc_max_lines == 0 ? "关闭" : (cfg.npc_max_lines == 2 ? "2 行" : "1 行 (推荐)")};
                case 1: return {"路人拾取门槛", "越高越只收录近处清晰路人 (默认 0.045)", fmt_f("%.3f", cfg.npc_min_gain)};
                case 2: return {"警务语音门槛", "越低越灵敏，越高越过滤远处警声 (默认 0.016)", fmt_f("%.3f", cfg.pol_min_gain)};
                case 3: return {"语音保持迟滞", "防止短暂音量波动导致字幕闪烁 (默认 650 ms)", fmt_u("%u ms", cfg.hysteresis_ms)};
                default: break;
            }
        }
        return {"", "", ""};
    }

    static bool adjust_item(ViceConfig& cfg, int t, int r, int dir) {
        if (dir == 0) return false;
        if (t == 0) {
            if (r == 0) { cfg.enabled = !cfg.enabled; return true; }
            if (r == 1) { cfg.reduced_motion = !cfg.reduced_motion; return true; }
            if (r == 2) { cfg.menu_combo = (cfg.menu_combo + (dir > 0 ? 1 : 5)) % 6; return true; }
        } else if (t == 1) {
            switch (r) {
                case 0: cfg.lyrics_enabled = !cfg.lyrics_enabled; return true;
                case 1: cfg.lyrics_bilingual = !cfg.lyrics_bilingual; return true;
                case 2: cfg.lyrics_scroll = !cfg.lyrics_scroll; return true;
                case 3: cfg.lyrics_show_prev = !cfg.lyrics_show_prev; return true;
                case 4: cfg.lyrics_banner = !cfg.lyrics_banner; return true;
                case 5: cfg.lyrics_hide_on_story = !cfg.lyrics_hide_on_story; return true;
                case 6: cfg.lyrics_font_scale = std::round((cfg.lyrics_font_scale + dir * 0.05f) * 20.0f) / 20.0f; cfg.clamp_all(); return true;
                case 7: {
                    int v = static_cast<int>(cfg.lyrics_anim_ms) + dir * 20;
                    cfg.lyrics_anim_ms = static_cast<uint32_t>(std::clamp(v, 0, 600));
                    return true;
                }
                case 8: cfg.lyrics_x = std::clamp(cfg.lyrics_x + dir * 20.0f, 1400.0f, 2900.0f); return true;
                case 9: cfg.lyrics_y = std::clamp(cfg.lyrics_y + dir * 20.0f, 200.0f, 1500.0f); return true;
                default: break;
            }
        } else if (t == 2) {
            switch (r) {
                case 0: cfg.police_tactical = !cfg.police_tactical; return true;
                case 1: cfg.police_font_scale = std::round((cfg.police_font_scale + dir * 0.05f) * 20.0f) / 20.0f; cfg.clamp_all(); return true;
                case 2: cfg.police_bg_alpha = std::round((cfg.police_bg_alpha + dir * 0.02f) * 50.0f) / 50.0f; cfg.clamp_all(); return true;
                case 3: cfg.police_x = std::clamp(cfg.police_x + dir * 20.0f, 20.0f, 1600.0f); return true;
                case 4: cfg.police_y = std::clamp(cfg.police_y + dir * 20.0f, 120.0f, 1500.0f); return true;
                default: break;
            }
        } else if (t == 3) {
            switch (r) {
                case 0: cfg.npc_max_lines = (cfg.npc_max_lines + (dir > 0 ? 1 : 2)) % 3; return true;
                case 1:
                    cfg.npc_min_gain = std::round((cfg.npc_min_gain + dir * 0.005f) * 200.0f) / 200.0f;
                    cfg.npc_min_gain = std::clamp(cfg.npc_min_gain, 0.010f, 0.200f);
                    cfg.npc_keep_gain = std::round(cfg.npc_min_gain * 0.5f * 1000.0f) / 1000.0f;
                    cfg.clamp_all();
                    return true;
                case 2:
                    cfg.pol_min_gain = std::round((cfg.pol_min_gain + dir * 0.005f) * 200.0f) / 200.0f;
                    cfg.pol_min_gain = std::clamp(cfg.pol_min_gain, 0.005f, 0.150f);
                    cfg.pol_keep_gain = std::round(cfg.pol_min_gain * 0.45f * 1000.0f) / 1000.0f;
                    cfg.clamp_all();
                    return true;
                case 3: {
                    int v = static_cast<int>(cfg.hysteresis_ms) + dir * 50;
                    cfg.hysteresis_ms = static_cast<uint32_t>(std::clamp(v, 100, 1500));
                    return true;
                }
                default: break;
            }
        }
        return false;
    }

    // Detects 4-way DualSense Touchpad swipe (0=Left[default], 1=Right, 2=Up, 3=Down; -1=none)
    // Ignores clicks (VH_BTN_TOUCHPAD) and multi-finger rests so camera toggle never misfires.
    int detect_swipe(const PadSample& ps, uint64_t now) {
        if (!ps.connected || ps.touch_num != 1u || (ps.buttons & VH_BTN_TOUCHPAD) != 0u) {
            touch_active_ = false;
            swipe_consumed_ = false;
            return -1;
        }
        int x = static_cast<int>(ps.touch_x);
        int y = static_cast<int>(ps.touch_y);
        if (!touch_active_ || ps.touch_id != touch_start_id_) {
            touch_active_ = true;
            swipe_consumed_ = false;
            touch_start_id_ = ps.touch_id;
            touch_start_x_ = x;
            touch_start_y_ = y;
            touch_start_ms_ = now;
            return -1;
        }
        if (swipe_consumed_) return -1;
        if (now - touch_start_ms_ > 600ULL) return -1; // resting finger, not a swipe

        int dx = x - touch_start_x_;
        int dy = y - touch_start_y_;
        int adx = std::abs(dx);
        int ady = std::abs(dy);

        // Horizontal swipe (touchpad width 1920): >= 380px (~20% width) and clearly horizontal
        if (adx >= 380 && adx >= ady * 2) {
            swipe_consumed_ = true;
            return (dx < 0) ? 0 : 1; // 0=Left (default), 1=Right
        }
        // Vertical swipe (touchpad height 1080): >= 240px (~22% height) and clearly vertical
        if (ady >= 240 && ady * 10 >= adx * 16) {
            swipe_consumed_ = true;
            return (dy < 0) ? 2 : 3; // 2=Up, 3=Down
        }
        return -1;
    }

    void clamp_scroll() {
        int cnt = tab_row_count(tab_);
        if (row_ < 0) row_ = cnt - 1;
        if (row_ >= cnt) row_ = 0;
        if (cnt <= kVisibleRows) {
            scroll_ = 0;
        } else {
            if (row_ < scroll_) scroll_ = row_;
            if (row_ >= scroll_ + kVisibleRows) scroll_ = row_ - kVisibleRows + 1;
            scroll_ = std::clamp(scroll_, 0, cnt - kVisibleRows);
        }
    }

public:
    struct StepOutcome {
        bool opened_now = false;
        bool closed_now = false;
        bool config_changed = false;
        bool need_render = false;
        uint32_t suppress_mask = 0;
    };

    static const char* combo_label(int mode) { return combo_name(mode); }
    bool is_open() const { return open_; }

    void force_close(uint64_t now) {
        open_ = false;
        wait_combo_release_ = false;
        combo_hold_start_ms_ = 0;
        repeat_btn_ = 0;
        close_grace_until_ms_ = now + 150ULL;
    }

    StepOutcome update(const PadSample& ps, bool can_open, ViceConfig& cfg, uint64_t now) {
        StepOutcome out{};
        uint32_t btns = ps.connected ? ps.buttons : 0u;
        uint32_t pressed = btns & ~prev_btns_;
        prev_btns_ = btns;

        int swipe_dir = detect_swipe(ps, now);

        if (toast_until_ms_ != 0 && now >= toast_until_ms_) {
            toast_.clear();
            toast_until_ms_ = 0;
            if (open_) dirty_ = true;
        }

        if (!open_) {
            if (can_open) {
                bool trigger = false;
                if (cfg.menu_combo >= 0 && cfg.menu_combo <= 3) {
                    if (swipe_dir == cfg.menu_combo) trigger = true;
                } else if (cfg.menu_combo == 4) {
                    constexpr uint32_t m = VH_BTN_L1 | VH_BTN_R1 | VH_BTN_DOWN;
                    if ((btns & m) == m) {
                        if (combo_hold_start_ms_ == 0) combo_hold_start_ms_ = now;
                        if (now - combo_hold_start_ms_ >= 100ULL) {
                            out.suppress_mask = VH_BTN_DOWN | VH_BTN_TOUCHPAD;
                        }
                        if (now - combo_hold_start_ms_ >= 350ULL) {
                            trigger = true;
                            wait_combo_release_ = true;
                        }
                    } else {
                        combo_hold_start_ms_ = 0;
                    }
                }
                if (trigger) {
                    open_ = true;
                    combo_hold_start_ms_ = 0;
                    repeat_btn_ = 0;
                    toast_.clear();
                    toast_until_ms_ = 0;
                    dirty_ = true;
                    out.opened_now = true;
                    out.need_render = true;
                    out.suppress_mask = kMenuSuppressMask | VH_BTN_TOUCHPAD;
                    return out;
                }
            } else {
                combo_hold_start_ms_ = 0;
            }
            if (now < close_grace_until_ms_) {
                out.suppress_mask = kMenuSuppressMask;
            }
            return out;
        }

        // Menu is OPEN
        if (!can_open) {
            open_ = false;
            out.closed_now = true;
            close_grace_until_ms_ = now + 200ULL;
            out.suppress_mask = kMenuSuppressMask;
            return out;
        }

        out.suppress_mask = kMenuSuppressMask | VH_BTN_TOUCHPAD;

        if (wait_combo_release_) {
            if ((btns & (VH_BTN_L1 | VH_BTN_R1 | VH_BTN_DOWN | VH_BTN_TOUCHPAD)) == 0u) {
                wait_combo_release_ = false;
            }
            if (dirty_) {
                out.need_render = true;
                dirty_ = false;
            }
            return out;
        }

        // Close & save on CIRCLE or repeating the configured touchpad swipe
        bool swipe_close = (cfg.menu_combo >= 0 && cfg.menu_combo <= 3 && swipe_dir == cfg.menu_combo);
        if ((pressed & VH_BTN_CIRCLE) || swipe_close) {
            open_ = false;
            repeat_btn_ = 0;
            close_grace_until_ms_ = now + 260ULL;
            out.closed_now = true;
            return out;
        }

        // Reset defaults on TRIANGLE
        if (pressed & VH_BTN_TRIANGLE) {
            int keep_combo = cfg.menu_combo;
            cfg = ViceConfig{};
            cfg.menu_combo = keep_combo;
            toast_ = "已还原全部参数为默认值 (按圆圈保存退出)";
            toast_until_ms_ = now + 2500ULL;
            dirty_ = true;
            out.config_changed = true;
        }

        // Switch tabs on L1 / R1
        if (pressed & VH_BTN_L1) {
            tab_ = (tab_ + kTabCount - 1) % kTabCount;
            row_ = 0;
            scroll_ = 0;
            dirty_ = true;
        } else if (pressed & VH_BTN_R1) {
            tab_ = (tab_ + 1) % kTabCount;
            row_ = 0;
            scroll_ = 0;
            dirty_ = true;
        }

        // Navigation + value adjustment with smooth key-repeat
        uint32_t nav_btns = btns & (VH_BTN_UP | VH_BTN_DOWN | VH_BTN_LEFT | VH_BTN_RIGHT);
        uint32_t fire = pressed & (VH_BTN_UP | VH_BTN_DOWN | VH_BTN_LEFT | VH_BTN_RIGHT | VH_BTN_CROSS);
        if (fire & (VH_BTN_UP | VH_BTN_DOWN | VH_BTN_LEFT | VH_BTN_RIGHT)) {
            repeat_btn_ = fire & (VH_BTN_UP | VH_BTN_DOWN | VH_BTN_LEFT | VH_BTN_RIGHT);
            repeat_next_ms_ = now + 320ULL;
        } else if (repeat_btn_ != 0 && (nav_btns & repeat_btn_) == repeat_btn_) {
            if (now >= repeat_next_ms_) {
                fire |= repeat_btn_;
                bool is_lr = (repeat_btn_ & (VH_BTN_LEFT | VH_BTN_RIGHT)) != 0u;
                repeat_next_ms_ = now + (is_lr ? 80ULL : 110ULL);
            }
        } else {
            repeat_btn_ = 0;
        }

        if (fire & VH_BTN_UP) {
            --row_;
            clamp_scroll();
            dirty_ = true;
        } else if (fire & VH_BTN_DOWN) {
            ++row_;
            clamp_scroll();
            dirty_ = true;
        } else if (fire & VH_BTN_LEFT) {
            if (adjust_item(cfg, tab_, row_, -1)) {
                out.config_changed = true;
                dirty_ = true;
            }
        } else if (fire & (VH_BTN_RIGHT | VH_BTN_CROSS)) {
            if (adjust_item(cfg, tab_, row_, +1)) {
                out.config_changed = true;
                dirty_ = true;
            }
        }

        if (dirty_) {
            out.need_render = true;
            dirty_ = false;
        }
        return out;
    }

    MenuRenderState build_view(const ViceConfig& cfg) const {
        MenuRenderState st{};
        st.tab = tab_;
        st.row = row_;
        st.scroll = scroll_;
        st.total_rows = tab_row_count(tab_);
        st.visible_count = std::min(kVisibleRows, st.total_rows - scroll_);
        st.items_above = scroll_;
        st.items_below = std::max(0, st.total_rows - (scroll_ + st.visible_count));
        if (st.items_below > 0) {
            st.has_peek_next = true;
            st.peek_next = describe_item(cfg, tab_, scroll_ + st.visible_count);
        }
        for (int i = 0; i < st.visible_count; ++i) {
            st.rows[i] = describe_item(cfg, tab_, scroll_ + i);
            if (scroll_ + i == row_) st.selected_desc = st.rows[i].desc;
        }
        st.toast = toast_;
        return st;
    }
};

} // namespace vicehud_menu
