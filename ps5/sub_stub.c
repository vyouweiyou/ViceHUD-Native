#include <stdint.h>

#ifndef ADDR_NATIVE_LOCK_ASM
#define ADDR_NATIVE_LOCK_ASM "0x00401050"
#endif
#ifndef ADDR_SUB_ADD
#define ADDR_SUB_ADD       0x01246d90ULL
#endif
#ifndef ADDR_SUB_MGR_PTR
#define ADDR_SUB_MGR_PTR   0x0d172590ULL
#endif
#ifndef ADDR_GAME_TIME_MS
#define ADDR_GAME_TIME_MS  0x0eb99610ULL
#endif

typedef uint32_t (*SubAddFn)(uintptr_t mgr, void* rec, uint8_t flag);

typedef struct {
    volatile uint32_t cmd;        // +0x00: 0=idle, 1=add, 2=remove
    volatile uint32_t seq;        // +0x04: incremented when processed
    volatile uint32_t duration;   // +0x08: duration_ms
    volatile uint32_t target_id;  // +0x0c: id to remove
    volatile uint32_t result_id;  // +0x10: returned id from add
    volatile uint32_t status;     // +0x14: 1=ok, 2=no_mgr, 3=queue_full, 4=bad_len
    volatile uint32_t ticks;      // +0x18: script-thread tick counter
    volatile uint32_t text_len;   // +0x1c: utf8 byte length (<= 500)
    char text[512];               // +0x20: null-terminated utf8
} Mailbox;

static void zero_mem(uint8_t* p, uint32_t n) {
    for (uint32_t i = 0; i < n; ++i) p[i] = 0;
}

__attribute__((noinline, used))
void process_mailbox(Mailbox* mb) {
    mb->ticks++;
    uint32_t c = mb->cmd;
    if (c == 0) return;

    uintptr_t mgr = *(volatile uintptr_t*)ADDR_SUB_MGR_PTR;
    if (!mgr) {
        mb->status = 2;
        mb->cmd = 0;
        mb->seq++;
        return;
    }

    if (c == 1) {
        uint32_t len = mb->text_len;
        if (len == 0 || len > 500) {
            mb->status = 4;
            mb->cmd = 0;
            mb->seq++;
            return;
        }
        uint32_t pending = *(volatile uint32_t*)(mgr + 0x114);
        uint32_t cap = *(volatile uint32_t*)(mgr + 0x110);
        if (pending >= cap) {
            mb->status = 3;
            mb->cmd = 0;
            mb->seq++;
            return;
        }

        uint8_t rec[0x60];
        zero_mem(rec, sizeof(rec));
        if (len <= 14) {
            for (uint32_t i = 0; i < len; ++i) rec[0x10 + i] = (uint8_t)mb->text[i];
            rec[0x10 + len] = 0;
            rec[0x1f] = (uint8_t)(len | 0x80u);
        } else {
            *(uintptr_t*)(rec + 0x10) = (uintptr_t)mb->text;
            *(uint16_t*)(rec + 0x18) = (uint16_t)len;
            *(uint16_t*)(rec + 0x1a) = (uint16_t)(len + 1);
            rec[0x1f] = 0;
        }

        *(uint32_t*)(rec + 0x20) = 0;
        *(uint32_t*)(rec + 0x24) = 0x3adb3357u;
        *(uint32_t*)(rec + 0x28) = 0xb5ee7624u;
        *(uint32_t*)(rec + 0x2c) = 0x0001ffffu;
        *(uint32_t*)(rec + 0x30) = 0x0001ffffu;
        *(uint32_t*)(rec + 0x3c) = 1u;
        *(uint32_t*)(rec + 0x40) = 7u;
        *(uint32_t*)(rec + 0x44) = 0u;
        *(uint32_t*)(rec + 0x48) = mb->duration;
        *(uint32_t*)(rec + 0x4c) = 0x4200u;
        *(uint32_t*)(rec + 0x50) = 0u;
        *(uint32_t*)(rec + 0x54) = *(volatile uint32_t*)ADDR_GAME_TIME_MS;
        rec[0x58] = 3u;
        *(uint32_t*)(rec + 0x59) = 0x01000001u;

        SubAddFn add_fn = (SubAddFn)ADDR_SUB_ADD;
        mb->result_id = add_fn(mgr, rec, 1);
        mb->status = 1;
        mb->cmd = 0;
        mb->seq++;
    } else if (c == 2) {
        uint32_t cap = *(volatile uint32_t*)(mgr + 0x68);
        volatile uint32_t* cnt_ptr = (volatile uint32_t*)(mgr + 0x6c);
        uint32_t cur = *cnt_ptr;
        uint32_t ok = 0;
        while (cur < cap) {
            if (__sync_bool_compare_and_swap(cnt_ptr, cur, cur + 1)) {
                *(volatile uint64_t*)(mgr + 0x70 + (uint64_t)cur * 8ULL) = (uint64_t)mb->target_id;
                ok = 1;
                break;
            }
            cur = *cnt_ptr;
        }
        mb->status = ok ? 1 : 3;
        mb->cmd = 0;
        mb->seq++;
    } else {
        mb->cmd = 0;
        mb->seq++;
    }
}

// Entry at CAVE_A12 (0x08a0fea0), Mailbox at CAVE_A12 + 0x400 (0x08a102a0).
__attribute__((naked, section(".text.entry")))
void hook_entry(void) {
    __asm__ volatile(
        "push %rdi\n\t"
        "push %rsi\n\t"
        "push %rdx\n\t"
        "push %rcx\n\t"
        "push %r8\n\t"
        "push %r9\n\t"
        "push %r10\n\t"
        "push %r11\n\t"
        "push %rax\n\t"
        "lea hook_entry(%rip), %rdi\n\t"
        "add $0x400, %rdi\n\t"
        "call process_mailbox\n\t"
        "pop %rax\n\t"
        "pop %r11\n\t"
        "pop %r10\n\t"
        "pop %r9\n\t"
        "pop %r8\n\t"
        "pop %rcx\n\t"
        "pop %rdx\n\t"
        "pop %rsi\n\t"
        "pop %rdi\n\t"
        "movabs $" ADDR_NATIVE_LOCK_ASM ", %rax\n\t"
        "jmp *%rax\n\t"
    );
}
