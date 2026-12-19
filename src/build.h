// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include <cstdint>

// Mortal Kombat 11 comes as two programs, MK11.exe (DirectX 11) and MK11_DX12.exe, made from the same source.
// Every address the mod uses exists once for each of them. Evidence: docs/engine-findings.md.
namespace mka {

struct Build {
    const char* name;
    uint32_t link_time, image_size;  // from the program's header
    // Data.
    uintptr_t game, serials, pads, arena_left_end, arena_axis, left_limit, right_limit, entry_state;
    uintptr_t own_text_box;          // the jump that decides between Steam's keyboard and the game's own box
    uintptr_t krypt, krypt_ready, names, krypt_component, ray_query;
    uintptr_t krypt_ray;             // function: (from, to, 0), true on a hit
};

inline constexpr Build kBuilds[] = {
    {"DirectX 11", 0x6915CC2D, 0x3E26000, 0x34B4E20, 0x363E4B8, 0x3568100, 0x31EB988, 0x31EB9B0, 0x31EB9D0, 0x31EB9D4, 0x339ED90, 0x5CACB3,
     0x34B07A0, 0x34B07A9, 0x363E388, 0x363BEB0, 0x31EDEC0, 0x99CC20},
    {"DirectX 12", 0x6915CCF1, 0x3E86000, 0x34E4CC0, 0x3675FA8, 0x3598070, 0x3216988, 0x32169B0, 0x32169D0, 0x32169D4, 0x33CE840, 0x5CD833,
     0x34E02F8, 0x34E02F6, 0x3675E78, 0x3673AA8, 0x3218F60, 0x99FC30},
};

// The program that is running; null when it is neither, or not looked at yet.
const Build* build();

}
