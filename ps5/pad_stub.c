// Freestanding scePadReadState hook stub for ViceHUD Native v0.10.0
// Lives in unused 320 B RX gap at CAVE_SUB + 0x2c0..0x3ff; RW mailbox at card_mbox_addr + 0x2000.
// Captures Digital buttons + DualSense Touchpad touch[0] (x, y, id, touchNum) with 30-frame anti-lockout watchdog.
#include <stdint.h>
#include "gfx_protocol.h"

#ifndef STUB_PAD_MBOX_ADDR
#define STUB_PAD_MBOX_ADDR (VH_MBOX_ADDR + VH_PAD_MBOX_OFFSET)
#endif

typedef int (*PadReadStateFn)(int handle, uint8_t* data);

__attribute__((section(".text.entry"), used))
int pad_entry(int handle, uint8_t* data) {
    VhPadMailbox* mb = (VhPadMailbox*)(uintptr_t)STUB_PAD_MBOX_ADDR;
    PadReadStateFn orig = (PadReadStateFn)(uintptr_t)mb->orig_fn;
    int ret = orig(handle, data);
    if (ret == 0 && data != (uint8_t*)0 && mb->enabled != 0u) {
        uint32_t ticks = mb->pad_ticks + 1u;
        mb->pad_ticks = ticks;
        uint8_t conn = data[0x4c];
        mb->connected = (uint32_t)conn;
        if (conn != 0u) {
            uint32_t btns = *(volatile uint32_t*)data;
            if ((btns & VH_BTN_INTERCEPTED) != 0u) {
                mb->buttons = 0u;
                mb->touch_info = 0u;
            } else {
                mb->buttons = btns;
                uint8_t tnum = data[0x34];
                mb->touch_info = (uint32_t)tnum | ((uint32_t)data[0x40] << 8);
                mb->touch_xy   = *(volatile uint32_t*)(data + 0x3c);
                uint32_t mask = mb->suppress_mask;
                // Hardware-grade anti-lockout watchdog: only suppress if external payload refreshed hb within 30 frames (~0.5s)
                if (mask != 0u && (uint32_t)(ticks - mb->hb_pad_ticks) <= 30u) {
                    *(volatile uint32_t*)data = btns & ~mask;
                    data[0x34] = 0u; // suppress touchpad input from reaching GTA VI while menu is open
                }
            }
        } else {
            mb->buttons = 0u;
            mb->touch_info = 0u;
        }
    }
    return ret;
}
