#pragma once
// Dual-Version GTA VI (PPSA38500) Runtime Address Profiles (base 0x400000, no ASLR)
// Supports both 01.002.001 (legacy) and 01.003.001 (live-verified on PS5) automatically.

#include <cstddef>
#include <cstdint>
#include "sub_stub_bin.h"
#include "card_stub_bin.h"
#include "pad_stub_bin.h"

struct GameProfile {
    const char* version_name;

    // Signature & Hook targets
    uint64_t player_ped_id;
    uint64_t hook_site;        // `call native_lock` inside GET_ENTITY_COORDS
    uint64_t cave_sub;         // Unused boot-only .ctor cave for sub_stub + mailbox
    uint64_t cave_card;        // Unused boot-only .ctor cave for GFx microkernel
    uint64_t card_mbox_addr;   // 16 KiB RW VhMailbox in BSS tail
    uint64_t card_state_addr;  // 16 KiB RW VhState in BSS tail
    uint64_t old_mbox_addr;    // Legacy v0.5.3 mailbox (0 if N/A)
    uint64_t old_state_addr;   // Legacy v0.5.3 state (0 if N/A)

    uint64_t acq_slot;         // GAME_ONACQUIRE_SLOT
    uint64_t acq_orig;         // Expected original GAME_ONACQUIRE fn ptr
    uint64_t hud_list;         // GAME_HUD_LIST
    uint64_t hud_ready;        // GAME_HUD_READY

    uint64_t sub_mgr_ptr;      // SubtitleManager*
    uint64_t game_time_ms;     // GAME_TIME_MS
    uint64_t code_paused;
    uint64_t user_paused;
    uint64_t sys_paused;

    uint64_t wave_pool;        // { u64 base, u32 count, u32 stride }
    uint64_t active_mask;      // 160 bytes bitmap
    uint64_t node_kinds;       // ACTIVE_MASK + 0xaa8
    uint64_t wave_vtable;      // kind=0 source node vtable
    uint64_t recv_vtable;      // kind=3 bus receiver vtable
    uint64_t bank_pool_ptr;
    uint64_t audio_engine;
    uint64_t edge_table;
    uint64_t radio_mgr_ptr;

    uint64_t text_obj_vtable;
    uint64_t text_store_pool;
    uint64_t text_store_stride;
    uint64_t text_store_count;
    uint64_t text_store_bitmap;

    // Gamepad scePadReadState hook (rage::ioPad::Update -> CAVE_SUB + 0x2c0)
    uint64_t pad_call_site;
    uint64_t pad_plt;

    uint8_t  orig_hook_call[5];
    uint8_t  orig_cave_sub[8];
    uint8_t  orig_cave_card[8];
    uint8_t  orig_pad_call[5];

    const uint8_t* sub_stub_bytes;
    size_t         sub_stub_size;
    const uint8_t* card_stub_bytes;
    size_t         card_stub_size;
    const uint8_t* pad_stub_bytes;
    size_t         pad_stub_size;
};

static constexpr GameProfile kProfiles[2] = {
    // 0: GTA VI PPSA38500 01.002.001 (Live-Verified)
    {
        "01.002.001",
        0x0707c1d0ULL, 0x06f5d311ULL,
        0x08a0fea0ULL, 0x050c6f00ULL,
        0x0e4d8000ULL, 0x0e4dc000ULL, 0x0628fd40ULL, 0x050c7e00ULL,
        0x0a6caff0ULL, 0x01b53b30ULL,
        0x0eb6f4d0ULL, 0x0b3a9500ULL,
        0x0d172590ULL, 0x0eb99610ULL,
        0x0eb99700ULL, 0x0eb99701ULL, 0x0eb586b2ULL,
        0x0e133f80ULL, 0x0e12cbb0ULL, 0x0e12d658ULL,
        0x0a795598ULL, 0x0a795498ULL,
        0x0e179e00ULL, 0x0ebbb860ULL, 0x0e10a530ULL, 0x0e0ec6c0ULL,
        0x0a7b7d20ULL, 0x0eb6b238ULL, 0x0eb6b240ULL, 0x0eb6b244ULL, 0x0eb6b258ULL,
        0x088123fdULL, 0x09367390ULL,
        {0xe8, 0x3a, 0x3d, 0x4a, 0xf9},
        {0x48, 0x8d, 0x05, 0x69, 0x8a, 0x63, 0xfb, 0x48},
        {0x55, 0x48, 0x89, 0xe5, 0x41, 0x57, 0x41, 0x56},
        {0xe8, 0x8e, 0x4f, 0xb5, 0x00},
        kSubStub01002001Bytes, sizeof(kSubStub01002001Bytes),
        kCardStub01002001Bytes, sizeof(kCardStub01002001Bytes),
        kPadStub01002001Bytes, sizeof(kPadStub01002001Bytes),
    },
    // 1: GTA VI PPSA38500 01.003.001 (Live-Verified)
    {
        "01.003.001",
        0x06f98eb0ULL, 0x06e7eb51ULL,
        0x06054a20ULL, 0x05a6a240ULL,
        0x0e3f4000ULL, 0x0e3f8000ULL, 0ULL, 0ULL,
        0x0a626ec0ULL, 0x01d4fbf0ULL,
        0x0ea8bc00ULL, 0x0b302ec0ULL,
        0x0d08dd30ULL, 0x0eab5d30ULL,
        0x0eab5e20ULL, 0x0eab5e21ULL, 0x0ea74db2ULL,
        0x0e050580ULL, 0x0e0491b0ULL, 0x0e049c58ULL,
        0x0a6f1688ULL, 0x0a6f1588ULL,
        0x0e096400ULL, 0x0ead7f80ULL, 0x0e026b30ULL, 0x0e008a10ULL,
        0x0a713e10ULL, 0x0ea87968ULL, 0x0ea87970ULL, 0x0ea87974ULL, 0x0ea87988ULL,
        0x08789fbdULL, 0x092c7380ULL,
        {0xe8, 0xea, 0x24, 0x58, 0xf9},
        {0x05, 0x4c, 0x89, 0x3d, 0xc0, 0x96, 0x41, 0x05},
        {0x52, 0xfe, 0x48, 0x89, 0x3d, 0x97, 0xf4, 0x92},
        {0xe8, 0xbe, 0xd3, 0xb3, 0x00},
        kSubStub01003001Bytes, sizeof(kSubStub01003001Bytes),
        kCardStub01003001Bytes, sizeof(kCardStub01003001Bytes),
        kPadStub01003001Bytes, sizeof(kPadStub01003001Bytes),
    },
};
