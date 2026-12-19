// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include <cstddef>
#include <cstdint>

// Guarded reads of the game's memory: a bad address is a failed read, not a crash.
namespace mka {

bool read_bytes(uintptr_t address, void* out, size_t size);
uintptr_t read_pointer(uintptr_t address);  // 0 when it cannot be read
// Difference between where the game is loaded and the addresses in the docs.
uintptr_t game_slide();

}
