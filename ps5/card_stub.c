// Freestanding in-process GFx Microkernel for GTA VI (PPSA38500 01.002.001)
// Lives in unused .ctor cave CAVE_B04 (0x050c6f00, 4,832 bytes; 100% code).
// Mailbox lives in RW BSS tail (0x0e4d8000, 16 KiB); internal state at 0x0e4dc000 (16 KiB).
// Generic slot-based GFx renderer + per-frame EaseOutCubic dt interpolator + Sprite scrollRect clipping.

#include <stdint.h>
#include <stdbool.h>
#include "gfx_protocol.h"

#ifndef GAME_UI_GET_MEMBER
#define GAME_UI_GET_MEMBER    0x02149810ULL
#endif
#ifndef GAME_UI_SET_MEMBER
#define GAME_UI_SET_MEMBER    0x0214c170ULL
#endif
#ifndef GAME_UI_CREATE_OBJECT
#define GAME_UI_CREATE_OBJECT 0x0214f9b0ULL
#endif
#ifndef GAME_UI_INVOKE_METHOD
#define GAME_UI_INVOKE_METHOD 0x021516d0ULL
#endif
#ifndef GAME_UI_FIND_OBJECT
#define GAME_UI_FIND_OBJECT   0x091df110ULL
#endif
#ifndef GAME_TIME_MS_ADDR
#define GAME_TIME_MS_ADDR     0x0eb99610ULL
#endif
#ifndef STUB_MBOX_ADDR
#define STUB_MBOX_ADDR        VH_MBOX_ADDR
#endif
#ifndef STUB_STATE_ADDR
#define STUB_STATE_ADDR       VH_STATE_ADDR
#endif

typedef struct UiValue {
    uint64_t r0, r1, r2;
    uint32_t type, pad;
    uint64_t value;
    uint64_t extra;
} UiValue;

typedef bool (*UiMemberFn)(void* movie, uintptr_t obj, const char* name, UiValue* val, int z0, int z1);
typedef bool (*UiCreateFn)(void* movie, UiValue* out, const char* cls, UiValue* args, int cnt, int z0);
typedef bool (*UiInvokeFn)(void* movie, uintptr_t obj, void* res, const char* method, UiValue* args, int cnt);
typedef void (*AcqFn)(uintptr_t object);

typedef struct AnimTrack {
    float cur_x, cur_y, cur_a;
    float start_x, start_y, start_a;
    uint32_t start_ms;
    uint32_t dur_ms;
    uint32_t last_anim_seq;
    uint32_t last_html_seq;
    uint8_t  anim_active;
    uint8_t  is_visible;
    uint8_t  pad[2];
    float    meas_w, meas_h;
} AnimTrack;

typedef struct VhState {
    uint64_t  magic;
    uintptr_t hud;
    uint32_t  last_clip_seq;
    uint8_t   was_master_vis;
    uint8_t   any_anim_active;
    uint8_t   clip_ok;
    uint8_t   pad0;
    UiValue   scratch;
    UiValue   root;
    UiValue   lyric_clip;
    UiValue   clip_rect;
    UiValue   rect_tf[VH_MAX_RECTS];
    UiValue   text_sh[VH_MAX_TEXTS];
    UiValue   text_fg[VH_MAX_TEXTS];
    AnimTrack rect_anim[VH_MAX_RECTS];
    AnimTrack text_anim[VH_MAX_TEXTS];
} VhState;

static __attribute__((noinline)) UiValue* ui_val(UiValue* v, uint32_t type, uint64_t bits) {
    v->r0 = ~0ULL;
    v->r1 = ~0ULL;
    v->r2 = 0;
    v->type = type;
    v->pad = 0;
    v->value = bits;
    v->extra = 0;
    return v;
}

static __attribute__((noinline)) void ui_set(void* movie, uintptr_t obj, const char* name, uint32_t type, uint64_t bits) {
    VhState* st = (VhState*)(uintptr_t)STUB_STATE_ADDR;
    ((UiMemberFn)(uintptr_t)GAME_UI_SET_MEMBER)(movie, obj, name, ui_val(&st->scratch, type, bits), 0, 0);
}

static __attribute__((noinline)) void ui_num(void* movie, uintptr_t obj, const char* name, float v) {
    union { double d; uint64_t u; } b;
    b.d = (double)v;
    ui_set(movie, obj, name, 5, b.u);
}

static __attribute__((noinline)) void place_tf(void* movie, UiValue* f, float x, float y, float a) {
    if (!f->type) return;
    uintptr_t o = f->value;
    ui_num(movie, o, "x", x);
    ui_num(movie, o, "y", y);
    ui_num(movie, o, "alpha", a);
    ui_set(movie, o, "visible", 2, 1);
}

static __attribute__((noinline)) void hide_tf(void* movie, UiValue* f) {
    if (f->type) ui_set(movie, f->value, "visible", 2, 0);
}

static __attribute__((noinline)) void make_tf(void* movie, UiValue* parent, UiValue* out, uint32_t embed, bool wrap) {
    ui_val(out, 0, 0);
    if (!((UiCreateFn)(uintptr_t)GAME_UI_CREATE_OBJECT)(movie, out, "flash.text.TextField", 0, 0, 0))
        return;
    ui_set(movie, out->value, "embedFonts", 2, embed ? 1 : 0);
    ui_set(movie, out->value, "visible", 2, 0);
    if (wrap) {
        ui_set(movie, out->value, "wordWrap", 2, 1);
        ui_set(movie, out->value, "multiline", 2, 1);
    }
    ((UiInvokeFn)(uintptr_t)GAME_UI_INVOKE_METHOD)(movie, parent->value, 0, "addChild", out, 1);
}

static __attribute__((noinline)) void apply_clip(void* movie, VhState* st, VhMailbox* mb) {
    if (!st->clip_ok) return;
    float cw = mb->clip_w, ch = mb->clip_h;
    if (cw < 200.0f || cw > 3840.0f) cw = 1320.0f;
    if (ch < 100.0f || ch > 2160.0f) ch = 560.0f;
    ui_num(movie, st->lyric_clip.value, "x", mb->clip_x);
    ui_num(movie, st->lyric_clip.value, "y", mb->clip_y);
    UiValue args[4];
    union { double d; uint64_t u; } b[4];
    b[0].d = 0.0; b[1].d = 0.0; b[2].d = (double)cw; b[3].d = (double)ch;
    for (int i = 0; i < 4; ++i) ui_val(&args[i], 5, b[i].u);
    ui_val(&st->clip_rect, 0, 0);
    if (((UiCreateFn)(uintptr_t)GAME_UI_CREATE_OBJECT)(movie, &st->clip_rect, "flash.geom.Rectangle", args, 4, 0)) {
        ((UiMemberFn)(uintptr_t)GAME_UI_SET_MEMBER)(movie, st->lyric_clip.value, "scrollRect", &st->clip_rect, 0, 0);
    }
}

static __attribute__((noinline)) void draw_rect(void* movie, UiValue* f, uint32_t rgb, float x, float y, float w, float h, float a, bool vis) {
    if (!f->type) return;
    uintptr_t o = f->value;
    if (!vis) {
        ui_set(movie, o, "visible", 2, 0);
        return;
    }
    ui_num(movie, o, "width", w);
    ui_num(movie, o, "height", h);
    ui_set(movie, o, "background", 2, 1);
    ui_num(movie, o, "backgroundColor", (float)rgb);
    ui_set(movie, o, "htmlText", 6, (uintptr_t)"");
    place_tf(movie, f, x, y, a);
}

static __attribute__((noinline)) void make_shadow_html(char* dst, const char* src, int cap) {
    int i = 0;
    while (src[i] && i < cap - 1) {
        dst[i] = src[i];
        if (i >= 7 &&
            src[i - 7] == 'c' && src[i - 6] == 'o' && src[i - 5] == 'l' && src[i - 4] == 'o' &&
            src[i - 3] == 'r' && src[i - 2] == '=' && src[i - 1] == '"' && src[i] == '#') {
            int k = 1;
            while (k <= 6 && src[i + k] && i + k < cap - 1) {
                dst[i + k] = '0';
                ++k;
            }
            i += k;
            continue;
        }
        ++i;
    }
    dst[i] = '\0';
}

static __attribute__((noinline)) float measure_member(void* movie, uintptr_t o, const char* prop, float def_v, float lo, float hi) {
    VhState* st = (VhState*)(uintptr_t)STUB_STATE_ADDR;
    ui_val(&st->scratch, 0, 0);
    if (((UiMemberFn)(uintptr_t)GAME_UI_GET_MEMBER)(movie, o, prop, &st->scratch, 0, 0) && st->scratch.type == 5) {
        union { uint64_t u; double d; } v;
        v.u = st->scratch.value;
        float fv = (float)v.d;
        if (fv > lo && fv < hi) return fv;
    }
    return def_v;
}

static __attribute__((noinline)) void set_text_html(void* movie, UiValue* f, const char* html, float w, uint32_t emb, float* out_w, float* out_h) {
    if (!f->type) return;
    uintptr_t o = f->value;
    ui_set(movie, o, "embedFonts", 2, emb ? 1 : 0);
    ui_num(movie, o, "width", w);
    ui_num(movie, o, "height", 420.0f);
    ui_set(movie, o, "htmlText", 6, (uintptr_t)html);
    float th = measure_member(movie, o, "textHeight", 32.0f, 4.0f, 400.0f);
    if (out_h) *out_h = th;
    if (out_w) *out_w = measure_member(movie, o, "textWidth", w, 12.0f, w);
    ui_num(movie, o, "height", th + 12.0f);
}

static __attribute__((noinline)) bool step_anim(AnimTrack* tr, uint32_t now_ms,
                                                uint32_t anim_seq, uint32_t dur_ms, bool from_exp,
                                                float tx, float ty, float ta,
                                                float fx, float fy, float fa) {
    if (anim_seq != tr->last_anim_seq) {
        tr->last_anim_seq = anim_seq;
        if (dur_ms == 0) {
            tr->cur_x = tx; tr->cur_y = ty; tr->cur_a = ta;
            tr->anim_active = 0;
            return false;
        }
        if (from_exp || !tr->is_visible) {
            tr->start_x = fx; tr->start_y = fy; tr->start_a = fa;
        } else {
            tr->start_x = tr->cur_x; tr->start_y = tr->cur_y; tr->start_a = tr->cur_a;
        }
        tr->start_ms = now_ms;
        tr->dur_ms = dur_ms;
        tr->anim_active = 1;
    }
    if (!tr->anim_active) {
        tr->cur_x = tx; tr->cur_y = ty; tr->cur_a = ta;
        return false;
    }
    uint32_t el = now_ms - tr->start_ms;
    if (el >= tr->dur_ms || el > 60000u) {
        tr->cur_x = tx; tr->cur_y = ty; tr->cur_a = ta;
        tr->anim_active = 0;
        return false;
    }
    float u = 1.0f - (float)el / (float)tr->dur_ms;
    float e = 1.0f - (u * u * u); // EaseOutCubic
    tr->cur_x = tr->start_x + (tx - tr->start_x) * e;
    tr->cur_y = tr->start_y + (ty - tr->start_y) * e;
    tr->cur_a = tr->start_a + (ta - tr->start_a) * e;
    return true;
}

static __attribute__((noinline)) void hide_text_slot(void* movie, VhState* st, VhTextSlot* s, int i) {
    hide_tf(movie, &st->text_sh[i]);
    hide_tf(movie, &st->text_fg[i]);
    if (s->bg_rect_idx >= 0 && s->bg_rect_idx < VH_MAX_RECTS) hide_tf(movie, &st->rect_tf[s->bg_rect_idx]);
    if (s->bar_rect_idx >= 0 && s->bar_rect_idx < VH_MAX_RECTS) hide_tf(movie, &st->rect_tf[s->bar_rect_idx]);
    st->text_anim[i].is_visible = 0;
    st->text_anim[i].anim_active = 0;
}

static __attribute__((noinline)) void hide_all(void* movie, VhState* st) {
    for (int i = 0; i < VH_MAX_RECTS; ++i) {
        hide_tf(movie, &st->rect_tf[i]);
        st->rect_anim[i].is_visible = 0;
        st->rect_anim[i].anim_active = 0;
    }
    for (int i = 0; i < VH_MAX_TEXTS; ++i) {
        hide_tf(movie, &st->text_sh[i]);
        hide_tf(movie, &st->text_fg[i]);
        st->text_anim[i].is_visible = 0;
        st->text_anim[i].anim_active = 0;
    }
    st->any_anim_active = 0;
}

static void card_tick(uintptr_t hud) {
    VhMailbox* mb = (VhMailbox*)(uintptr_t)STUB_MBOX_ADDR;
    VhState* st = (VhState*)(uintptr_t)STUB_STATE_ADDR;

    uintptr_t holder = *(uintptr_t*)(hud + 0xc0);
    if (!holder) return;
    void* movie = *(void**)(holder + 0x18);
    if (!movie) return;

    if (st->magic != VH_STATE_MAGIC || st->hud != hud) {
        ui_val(&st->root, 0, 0);
        if (!((UiCreateFn)(uintptr_t)GAME_UI_FIND_OBJECT)(movie, &st->root, "root", 0, 0, 0))
            return;

        ui_val(&st->lyric_clip, 0, 0);
        st->clip_ok = 0;
        if (((UiCreateFn)(uintptr_t)GAME_UI_CREATE_OBJECT)(movie, &st->lyric_clip, "flash.display.Sprite", 0, 0, 0)) {
            ((UiInvokeFn)(uintptr_t)GAME_UI_INVOKE_METHOD)(movie, st->root.value, 0, "addChild", &st->lyric_clip, 1);
            st->clip_ok = 1;
            apply_clip(movie, st, mb);
        }

        uint32_t emb = mb->embed_fonts;
        for (int i = 0; i < VH_MAX_RECTS; ++i) {
            make_tf(movie, &st->root, &st->rect_tf[i], 0, false);
            st->rect_anim[i].last_anim_seq = 0;
            st->rect_anim[i].anim_active = 0;
            st->rect_anim[i].is_visible = 0;
        }
        for (int i = 0; i < VH_MAX_TEXTS; ++i) {
            UiValue* parent = (st->clip_ok && i >= VH_LYRIC_SLOT_MIN && i <= VH_LYRIC_SLOT_MAX)
                              ? &st->lyric_clip : &st->root;
            make_tf(movie, parent, &st->text_sh[i], emb, true);
            make_tf(movie, parent, &st->text_fg[i], emb, true);
            st->text_anim[i].last_anim_seq = 0;
            st->text_anim[i].last_html_seq = 0;
            st->text_anim[i].anim_active = 0;
            st->text_anim[i].is_visible = 0;
        }

        st->magic = VH_STATE_MAGIC;
        st->hud = hud;
        st->last_clip_seq = mb->clip_seq;
        st->was_master_vis = 0;
        st->any_anim_active = 0;
        mb->init_ok = 1;
        mb->applied_rev = mb->revision - 1;
    }

    uint32_t rev = mb->revision;
    if (!mb->master_visible) {
        if (st->was_master_vis) {
            hide_all(movie, st);
            st->was_master_vis = 0;
        }
        mb->applied_rev = rev;
        return;
    }

    bool rev_changed = (rev != mb->applied_rev) || !st->was_master_vis;
    if (!rev_changed && !st->any_anim_active) return;

    if (mb->clip_seq != st->last_clip_seq) {
        apply_clip(movie, st, mb);
        st->last_clip_seq = mb->clip_seq;
    }

    uint32_t now_ms = *(volatile uint32_t*)(uintptr_t)GAME_TIME_MS_ADDR;
    uint32_t emb = mb->embed_fonts;
    uint8_t any_anim = 0;

    // 1. Update Text Slots (0..11)
    for (int i = 0; i < VH_MAX_TEXTS; ++i) {
        VhTextSlot* s = &mb->texts[i];
        AnimTrack* tr = &st->text_anim[i];

        bool want_vis = ((s->flags & VH_TF_VISIBLE) != 0) && (s->html[0] != '\0');
        if (!want_vis) {
            if (tr->is_visible) {
                hide_text_slot(movie, st, s, i);
            }
            continue;
        }

        // Only update htmlText & measure when html_seq changes (never during animation frames!)
        if (s->html_seq != tr->last_html_seq) {
            float w = s->w;
            if (w < 100.0f || w > 3000.0f) w = 1200.0f;
            if (s->flags & VH_TF_SHADOW) {
                char sh_buf[VH_HTML_CAP];
                make_shadow_html(sh_buf, s->html, VH_HTML_CAP);
                set_text_html(movie, &st->text_sh[i], sh_buf, w, emb, 0, 0);
            }
            float mw = w, mh = 32.0f;
            set_text_html(movie, &st->text_fg[i], s->html, w, emb, &mw, &mh);
            tr->meas_w = mw;
            tr->meas_h = mh;
            s->measured_w = mw;
            s->measured_h = mh;
            s->measured_seq = s->html_seq;
            tr->last_html_seq = s->html_seq;
        }

        bool was_anim = (tr->anim_active != 0);
        bool active = step_anim(tr, now_ms, s->anim_seq, s->anim_dur_ms,
                                (s->flags & VH_TF_FROM_EXPLICIT) != 0,
                                s->x, s->y, s->alpha,
                                s->from_x, s->from_y, s->from_alpha);
        if (active) any_anim = 1;

        if ((s->flags & VH_TF_FADE_HIDE) && !active && tr->cur_a <= 0.01f) {
            hide_text_slot(movie, st, s, i);
            continue;
        }

        if (rev_changed || active || was_anim || !tr->is_visible) {
            float px = tr->cur_x;
            float py = tr->cur_y;
            float pa = tr->cur_a;
            if (!st->clip_ok && i >= VH_LYRIC_SLOT_MIN && i <= VH_LYRIC_SLOT_MAX) {
                px += mb->clip_x;
                py += mb->clip_y;
            }
            place_tf(movie, &st->text_fg[i], px, py, pa);
            if (s->flags & VH_TF_SHADOW) {
                place_tf(movie, &st->text_sh[i], px + s->shadow_dx, py + s->shadow_dy, pa * s->shadow_alpha_mul);
            } else {
                hide_tf(movie, &st->text_sh[i]);
            }
            if (s->flags & VH_TF_HUG_STRIP) {
                float rh = tr->meas_h + 16.0f;
                float sw = tr->meas_w + 32.0f;
                if (sw > s->w + 32.0f) sw = s->w + 32.0f;
                if (s->bg_rect_idx >= 0 && s->bg_rect_idx < VH_MAX_RECTS) {
                    draw_rect(movie, &st->rect_tf[s->bg_rect_idx], 0x000000u,
                              px - 14.0f, py - 6.0f, sw, rh, s->bg_alpha * pa, true);
                }
                if (s->bar_rect_idx >= 0 && s->bar_rect_idx < VH_MAX_RECTS) {
                    draw_rect(movie, &st->rect_tf[s->bar_rect_idx], s->bar_rgb,
                              px - 14.0f, py - 6.0f, 4.0f, rh, s->bar_alpha * pa, true);
                }
            }
            tr->is_visible = 1;
        }
    }

    // 2. Update Standalone Rect Slots (skipping those owned by VH_TF_HUG_STRIP)
    for (int i = 0; i < VH_MAX_RECTS; ++i) {
        VhRectSlot* r = &mb->rects[i];
        if (r->flags & VH_RF_OWNED_BY_TEXT) continue;
        AnimTrack* tr = &st->rect_anim[i];
        bool want_vis = ((r->flags & VH_RF_VISIBLE) != 0);
        if (!want_vis) {
            if (tr->is_visible) {
                hide_tf(movie, &st->rect_tf[i]);
                tr->is_visible = 0;
                tr->anim_active = 0;
            }
            continue;
        }
        bool was_anim = (tr->anim_active != 0);
        bool active = step_anim(tr, now_ms, r->anim_seq, r->anim_dur_ms,
                                (r->flags & VH_RF_FROM_EXPLICIT) != 0,
                                r->x, r->y, r->alpha,
                                r->from_x, r->from_y, r->from_alpha);
        if (active) any_anim = 1;
        if ((r->flags & VH_RF_FADE_HIDE) && !active && tr->cur_a <= 0.01f) {
            hide_tf(movie, &st->rect_tf[i]);
            tr->is_visible = 0;
            continue;
        }
        if (rev_changed || active || was_anim || !tr->is_visible) {
            draw_rect(movie, &st->rect_tf[i], r->rgb,
                      tr->cur_x, tr->cur_y, r->w, r->h, tr->cur_a, true);
            tr->is_visible = 1;
        }
    }

    st->any_anim_active = any_anim;
    st->was_master_vis = 1;
    mb->applied_rev = rev;
}

__attribute__((section(".text.entry"), used))
void acq_entry(uintptr_t object) {
    VhMailbox* mb = (VhMailbox*)(uintptr_t)STUB_MBOX_ADDR;
    AcqFn orig = (AcqFn)(uintptr_t)mb->orig_acq;
    if (orig) orig(object);
    if (mb->hud_obj && object == mb->hud_obj) {
        mb->ticks = mb->ticks + 1;
        card_tick(object);
    }
}
