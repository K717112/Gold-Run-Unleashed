// The few C library calls the game makes millions of times, as ARM64 code of their own. A call into the runtime leaves the translated code and costs far more than
// the work these do, so they are translated along with the game instead. Long copies and fills still go to the host, which is faster at them.
#pragma once
#include <cstdint>
#include <string>
#include <vector>

namespace gru {

// Where each guest thread keeps what these read, from its thread pointer (inside its own 4 KB block).
constexpr uint32_t kGuestTlsKeys = 200, kGuestTlsValues = 0x800, kGuestTlsSelf = 0xF00;

struct GuestFunction { const char* name; std::vector<uint32_t> code; };

inline const std::vector<GuestFunction>& guest_functions() {
    static const std::vector<GuestFunction> all = {
        // mrs x9, tpidr_el0; ldr x0, [x9, #0xf00]; ret
        {"pthread_self", {0xd53bd049, 0xf9478120, 0xd65f03c0}},
        // cmp w0, #200; b.hs 1f; mrs x9, tpidr_el0; add x9, x9, #0x800; ldr x0, [x9, w0, uxtw #3]; ret; 1: mov x0, #0; ret
        {"pthread_getspecific", {0x7103201f, 0x540000a2, 0xd53bd049, 0x91200129, 0xf8605920, 0xd65f03c0, 0xd2800000, 0xd65f03c0}},
        // cmp w0, #200; b.hs 1f; mrs x9, tpidr_el0; add x9, x9, #0x800; str x1, [x9, w0, uxtw #3]; mov x0, #0; ret; 1: mov x0, #22; ret
        {"pthread_setspecific", {0x7103201f, 0x540000c2, 0xd53bd049, 0x91200129, 0xf8205921, 0xd2800000, 0xd65f03c0, 0xd28002c0, 0xd65f03c0}},
        // mov x1, x0; 1: tst x1, #7; b.eq 2f; ldrb w2, [x1], #1; cbnz w2, 1b; sub x0, x1, x0; sub x0, x0, #1; ret; 2: mov x3, #0x0101010101010101; 3: ldr x2, [x1], #8; sub x4, x2, x3; bic x4, x4, x2; ands x4, x4, #0x8080808080808080; b.eq 3b; rbit x4, x4; clz x4, x4; sub x0, x1, x0; sub x0, x0, #8; add x0, x0, x4, lsr #3; ret
        {"strlen", {0xaa0003e1, 0xf240083f, 0x540000c0, 0x38401422, 0x35ffffa2, 0xcb000020, 0xd1000400, 0xd65f03c0, 0xb200c3e3, 0xf8408422, 0xcb030044, 0x8a220084, 0xf201c084, 0x54ffff80, 0xdac00084, 0xdac01084, 0xcb000020, 0xd1002000, 0x8b440c00, 0xd65f03c0}},
        // 1: ldrb w2, [x0], #1; ldrb w3, [x1], #1; cmp w2, w3; b.ne 2f; cbnz w2, 1b; mov x0, #0; ret; 2: mov x0, #1; cneg x0, x0, lo; ret
        {"strcmp", {0x38401402, 0x38401423, 0x6b03005f, 0x54000081, 0x35ffff82, 0xd2800000, 0xd65f03c0, 0xd2800020, 0xda802400, 0xd65f03c0}},
        // cmp x2, #512; b.hi 9f; mov x3, x0; 1: cmp x2, #16; b.lo 2f; ldp x4, x5, [x1], #16; stp x4, x5, [x3], #16; sub x2, x2, #16; b 1b; 2: tbz x2, #3, 3f; ldr x4, [x1], #8; str x4, [x3], #8; 3: tbz x2, #2, 4f; ldr w4, [x1], #4; str w4, [x3], #4; 4: tbz x2, #1, 5f; ldrh w4, [x1], #2; strh w4, [x3], #2; 5: tbz x2, #0, 6f; ldrb w4, [x1]; strb w4, [x3]; 6: ret; 9: svc #0; ret
        {"memcpy", {0xf108005f, 0x540002a8, 0xaa0003e3, 0xf100405f, 0x540000a3, 0xa8c11424, 0xa8811464, 0xd1004042, 0x17fffffb, 0x36180062, 0xf8408424, 0xf8008464, 0x36100062, 0xb8404424, 0xb8004464, 0x36080062, 0x78402424, 0x78002464, 0x36000062, 0x39400024, 0x39000064, 0xd65f03c0, 0xd4000001, 0xd65f03c0}},
        // cmp x2, #512; b.hi 9f; mov x3, x0; and x1, x1, #0xff; mov x4, #0x0101010101010101; mul x4, x4, x1; 1: cmp x2, #16; b.lo 2f; stp x4, x4, [x3], #16; sub x2, x2, #16; b 1b; 2: tbz x2, #3, 3f; str x4, [x3], #8; 3: tbz x2, #2, 4f; str w4, [x3], #4; 4: tbz x2, #1, 5f; strh w4, [x3], #2; 5: tbz x2, #0, 6f; strb w4, [x3]; 6: ret; 9: svc #0; ret
        {"memset", {0xf108005f, 0x54000268, 0xaa0003e3, 0x92401c21, 0xb200c3e4, 0x9b017c84, 0xf100405f, 0x54000083, 0xa8811064, 0xd1004042, 0x17fffffc, 0x36180042, 0xf8008464, 0x36100042, 0xb8004464, 0x36080042, 0x78002464, 0x36000042, 0x39000064, 0xd65f03c0, 0xd4000001, 0xd65f03c0}},
    };
    return all;
}

}  // namespace gru
